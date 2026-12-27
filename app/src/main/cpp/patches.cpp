#include <unordered_map>
#include <sys/system_properties.h>
// Changes to the original program code. Every place is checked first: a different version of the game is left alone.
#include "hsa.h"
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <mutex>
static bool p32(uptr a,uint32_t was,uint32_t now,const char*what){uint32_t*p=(uint32_t*)a;if(*p!=was){LOG("patch %s: other code at %lx (%08x)",what,(unsigned long)a,*p);return false;}*p=now;return true;}
static void jump(uptr a,void*to){uint32_t*p=(uint32_t*)a;p[0]=0xe51ff004;p[1]=(uint32_t)(uptr)to;} // ldr pc,[pc,#-4]
void*hook(uptr at,uint32_t w0,uint32_t w1,void*to);float pointScale();
// ---- test builds: the engine's own console, run in the game thread before it reads the controller (MainActivity takes the text)
static std::mutex conLock;static std::vector<std::string>conQueue;extern std::atomic<int>g_dump;void padKeys(std::string s);void padPause();void consoleCommand(const std::string&s){if(s=="#pause"){padPause();return;}if(!s.compare(0,6,"#keys ")){padKeys(s.substr(6));return;}if(s=="#frame"||s=="#bench"){g_dump=s=="#frame"?1:-1;return;}std::lock_guard<std::mutex>g(conLock);conQueue.push_back(s);}
// The pages "Pause" (also "load game" in the title), "save" and "load" open without a selected entry, the first press of up or down then takes the first button of the list, which is "help" or "back".
// With a controller the uppermost entry is selected as soon as the page has been there for a moment (not at once: a second press of A must not load or save anything).
extern volatile bool g_hideTouch;double nowSec();
// B on the pages "save" and "load" does what the button "back" does
std::atomic<bool>g_pageBack,g_subPage; // B was pressed; one of the pages behind the pause menu is open: B then leads one page back (menuSelect) and does not reach the game, which would close the whole menu
// The D-pad of the game goes from button to button only. The sliders of the options are never reached, the switches are hard to follow, and after A nothing is lit any more although the entry stays selected.
// The option pages therefore get a D-pad of their own: rows from top to bottom, left and right move a slider or set a switch.
struct Ui{static char*inst(){static auto p=(char**)guestSymbol("__ZN3ISE14ISEUIInterface7m_pInstE");return p?*p:nullptr;}
 static const char*str(char*s){return((const char*(*)(void*))0x10a3dc0)(s);}static void set(char*s,const char*v){((void*(*)(void*,const char*))0x10a423c)(s,v);}
 static char*find(char*top,const std::string&n){return((char*(*)(char*,const char*))0x10bd7f4)(top,n.c_str());}
 static int type(char*e){return((int(*)(char*))(*(uptr**)e)[13])(e);}static float&f(char*e,int at){return*(float*)(e+at);}
 static bool seen(char*top,const std::string&s){auto ok=[&](const std::string&n){char*e=find(top,n);return e&&e[32]&&e[33];};for(size_t p=s.find('.',s.find('.')+1);p!=s.npos;p=s.find('.',p+1))if(!ok(s.substr(0,p)))return false;return ok(s);}
 // like ProcessJoyStickDPadRelease: a finger laid on a place, 0 = down, 2 = up
 static void finger(char*i,char*e,int act){*(int*)(i+116)=act;((int(*)(char*,int,char*,char*))(*(uptr**)e)[11])(e,act,i+120,i+88);}
 static void colour(char*e,const float*c){for(int k=0;k<4;k++)f(e,500+4*k)=c[k];std::string t=str(e+40);((void(*)(char*,const char*))0x10ca4b8)(e,t.c_str());} // the picture of a text is only made anew with the text
 static bool inside(char*e,float x,float y){return x>=f(e,136)&&x<=f(e,136)+f(e,344)&&y>=f(e,140)&&y<=f(e,140)+f(e,348);}};
struct Row{std::vector<char*>e;char*label=nullptr,*box=nullptr;float y;bool slider;char*on(){return*(int*)(box+600)?e[0]:e.back();}}; // box: the switch itself, "on" and "off" are only its two ends
static std::vector<Row>uiRows(char*page){std::vector<Row>r;std::vector<char*>all;for(char**n=*(char***)(page+536);n!=(char**)(page+532);n=(char**)n[1])if(char*e=n[2])if(e[32]&&e[33])all.push_back(e);
 for(char*e:all){int t=Ui::type(e);if((t!=1&&t!=7)||(t==1&&!*Ui::str(e+40)&&!strcmp(Ui::str(e+56),"Empty")))continue;float y=Ui::f(e,140);Row*to=nullptr;for(auto&x:r)if(t==1&&!x.slider&&fabsf(x.y-y)<9)to=&x;if(!to){r.push_back(Row());to=&r.back();to->y=y;to->slider=t==7;}to->e.push_back(e);}
 for(auto&x:r){std::sort(x.e.begin(),x.e.end(),[](char*a,char*b){return Ui::f(a,136)<Ui::f(b,136);});if(x.slider)for(char*e:all)if(!Ui::type(e)&&*Ui::str(e+40)&&Ui::inside(x.e[0],Ui::f(e,136),Ui::f(e,140)))x.label=e;if(!x.slider&&x.e.size()==2)for(char*e:all)if(Ui::type(e)==5&&fabsf(Ui::f(e,140)-x.y)<9)x.box=e;}
 std::sort(r.begin(),r.end(),[](const Row&a,const Row&b){return a.y<b.y;});return r;}
static char*uiPage(char*top){for(auto n:{"Pause.Audio","Pause.GamePlay","Pause.Controller"}){char*p=Ui::find(top,n);if(p&&p[32]&&p[33])return p;}return nullptr;}
static char*uiTop(char*i){char*top=i&&*(int*)(i+56)>0?*(char**)(*(char**)(i+48)+8):nullptr;return top&&!strcmp(Ui::str(top+4),"Pause")?top:nullptr;}
static void uiLight(char*i,char*top,char*e,std::vector<Row>*rows){bool slider=Ui::type(e)==7;Ui::set(i+100,Ui::str(e+4));Ui::f(i,120)=slider?-1000:Ui::f(e,136)+(rows?Ui::f(e,344)/2:1);Ui::f(i,124)=slider?-1000:Ui::f(e,140)+(rows?Ui::f(e,348)/2:1);Ui::finger(i,top,0);if(!slider)Ui::finger(i,e,0);
 if(rows)for(auto&r:*rows)if(r.slider){bool on=r.e[0]==e;static const float gold[]={1,.82f,.25f,1};if(on&&*Ui::str(e+600)){Ui::set(e+724,Ui::str(e+600));e[784]=1;}if(r.label)Ui::colour(r.label,on?gold:(float*)(r.label+100));}}
static double g_again;static void uiPress(){char*e=((char*(*)())0x5f9f40)();((int(*)(char*,int,int,int))0x60b1e0)(e,164,3,0);}
static void uiSlide(char*e,int dir){float a=Ui::f(e,572),z=Ui::f(e,576),range=fabsf(z-a),step=range<=10?1:range/10,v=Ui::f(e,580)+dir*step;v=fminf(fmaxf(v,fminf(a,z)),fmaxf(a,z));if(v==Ui::f(e,580))return;Ui::f(e,580)=v;auto run=(void(*)(char*,char*,void*))0x10bc908;run(e+532,e,nullptr);run(e+552,e,nullptr);((void(*)(char*))0x10d0b6c)(e);}
// left 0, right 1, up 2, down 3; true: done here
static bool uiMove(char*i,int key){char*top=g_hideTouch?uiTop(i):nullptr,*page=top?uiPage(top):nullptr;if(!page)return false;auto rows=uiRows(page);if(rows.empty())return false;std::string now=Ui::str(i+100);int r=-1,c=0;
 for(int k=0;k<(int)rows.size();k++)for(int m=0;m<(int)rows[k].e.size();m++)if(now==Ui::str(rows[k].e[m]+4)){r=k;c=m;}
 if(r<0){uiLight(i,top,rows[0].e[0],&rows);return true;}auto&row=rows[r];
 if(key<2){if(row.slider)return true;if(row.box){if(row.on()!=(key?row.e.back():row.e[0]))Ui::finger(i,row.box,2);uiLight(i,top,row.on(),&rows);return true;}int n=c+(key?1:-1);if(n>=0&&n<(int)row.e.size())uiLight(i,top,row.e[n],&rows);return true;}
 int n=r+(key==2?-1:1);if(n<0||n>=(int)rows.size())return true;auto&to=rows[n];char*best=to.e[0];if(to.box)best=to.on();else if(!row.slider&&!row.box)for(char*e:to.e)if(fabsf(Ui::f(e,136)-Ui::f(row.e[c],136))<fabsf(Ui::f(best,136)-Ui::f(row.e[c],136)))best=e;uiLight(i,top,best,&rows);return true;}
// ---- Two pages were only made for the finger: the overview of all weapons and plasmids ("PCWeaponSelection") and the slots for a plasmid just found ("PlasmiNow"). The D-pad of the game never reached "place in slot" there,
// so nobody could leave the page with a controller, and the plasmid was gone after saving and loading. For the page a name with the mark "finger lifted" is a tap, wherever it comes from.
std::atomic<int>g_fingerPage; // 1 weapons, 2 new plasmid, 3 gene bank, 4 a note with "Close"
struct Tap{static char*front(char*i){if(!i||*(int*)(i+56)>0||*(int*)(i+44)<1)return nullptr;char*p=*(char**)(*(char**)(i+36)+8);return p&&p[32]&&p[33]?p:nullptr;}
 static int which(char*i){char*p=front(i);if(!p)return 0;const char*n=Ui::str(p+4);return!strcmp(n,"PCWeaponSelection")?1:!strcmp(n,"PlasmiNow")?2:!strcmp(n,"PlasmidEquip")?3:!strcmp(n,"HUD")?-1:!strcmp(n,"Warning")&&close(p)?4:0;}
 static char*close(char*top){for(auto s:{"Warning.WarningText.Button","Warning.WarningGetPlasmid.Back"})if(Ui::seen(top,s))return Ui::find(top,s);return nullptr;}
 static void tap(char*i,const std::string&n){Ui::set(i+100,n.c_str());*(int*)(i+116)=2;}static void none(char*i){Ui::set(i+100,"");*(int*)(i+116)=0;}
 static bool there(char*top,const std::string&n){char*e=Ui::find(top,n);return e&&e[32]&&e[33];}
 // the page itself, from the list of the engine (20 bytes each: name at +4, page at +16)
 static char*page(const char*name){char*g=((char*(*)())0x5f9f40)();char*a=*(char**)(g+4);for(int k=0;a&&k<*(int*)(g+8);k++){uint32_t*w=*(uint32_t**)(a+20*k+4);const char*c=name;while(w&&*c&&*w==(uint32_t)*c){w++;c++;}if(w&&!*c&&!*w)return*(char**)(a+20*k+16);}return nullptr;}
 static bool same(char*a,char*b){int n=*(int*)(a+4);return n>1&&n==*(int*)(b+4)&&!memcmp(*(char**)a,*(char**)b,n*4);}};
// Weapons above, each with up to three kinds of ammunition below it, plasmids at the bottom. Left and right go from weapon to weapon, down and up through its ammunition and on to the plasmids. What is chosen counts when the page is closed.
struct Weapons{static int last;static std::string name(const char*k,int n){char t[64];snprintf(t,sizeof t,"PCWeaponSelection.%s_%02d",k,n+1);return t;}
 static int now(char*pg,int list,int cur,int most){char**a=*(char***)(pg+list);int n=*(int*)(pg+list+4);for(int k=0;a&&k<n&&k<most;k++)if(a[k]&&Tap::same(a[k],pg+cur))return k;return-1;}
 // the page shows only the name of what is chosen, and a ring around everything: while the D-pad is used only the chosen one keeps it
 static void light(char*i,bool on){char*top=Tap::front(i),*pg=Tap::page("PCWeaponSelection");if(!top||!pg)return;int w=now(pg,16,52,8),p=w<0?now(pg,40,76,6):-1;
  for(int k=0;k<14;k++){std::string n=k<8?name("Weapon",k):name("Plasmid",k-8);if(char*e=Ui::find(top,n+".WeaponSelection_SelectedButton01"))e[33]=!on||k==(w>=0?w:p+8);}}
 static void move(char*i,int key){char*top=Tap::front(i),*pg=Tap::page("PCWeaponSelection");if(!pg)return;int w=now(pg,16,52,8),p=w<0?now(pg,40,76,6):-1;if(w>=0)last=w;
  auto row=[&](const char*k,int from,int step,int most){for(int n=from+step;n>=0&&n<most;n+=step)if(Tap::there(top,name(k,n))){Tap::tap(i,name(k,n));return true;}return false;};
  if(key<2){if(p>=0)row("Plasmid",p,key?1:-1,6);else row("Weapon",w,key?1:-1,8);return;}
  if(p>=0||w<0){if(key==2||p<0){if(!row("Weapon",last-1,1,8))row("Weapon",last,-1,8);}return;}
  int c=-1;for(int k=0;k<3;k++){std::string n=name("Ammunition",w*3+k);char*m=Ui::find(top,n+".WeaponSelection_BG02_Mask");if(Tap::there(top,n)&&m&&!m[33])c=k;}
  for(int k=c+(key==2?-1:1);k>=0&&k<3;k+=key==2?-1:1)if(Tap::there(top,name("Ammunition",w*3+k))){Tap::tap(i,name("Ammunition",w*3+k));return;}
  if(key==3)row("Plasmid",-1,1,6);}};
int Weapons::last;
// Left and right choose the slot, up and down one of the buttons below; the button is lit and A presses it.
struct NewPlasmid{static int button,go;static bool look;static double since;static std::string slot(int n){return"PlasmiNow.Plasmid0"+std::to_string(n+1);}
 static const char*name(int n){static const char*const b[]={"PlasmiNow.Hack_Start_Button02","PlasmiNow.Hack_Start_Button01","PlasmiNow.Cancel","PlasmiNow.PrePlasmid","PlasmiNow.NextPlasmid"};return n<5?b[n]:nullptr;}
 static bool empty(char*top,int n){return Tap::there(top,slot(n))&&!strcmp(Ui::str(Ui::find(top,slot(n))+56),"PlasmidGet02_ButtonBG");}static bool words(char*top){return Tap::there(top,"PlasmiNow.DescriptionBG");} // the description covers the slots
 static int now(){char*pg=Tap::page("PlasmiNow");int n=pg?*(int*)(pg+68):-1;return n<6?n:-1;} // a second tap on the chosen slot would already place the plasmid
 static void move(char*i,int key){char*top=Tap::front(i);Tap::none(i);if(go>=0)Tap::tap(i,slot(go));else if(key<2){int n=now(),s=key?1:-1;for(n+=s;n>=0&&n<6;n+=s)if(Tap::there(top,slot(n))){Tap::tap(i,slot(n));break;}}
  else for(int n=button+(key==3?1:-1);n>=0&&name(n);n+=key==3?1:-1)if(Tap::there(top,name(n))){button=n;break;}look=true;}
 static void light(char*i){char*top=Tap::front(i);if(!Tap::there(top,name(button)))button=0;if(char*e=Ui::find(top,name(button)))uiLight(i,top,e,nullptr);look=false;}};
int NewPlasmid::button,NewPlasmid::go=-1;bool NewPlasmid::look;double NewPlasmid::since;
// The D-pad of the game reaches everything in the gene bank, but nobody saw where it was, and a slot had to be confirmed before a stored plasmid could be put into it. Now a chosen plasmid blinks, and a slot counts as soon as the D-pad is on it.
struct Bank{static std::string lit;static bool go;static double since;static bool slot(const char*s){return!strncmp(s,"PlasmidEquip.Step2.SlotSelect0",30);}
 // the game lights the rows and the buttons itself, only a stored plasmid shows nothing: its picture blinks while the name below it is chosen (or the other way round)
 static void blink(char*top,const std::string&n,bool on){size_t p=n.find(".Button.Button0");if(p!=n.npos)if(char*e=Ui::find(top,n.substr(0,p)+(n.back()=='1'?".Button.Button02":".Button.Button01")))e[33]=on;}
 static void end(char*top){blink(top,lit,true);lit.clear();}
 static void show(char*i){char*top=Tap::front(i);if(!Ui::seen(top,Ui::str(i+100))){if(Tap::there(top,"PlasmidEquip.Step2")){go=true;((int(*)(char*,int,int,int))0x60b1e0)(((char*(*)())0x5f9f40)(),177,3,0);go=false;}else if(char*e=Ui::find(top,"PlasmidEquip.Step1.Plasmids1.VendingMachine_GeneBank_BG04"))uiLight(i,top,e,nullptr);}
  std::string now=Ui::str(i+100);double t=nowSec();if(now!=lit){end(top);lit=now;since=t;}blink(top,lit,fmod(t-since,.6)>.2);}
 static int move(char*i,int key){*(int*)(i+116)=0;if(go){char*top=Tap::front(i);if(char*e=Ui::find(top,"PlasmidEquip.Step2.SlotSelect01"))uiLight(i,top,e,nullptr);}else dpad(i,key);if(slot(Ui::str(i+100)))*(int*)(i+116)=2;return 1;}
 static int(*dpad)(char*,int);};
std::string Bank::lit;bool Bank::go;double Bank::since;int(*Bank::dpad)(char*,int);
static int(*dpad0)(char*,int);static int dpad(char*i,int key){int w=g_hideTouch?Tap::which(i):0;if(w==1||w==2){Tap::none(i);if(w==1)Weapons::move(i,key);else NewPlasmid::move(i,key);return 1;}if(w==3){Bank::dpad=dpad0;return Bank::move(i,key);}return uiMove(i,key)?1:dpad0(i,key);}
// true: B was for this page
static bool fingerPages(char*i,bool back){static int was;static bool fresh;int w=g_hideTouch?Tap::which(i):0;if(w<0)w=0;g_fingerPage=w;if(w!=was){if(was==1&&Tap::which(i)==1)Weapons::light(i,false);if(was==3&&Tap::which(i)==3)Bank::end(Tap::front(i));was=w;NewPlasmid::since=nowSec();NewPlasmid::button=0;NewPlasmid::look=fresh=true;}if(!w)return false;
 if(w==1){Weapons::light(i,true);if(back)uiPress();return true;}
 if(w==4){char*top=Tap::front(i),*e=Tap::close(top);if(strcmp(Ui::str(i+100),Ui::str(e+4)))uiLight(i,top,e,nullptr);if(back)uiPress();return true;}
 if(w==3){char*top=Tap::front(i);if(back)for(std::string s:{"PlasmidEquip.Step2","PlasmidEquip.Step1"})if(Tap::there(top,s)&&Tap::there(top,s+".VendingMachine_GeneBank_BackButton")){Ui::set(i+100,(s+".VendingMachine_GeneBank_BackButton").c_str());uiPress();return true;}Bank::show(i);return true;}
 char*top=Tap::front(i);if(back){if(NewPlasmid::words(top)){NewPlasmid::button=1;uiPress();}else NewPlasmid::button=Tap::there(top,NewPlasmid::name(2))?2:0;NewPlasmid::look=true;} // B closes the description. The page itself has to be left by a decision
 if(!NewPlasmid::look||nowSec()-NewPlasmid::since<0.2)return true;
 // the game starts on the first slot even when it is taken and another one is free
 if(fresh&&!NewPlasmid::words(top)){fresh=false;int at=NewPlasmid::now();if(at<0||!NewPlasmid::empty(top,at))for(int n=0;n<6;n++)if(NewPlasmid::empty(top,n)){NewPlasmid::go=n;((int(*)(char*,int,int,int))0x60b1e0)(((char*(*)())0x5f9f40)(),177,3,0);NewPlasmid::go=-1;break;}}
 NewPlasmid::light(i);return true;}
static int(*uiInput0)(char*,int,int);static int uiInput(char*i,int key,int act){int w=key==164&&act==3&&g_hideTouch?Tap::which(i):0;if(w==3)Bank::end(Tap::front(i));if(w==1||w==2){bool early=w==2&&nowSec()-NewPlasmid::since<0.6;Tap::none(i);if(early)return 1;Ui::set(i+100,w==1?"PCWeaponSelection.WeaponSelection_SelectionButton":NewPlasmid::name(NewPlasmid::button));NewPlasmid::look=true;return uiInput0(i,key,act);}
 if(key==164&&act==3){g_again=nowSec()+0.3;char*top=g_hideTouch?uiTop(i):nullptr,*page=top?uiPage(top):nullptr;if(page){std::string now=Ui::str(i+100);auto rows=uiRows(page);for(auto&r:rows)for(char*e:r.e)if(now==Ui::str(e+4)){if(r.slider)return 1;if(r.box){Ui::finger(i,r.box,2);uiLight(i,top,r.on(),&rows);return 1;}}}}return uiInput0(i,key,act);}
static void uiSliders(char*i,char*top){static double next;static int was;int dir=(g_pad.right?1:0)-(g_pad.left?1:0);double t=nowSec();if(!dir){was=0;return;}bool first=dir!=was;was=dir;if(!first&&t<next)return;next=t+(first?0.4:0.07);char*page=uiPage(top);if(!page)return;char*e=Ui::find(top,Ui::str(i+100));if(e&&e[32]&&Ui::type(e)==7){uiSlide(e,dir);auto rows=uiRows(page);uiLight(i,top,e,&rows);}}
static void menuSelect(){static double since;char*i=Ui::inst();if(!i)return;auto press=[&](int k){((void(*)(char*,int))0x10bff60)(i,k);};auto sel=[&]{return Ui::str(i+100);};char*top=uiTop(i);bool back=g_pageBack.exchange(false);
 // after a change of page the selection still names a button of the page before, which nobody sees any more
 if(top&&g_hideTouch&&*sel()&&!Ui::seen(top,sel()))((void(*)(char*))0x10c1454)(i);
 // "no" is only lit by B, not pressed: in "save before you leave?" it would throw the progress away. "Overwrite or delete?" uses the same two buttons and has an X as well: there B presses the X.
 static const char*const buttons[]={"Pause.YesNoMenu.Exit_Button","Pause.YesNoMenu.BIK_PauseMenu_Button02","Pause.SaveLoad.BIK_PauseMenu_Button","Pause.Audio.BIK_PauseMenu_AudiooptionsButton02","Pause.GamePlay.BIK_PauseMenu_Button02","Pause.Controller.BIK_PauseMenu_Button02","Pause.Help.Help_Back","Pause.Help01.Back","Pause.Help_Handle.BACK","Pause.Options.Back_Btn"};const char*leave=nullptr;if(top&&g_hideTouch)for(auto b:buttons)if(!leave&&Ui::seen(top,b))leave=b;g_subPage=leave!=nullptr;if(!top){if(fingerPages(i,back)){g_subPage=true;since=0;return;}}else g_fingerPage=0;
 if(back&&leave){char*page=uiPage(top);auto rows=page?uiRows(page):std::vector<Row>();uiLight(i,top,Ui::find(top,leave),&rows);if(leave!=buttons[1])uiPress();return;}
 if(!g_hideTouch||!top){since=0;return;}double t=nowSec();
 if(*sel()){since=0;uiSliders(i,top);if(g_again&&t>g_again){g_again=0;char*page=uiPage(top);auto rows=page?uiRows(page):std::vector<Row>();if(char*e=Ui::find(top,sel()))uiLight(i,top,e,&rows);}return;}
 if(!since)since=t;if(t-since<0.3)return;since=0;if(uiPage(top)){uiMove(i,3);return;}
 // "yes" or "overwrite", and the first saved game: the uppermost entry would be the X, or the arrow at the edge after the X was pressed
 for(auto n:{"Pause.YesNoMenu.BIK_PauseMenu_Button01","Pause.SaveLoad.BIK_PauseMenu_LoadSelected01"})if(Ui::seen(top,n)){std::vector<Row>none;uiLight(i,top,Ui::find(top,n),&none);return;}
 press(3);for(int n=0;n<8;n++){std::string was=sel();press(2);if(was==sel())break;}}
// The menu turns the date it shows ("… 12:07:23 AM") back into the name of the saved game (12_25_2026_0_7_23), but takes 12 AM for 12 o'clock at noon:
// a game saved between midnight and one o'clock could not be found again. Loading it ended the game, overwriting left the old one in place.
struct WideText{uint32_t*p;int n,cap;};static void(*dateName0)(WideText*,WideText*);static void dateName(WideText*to,WideText*from){auto plain=[](WideText*w){std::string s;for(int i=0;i<w->n&&w->p[i];i++)s+=w->p[i]<128?(char)w->p[i]:'?';return s;};std::string shown=plain(from);dateName0(to,from);
 size_t am=shown.rfind("AM");if(am==shown.npos||am<2)return;char c=shown[shown[am-1]==' '?am-2:am-1];if(c<'0'||c>'9')return;
 std::string name=plain(to);size_t at=name.size();for(int k=0;k<3&&at&&at!=name.npos;k++)at=name.rfind('_',at-1);if(at==name.npos||name.compare(at,4,"_12_"))return; // the hour is the third number from the end
 to->p[at+1]='0';for(int i=(int)at+2;i+1<to->n;i++)to->p[i]=to->p[i+1];to->n--;}
// When a page of the menus is closed (AISEUIScreen::execUnloadUIPackageFile) the engine removes unused objects and names, while the render thread may still be drawing the last picture and look up a name:
// a rare crash in FName::Init, seen when the pause menu was opened. Everywhere else the engine waits for the render thread first (FThreadLockStepExecution::BlockIfWorkerBusy), and names are only touched under
// FName::NameTableCS. Both are made up for here.
double nowSec();// The level also keeps two lists of objects it deletes at the start of the next picture (ULevel::CleanupDestroyed). What the clean-up has already deleted is taken out of them.
// A level that is gone is forgotten at once: while the next one is loaded, another object can get its address.
static char*g_level;static void(*destroyed0)(char*,int);static void destroyed(char*level,int force){g_level=level;destroyed0(level,force);}
struct Objects{char**p;int n;};static bool alive(char*o){auto a=(Objects*)0x24839d4;for(int i=0;i<a->n;i++)if(a->p[i]==o)return true;return false;}
// The game's own memory manager (dlmalloc 2.8.3, state at 0x21f13ec) keeps what a level has left behind: after five changes of the level the OUYA was out of memory and Android ended the game.
// While no level is running the whole pages inside of its free blocks go back to the system; they come back empty when they are used again. Its lock is the one of FMallocThreadSafeProxy.
extern int g_memMB;static void giveBack(){static auto lock=(int(*)(void*))resolveSymbol("_pthread_mutex_lock"),unlock=(int(*)(void*))resolveSymbol("_pthread_mutex_unlock");char*g=*(char**)0x2364560;if(g_memMB>1536||!g||*(uptr*)g!=0x1dfa9d8)return;
 double t=nowSec();auto s=(uint32_t*)0x21f13ec;char*top=(char*)(uptr)s[6];size_t all=0,unused=0,back=0;bool bad=false;lock(g+12);
 for(auto q=s+110;q&&q[0]&&!bad;q=(uint32_t*)(uptr)q[2]){char*a=(char*)(uptr)q[0],*e=a+q[1],*p=a+(-(uptr)(a+8)&7);all+=q[1];
  while(p+16<=e){uint32_t h=*(uint32_t*)(p+4);size_t n=p==top?s[3]:h&~7u;if(h==7)break;if(n<16||n>(size_t)(e-p)){bad=true;break;}
   if(!(h&2)){unused+=n;char*from=(char*)(((uptr)p+32+4095)&~(uptr)4095),*to=(char*)((uptr)(p+n)&~(uptr)4095);if(to>from&&!madvise(from,(size_t)(to-from),MADV_DONTNEED))back+=(size_t)(to-from);}
   if(p==top)break;p+=n;}}
 unlock(g+12);LOG("memory of the game: %d MB, %d MB of it unused, %d MB given back in %.0f ms%s",(int)(all>>20),(int)(unused>>20),(int)(back>>20),(nowSec()-t)*1000,bad?", list broken":"");}
static void(*collect0)(unsigned long long);static void collect(unsigned long long keep){void*step=*(void**)0x248b3c8;if(step)((void(*)(void*))0x5dae0c)(step);collect0(keep);
 if(g_level&&!alive(g_level))g_level=nullptr;if(!g_level){giveBack();return;}for(int at:{352,340}){char**l=*(char***)(g_level+at);int n=*(int*)(g_level+at+4);for(int i=0;i<n;i++)if(l[i]&&!alive(l[i]))l[i]=nullptr;}}
static void(*deleteName0)(int);static void deleteName(int i){static auto lock=(int(*)(void*))resolveSymbol("_pthread_mutex_lock"),unlock=(int(*)(void*))resolveSymbol("_pthread_mutex_unlock");char*cs=*(char**)0x247b924;if(cs)lock(cs+4);deleteName0(i);if(cs)unlock(cs+4);}
// tests: "?name" lists the actors whose name contains it, "@actor x y z yaw" puts the one with exactly this name somewhere
static void actors(const std::string&s){struct A{char**p;int n;}*o=(A*)0x24839d4;static int buf[2048];float x,y,z;int yaw,pitch=0;char want[128];bool go=s[0]=='@'&&sscanf(s.c_str()+1,"%127s %f %f %f %d %d",want,&x,&y,&z,&yaw,&pitch)>=5;std::string w=go?want:s.substr(1);int shown=0;
 for(int i=0;i<o->n&&shown<60;i++){char*a=o->p[i];if(!a)continue;buf[0]=0;((void(*)(void*,int*))0x590c24)(a,buf);std::string n;for(int*c=buf;*c&&n.size()<300;c++)n+=*c<128?(char)*c:'?';if(n.find(w)==n.npos||n.find("Default__")!=n.npos)continue;if(go?n.compare(n.size()-w.size(),w.size(),w)!=0:n.find(w)>n.find(' '))continue;float*l=(float*)(a+448);int*r=(int*)(a+460);shown++;
  if(go){char*lv=*(char**)(a+228);int ok=((int(*)(char*,char*,float,float,float,int,int,int,int))(*(uptr**)lv)[77])(lv,a,x,y,z,0,1,0,1);r[0]=pitch;r[1]=yaw;LOG("moved %s: %d",n.c_str(),ok);}else LOG("actor %s at %.0f %.0f %.0f rot %d %d",n.c_str(),l[0],l[1],l[2],r[0],r[1]);}}
// tests: "#ui" lists the elements of all open pages: type, name, visible/enabled/+34/+35/+36, centre
static void uiList(char*g,int depth){auto str=[](char*s){return((const char*(*)(void*))0x10a3dc0)(s);};for(char**n=*(char***)(g+536);n!=(char**)(g+532)&&depth<12;n=(char**)n[1]){char*e=n[2];if(!e)continue;uptr*v=*(uptr**)e;int type=((int(*)(char*))v[13])(e),group=((int(*)(char*))v[15])(e);LOG("ui %*s%d%s %s %d%d%d%d%d at %.0f %.0f",depth*2,"",type,group==1?"g":"",str(e+4),e[32],e[33],e[34],e[35],e[36],*(float*)(e+136),*(float*)(e+140));if(type==7)LOG("ui %*s  slider %.2f..%.2f = %.2f, picture %s selected %s vertical %d",depth*2,"",*(float*)(e+572),*(float*)(e+576),*(float*)(e+580),str(e+584),str(e+600),*(int*)(e+668));if(e[32]&&e[36]&&type!=7){auto*f=(float*)(e+100);LOG("ui %*s  size %.0f %.0f text '%s' picture %s color %.2f %.2f %.2f %.2f / %.2f %.2f %.2f %.2f",depth*2,"",*(float*)(e+344),*(float*)(e+348),str(e+40),str(e+56),f[0],f[1],f[2],f[3],f[4],f[5],f[6],f[7]);}if(group==1)uiList(e,depth+1);}}
static void uiDump(){static auto inst=(char**)guestSymbol("__ZN3ISE14ISEUIInterface7m_pInstE");char*i=*inst;auto str=[](char*s){return((const char*(*)(void*))0x10a3dc0)(s);};LOG("ui selected '%s', %d pages",str(i+100),*(int*)(i+56));for(int at:{48,36,24})for(char**n=*(char***)(i+at+4);n!=(char**)(i+at);n=(char**)n[1]){LOG("ui page %d %s %d%d",at,str(n[2]+4),n[2][32],n[2][33]);if(strcmp(str(n[2]+4),"HUD"))uiList(n[2],1);}}
// tests: "#plasmid ?" lists all owned ones, "#plasmid Name" tells whether it is owned and in a slot, "#plasmid +Name" gives it, "#plasmid =Name" opens the page for a new one
static void plasmid(std::string s){char do_=s[0]=='+'||s[0]=='='?s[0]:0;if(do_)s=s.substr(1);struct A{char**p;int n;}*o=(A*)0x24839d4;static int buf[2048];char*pl=nullptr;for(int i=0;i<o->n&&!pl;i++){char*a=o->p[i];if(!a)continue;buf[0]=0;((void(*)(void*,int*))0x590c24)(a,buf);std::string n;for(int*c=buf;*c&&n.size()<100;c++)n+=(char)*c;if(!n.compare(0,12,"ShockPlayer ")&&n.find("Default__")==n.npos)pl=a;}if(!pl)return;
 if(s=="?"){char*m=*(char**)(pl+2320);int*a=*(int**)(m+76);for(int k=0;k<*(int*)(m+80);k++){struct{int*p;int n,cap;}t={};((void(*)(void*,int*))0x58cd28)(&t,a+2*k);std::string n;for(int c=0;t.p&&c<t.n&&t.p[c];c++)n+=(char)t.p[c];LOG("plasmid owned: %s, in a slot %d",n.c_str(),((int(*)(char*,int*))0x1193f90)(pl,a+2*k));}return;}
 std::vector<uint32_t>w(s.begin(),s.end());w.push_back(0);int name[2]={};((void(*)(int*,const uint32_t*,int,int))0x58bae0)(name,w.data(),1,1);if(do_=='+')((void(*)(char*,int*))0x11933dc)(pl,name);if(do_=='=')((void(*)(char*,int*,int))0x119416c)(pl,name,0);
 LOG("plasmid %s: owned %d, in a slot %d",s.c_str(),((int(*)(char*,int*))0x119331c)(pl,name),((int(*)(char*,int*))0x1193f90)(pl,name));}
static void(*padFrame0)(void*,uptr);extern int g_gameTid;static void padFrame(void*v,uptr dt){if(!g_gameTid)g_gameTid=(int)syscall(__NR_gettid);std::vector<std::string>q;{std::lock_guard<std::mutex>g(conLock);q.swap(conQueue);}
 // "!command": the same with the answer in the log
 for(auto&s:q)if(s[0]=='!'){static void**en=(void**)guestSymbol("_GEngine");static std::string out;struct Dev{void**v;int pad[8];}d={};typedef void(*Fn)();static Fn v[8];for(auto&x:v)x=[]{};v[2]=(Fn)(void(*)(void*,const int*,int))[](void*,const int*p,int){for(;p&&*p;p++)out+=*p<128?(char)*p:'?';out+='\n';};d.v=(void**)v;std::vector<int>w(s.begin()+1,s.end());w.push_back(0);
  out.clear();if(en&&*en)((int(*)(void*,const int*,void*))0xa6737c)(*en,w.data(),&d);LOG("console: %s",s.c_str());for(size_t p=0;p<out.size()&&p<60000;p+=900)LOG("> %s",out.substr(p,900).c_str());s="";}
 for(auto&s:q){if(s.empty())continue;if(s[0]=='?'||s[0]=='@'){actors(s);continue;}if(s=="#ui"){uiDump();continue;}if(!s.compare(0,9,"#plasmid ")){plasmid(s.substr(9));continue;}if(s=="#crash"){memcpy((void*)0x40,(void*)0x50,s.size()*100);continue;}static void*f=guestSymbol("__Z20EngineConsoleCommandRK11TStringBaseI14TSIMDAllocatorE");std::vector<uint32_t>w(s.begin(),s.end());w.push_back(0);struct{const uint32_t*p;int n,cap;}t={w.data(),(int)w.size(),(int)w.size()};LOG("console: %s",s.c_str());if(f)((void(*)(void*))f)(&t);LOG("console done");}
 // D-pad up plays the newest audio diary: the game has only a touch button for it, and nothing on this key
 static auto command=[](const char*c){static void*f=guestSymbol("__Z20EngineConsoleCommandRK11TStringBaseI14TSIMDAllocatorE");std::vector<uint32_t>w(c,c+strlen(c)+1);struct{const uint32_t*p;int n,cap;}t={w.data(),(int)w.size(),(int)w.size()};if(f)((void(*)(void*))f)(&t);};
 static bool upWas;bool up=g_pad.up;if(up&&!upWas&&g_hideTouch&&Tap::which(Ui::inst())==-1)command("PlayOldestUnreadLog");upWas=up;
 // D-pad down opens the overview of weapons and plasmids, which only had a key on the keyboard. It opens when the key is let go, so that the page does not see the key.
 static bool downWas,downHud;bool down=g_pad.down,hud=g_hideTouch&&Tap::which(Ui::inst())==-1;if(down&&!downWas)downHud=hud;bool open=!down&&downWas&&downHud&&hud;downWas=down;
 menuSelect();padFrame0(v,dt);if(open)command("LaunchPCWeaponSelection");}
// A voice starts at once here because its file is already open. The game still notes it as "waiting for the file" (2) and starts it again as
// soon as the file is free, which is when the voice has ended: every audio diary was heard twice. 1 is what the game notes after a late start.
static void voiceOnce(void*t,int i,int flags){if(i<0||!(flags&4))return;int*q=*(int**)((char*)t+272)+i*30;if(q[0]==2&&q[2])q[0]=1;}
static int(*snd0)(void*,void*,void*,float*,float,float,float,float,int,int,float,float);static int snd(void*t,void*a,void*s,float*v,float f,float g,float h,float k,int l,int m,float n,float o){int r=snd0(t,a,s,v,f,g,h,k,l,m,n,o);voiceOnce(t,r,l);if(l&4)LOG("voice %p on channel %d",s,r);return r;}
// The thread of the loading picture (FFlashLoadingMovie::Run) moves on every 3.5 seconds, each time with the next hint, and until it has seen the end of the loading (+100) the game does not go on.
// The pause stays, but it ends as soon as the loading does.
static void(*slp0)(float);static thread_local char*film;static void(*filmRun0)(char*);static void filmRun(char*t){film=t;filmRun0(t);film=nullptr;}
static void slp(float s){if(s!=3.5f||!film){slp0(s);return;}double end=nowSec()+s;do slp0(.05f);while(!*(volatile int*)(film+100)&&nowSec()<end);}
// ---- loading: the game looks up a file name for every one of some 100000 settings and builds it anew from pieces each time. The answer is kept as long as the list of files is the same.
struct IniKey{std::wstring name;uint32_t*def;uint32_t d[4],list,num,at,key;int create;};static std::mutex iniLock;static std::vector<IniKey>iniKnown;static char*(*iniFind0)(char*,const wchar_t*,int,void*);
static char*iniFind(char*c,const wchar_t*name,int create,void*out){if(out||!name)return iniFind0(c,name,create,out);uint32_t*u=(uint32_t*)c;std::lock_guard<std::mutex>l(iniLock);
 for(auto&k:iniKnown)if(k.def==u&&!memcmp(k.d,u+6,8)&&!memcmp(k.d+2,u+9,8)&&k.list==u[1]&&k.num==u[2]&&!wcscmp(k.name.c_str(),name)&&((uint32_t*)(uptr)k.at)[1]==k.key)return(char*)(uptr)k.at+16;
 char*r=iniFind0(c,name,create,nullptr);if(r&&u[1]&&(uptr)r>u[1]){IniKey k;k.name=name;k.def=u;memcpy(k.d,u+6,8);memcpy(k.d+2,u+9,8);k.list=u[1];k.num=u[2];k.at=(uint32_t)(uptr)(r-16);k.key=((uint32_t*)(r-16))[1];k.create=create;for(size_t i=0;i<iniKnown.size();i++)if(iniKnown[i].name==k.name){iniKnown.erase(iniKnown.begin()+i);break;}if(iniKnown.size()>40)iniKnown.erase(iniKnown.begin());iniKnown.push_back(k);}return r;}
// The game gives unused memory back after every one of the 300 shader programs and takes it anew for the next one: once a second is enough.
static int releaseMem(){static std::atomic<int>last;int t=(int)nowSec();if(last.exchange(t)==t)return 0;return((int(*)(void*,uint32_t))0x18da7a0)(nullptr,0);}
// The shader programs of a level are made after everything else has been loaded, and the graphics thread has nothing to do until then but to show the loading picture. It makes them right at the beginning instead, beside the loading.
extern std::atomic<int>g_frames;
void aheadBeside(bool);
void loadingFrame(){static std::wstring done;static bool shown;bool now=*(char**)0x248b910;if(now!=shown){shown=now;LOG("loading picture %s",now?"on":"off");}if(!now)return;uint32_t*s=*(uint32_t**)0x1ad4e80;if(!s||s[1]<2)return;const wchar_t*n=(const wchar_t*)(uptr)s[0];if(done==n)return;static std::wstring next;static int from;if(next!=n){next=n;from=g_frames;}if(g_frames-from<8)return; /* the loading picture is complete first */done=n;double t=nowSec();aheadBeside(true);((void(*)())0x17d659c)();((void(*)())0x17d1e24)();aheadBeside(false);/* draws with each once, some drivers finish a program only then */LOG("shaders of %s made beside the loading: %.1f s",std::string(done.begin(),done.end()).c_str(),nowSec()-t);}
extern int(*gameSerialize)(char*,char*,int);int serialize(char*s,char*p,int n);
// Before every picture the game asks for the texture of every single element of the interface by name (FISEEngine::PreRenderUI), also of those nobody sees. That is only meant to load
// what is missing, the result is thrown away, and with the menu open it took most of the time on the OUYA. A texture that was there is asked for again after a second, one that was not after a quarter.
static thread_local bool inPre;static void(*preUi0)(void*);static void(*getTex0)(char*,void**,void**,const uint32_t*,int);
static void preUi(void*e){inPre=true;preUi0(e);inPre=false;}
static void getTex(char*m,void**item,void**tex,const uint32_t*name,int load){if(!inPre||!name){getTex0(m,item,tex,name,load);return;}
 static std::unordered_map<uint64_t,double>next;static int had;int num=*(int*)(m+28);if(num<had||next.size()>4000)next.clear();had=num; // m+24: the textures by name, emptied when the game drops them
 uint64_t h=1469598103934665603ull;for(const uint32_t*p=name;*p;p++)h=(h^*p)*1099511628211ull;double t=nowSec();double&n=next[h];if(t<n)return;
 getTex0(m,item,tex,name,load);had=*(int*)(m+28);n=t+(*tex?1:0.25)*(1+(h>>40&255)/256.);}
static void loading(){if(void*o=hook(0x60e180,0xe92d40f0,0xe28d700c,alignThunk(F(preUi))))preUi0=(decltype(preUi0))o;if(void*o=hook(0x8143e4,0xe92d40f0,0xe28d700c,alignThunk(F(getTex))))getTex0=(decltype(getTex0))o;
 if(void*o=hook(0x18ebe14,0xe92d40f0,0xe28d700c,alignThunk(F(serialize))))gameSerialize=(decltype(gameSerialize))o;
 if(void*o=hook(0xaa1f4c,0xe92d40f0,0xe28d700c,alignThunk(F(iniFind))))iniFind0=(decltype(iniFind0))o;
 if(*(uint32_t*)0x18db2f8==0xe3a00000)jump(0x18db2f8,alignThunk(F(releaseMem)));
 if(*(uint32_t*)0x18a8518==0xe320f000)*(uint32_t*)0x18a8518=0xeb01519e; // the version for iOS 8.4 does not stop the last film before the next one
 // the allocator takes its memory from the system in pieces of 64 KB, and every block of 256 KB or more on its own: 1 MB each
 p32(0x18d913c,0xe3a00701,0xe3a00601,"large blocks");p32(0x18d9170,0xe3a01801,0xe3a01601,"memory pieces");p32(0x18d9140,0xe3a01602,0xe3a01501,"memory kept");
 // "Saving. Please do not switch off" stays for 3 seconds although the files are written long before: 1 second
 p32(0x1137d34,0xeef02b08,0xeef72b00,"saving picture");}
// Three things the game does in every picture for nothing:
// - ULevel::DeleteDestroyedActors goes through all objects of the game at the end, looking for references to what it has deleted. The check itself is not in the finished game any more, only the search (7 percent of the game thread in a fight).
// - every one of the hundreds of sound sources of a level asks for the time by itself, but calculates with a precision of two seconds.
// - "is this class a kind of that one": the answers are kept already, but looking one up was wrapped in the preparations for an exception.
double nowSec();static int(*soundTick0)(char*,uint32_t);static int soundTick(char*s,uint32_t dt){char*&from=*(char**)(s+1052);if(from){if(from[181]&1)from=nullptr;else memcpy(s+1056,from+448,12);}
 static int at=-1;static float now;int f=g_frames;if(f!=at){at=f;timespec t;clock_gettime(CLOCK_MONOTONIC,&t);now=(float)((t.tv_sec*1e9+t.tv_nsec)*(**(double**)0x1ad4b2c)+16777216.0);}return now<*(float*)(s+1088)?0:soundTick0(s,dt);}
static int(*childOf0)(char*,char*);static int childOf(char*c,char*of){if(!of)return 0;if(c==of)return 1;const int*m=*(int**)(c+1440);if(m&&!(**(int**)0x1ad4a8c&&((int*)of)[1]==-1)){int a=((int*)of)[9],b=((int*)of)[10];const int*e=*(const int**)m;
  for(int i=((const int*)(uptr)m[3])[(a+b)&(m[4]-1)];i!=-1;i=e[i*4])if(e[i*4+1]==a&&e[i*4+2]==b)return((const uint8_t*)(e+i*4))[12];}return childOf0(c,of);}
void workerDone();static void lockEnd(char*l){*(int*)(l+4)=0;char*e=*(char**)(l+16);((void(*)(char*))(*(uptr**)e)[3])(e);workerDone();}
#include "skin.h"
static void savings(){if(void*o=hook(0x89aea0,0xe92d40f0,0xe28d700c,alignThunk(F(skin::cache))))skin::old=(decltype(skin::old))o;p32(0xad9204,0xe3040a44,0xea00005b,"search for nothing");if(void*o=hook(0x1710190,0xe92d4090,0xe28d7004,alignThunk(F(soundTick))))soundTick0=(decltype(soundTick0))o;
 if(void*o=hook(0x52be38,0xe92d40f0,0xe28d700c,alignThunk(F(childOf))))childOf0=(decltype(childOf0))o;hook(0x5db340,0xe3a01000,0xe5801004,alignThunk(F(lockEnd)));}
static void waits(){savings();if(void*o=hook(0xeaaffc,0xe92d40f0,0xe28d700c,alignThunk(F(filmRun))))filmRun0=(decltype(filmRun0))o;if(void*o=hook(0x1899ab0,0xe92d4080,0xe1a0700d,alignThunk(F(slp))))slp0=(decltype(slp0))o;if(void*o=hook(0x175fd28,0xe92d40f0,0xe28d700c,alignThunk(F(snd))))snd0=(decltype(snd0))o;}
// The game lays its interface out in points (568x320) and draws them one to one as pixels. The canvas matrix enlarges it to the real screen.
// FPlayerSceneNode::RenderCachedData draws the whole 3D picture
static void*(*filmStart0)(void*,int*,void*);static void*filmStart(void*c,int*name,void*s){void*r=filmStart0(c,name,s);struct WS{int*p;int n,m;}n={};((void(*)(WS*,int*))(0x58cd28+g_slide))(&n,name);auto t=[](int*p,int k){std::string s;for(int i=0;p&&i<k&&i<60&&p[i];i++)s+=(char)p[i];return s;};LOG("game page %s film %s",t(n.p,n.n).c_str(),r?t(*(int**)((char*)r+116),*(int*)((char*)r+120)).c_str():"-");return r;}
void scenePass(bool begin);static void(*sceneDraw0)(void*,void*,int);// It first draws the world (FLevelSceneNode::RenderCachedData), then the interface over it: that one goes straight to the screen in full resolution.
bool sceneStill(bool);static void*topNode;static bool topStill;static void(*levelDraw0)(void*,void*,int);
static void levelDraw(void*n,void*r,int a){if(n!=topNode){levelDraw0(n,r,a);return;}topNode=nullptr;if(topStill&&sceneStill(true))return;levelDraw0(n,r,a);scenePass(false);}
static void sceneDraw(void*n,void*r,int a){topNode=n;topStill=sceneStill(false);if(!topStill)scenePass(true);sceneDraw0(n,r,a);topNode=nullptr;scenePass(false);}
// While a controller is used, the buttons that are only there for the finger are not handed to the renderer. The game itself does not notice; a touch brings them back.
// An interface element: name with the whole path ("HUD.WeaponPad.ReloadButton") at +8, its drawing request at +136. Progress bars pass further requests of their own, they are told apart by the caller:
// only ISEUIObject::Update (return address 0x10c9018) passes the one inside the element.
volatile bool g_hideTouch;static void(*uiRequest0)(char*);
static bool forFinger(char*o){static const char*const names[]={"BIK_HUD_CrouchButton","WeaponPad","PauseButton","MapButton","ReloadButton","ShootingButton","LeftPad","LeftTouchPoint","RightTouchPoint","WP_Selected","Arrow_Ammo","Arrow_Crouch","Arrow_Map","Arrow_Pause"};
 const char*n=*(char**)(o+8);if(!n||strncmp(n,"HUD.",4))return false;n+=4;for(auto k:names){size_t l=strlen(k);if(!strncmp(n,k,l)&&(!n[l]||n[l]=='.'))return true;}return false;}
extern std::atomic<int>g_rec,g_pauseAt,g_pauseFrom;
static void uiRequest(char*r){if(__builtin_return_address(0)==(void*)0x10c9018){if(g_hideTouch&&forFinger(r-136))return;const char*n=*(char**)(r-128);if(n&&!strncmp(n,"Pause.",6)){int f=g_rec;if(f-g_pauseAt>3)g_pauseFrom=f;g_pauseAt=f;}}uiRequest0(r);}
static void uiWatch(){auto slot=(void(**)(char*))0x248c2f4;if(*slot&&*slot!=uiRequest){uiRequest0=*slot;*slot=uiRequest;}}
static void(*renderUI0)(char*,char*);
// A text with the picture of a button in it ("<ICON=Button_Back>…") makes FISEEngine::RenderUI add one more element to the very list it is going through. When the list is just full it moves to another place,
// but the function goes on writing to the old one: it frees the name of the font twice, and the game crashed a little later (always at the first hint of the Medical Pavilion). There is room for such pictures now before it starts.
static void uiRoom(char*engine){char*&d=*(char**)(engine+280);int n=*(int*)(engine+284);int&room=*(int*)(engine+288);if(n<1||room>=n+64)return;void*m=**(void***)0x1ad4a20;if(!m)return;char*p=((char*(*)(void*,char*,int,int))(*(uptr**)m)[2])(m,d,(n+64)*196,16);if(p){d=p;room=n+64;}}
static void renderUI(char*engine,char*canvas){uiWatch();uiRoom(engine);char*u=canvas?*(char**)(canvas+144):nullptr;float s=pointScale();if(!u||s==1){renderUI0(engine,canvas);return;}
 auto flush=(void(*)(char*))0xbad65c;float*m=(float*)(u+112);flush(u);for(int i=0;i<8;i++)m[i]*=s;renderUI0(engine,canvas);flush(u);for(int i=0;i<8;i++)m[i]/=s;}
void patchCode(char*,size_t){
 loading();waits();
 if(void*o=hook(0x10bff60,0xe92d40f0,0xe28d700c,alignThunk(F(dpad))))dpad0=(int(*)(char*,int))o;
 if(void*o=hook(0x10c09fc,0xe92d40f0,0xe28d700c,alignThunk(F(uiInput))))uiInput0=(int(*)(char*,int,int))o;
 if(void*o=hook(0x1862424,0xe92d40f0,0xe28d700c,alignThunk(F(padFrame))))padFrame0=(void(*)(void*,uptr))o;
 if(void*o=hook(0x5a30c0,0xe92d40f0,0xe28d700c,alignThunk(F(collect))))collect0=(void(*)(unsigned long long))o;
 if(void*o=hook(0xad88dc,0xe92d40f0,0xe28d700c,alignThunk(F(destroyed))))destroyed0=(void(*)(char*,int))o;
 if(void*o=hook(0x58c220,0xe92d40f0,0xe28d700c,alignThunk(F(deleteName))))deleteName0=(void(*)(int))o;
 if(void*o=hook(0xec35c0,0xe92d40f0,0xe28d700c,F(filmStart)))filmStart0=(void*(*)(void*,int*,void*))o;
 if(void*o=hook(0x10972b8,0xe92d40f0,0xe28d700c,alignThunk(F(sceneDraw))))sceneDraw0=(void(*)(void*,void*,int))o;
 if(void*o=hook(0x1091300,0xe92d40f0,0xe28d700c,alignThunk(F(levelDraw))))levelDraw0=(void(*)(void*,void*,int))o;
 if(void*o=hook(0x761138,0xe92d40f0,0xe28d700c,alignThunk(F(dateName))))dateName0=(void(*)(WideText*,WideText*))o;
 if(void*o=hook(0x60ecb4,0xe92d40f0,0xe28d700c,alignThunk(F(renderUI))))renderUI0=(void(*)(char*,char*))o;
 // -[EAGLView CreateFramebuffer:]: no multisampling, whatever the device type says
 // SendEventToUpSight: usage statistics of a service that is not used
 p32(0x189faf8,0xe92d40f0,0xe12fff1e,"statistics");
 if(p32(0x187fe6c,0xe3a01001,0xe3a01000,"msaa"))memset((void*)0x1a75f80,0,24);
}
