// Changes to the original program code. Every place is checked first: a different version of the game is left alone.
#include "hsa.h"
#include <sys/syscall.h>
#include <unistd.h>
#include <mutex>
static bool p32(uptr a,uint32_t was,uint32_t now,const char*what){uint32_t*p=(uint32_t*)a;if(*p!=was){LOG("patch %s: other code at %lx (%08x)",what,(unsigned long)a,*p);return false;}*p=now;return true;}
static void jump(uptr a,void*to){uint32_t*p=(uint32_t*)a;p[0]=0xe51ff004;p[1]=(uint32_t)(uptr)to;} // ldr pc,[pc,#-4]
void*hook(uptr at,uint32_t w0,uint32_t w1,void*to);float pointScale();
// ---- test builds: the engine's own console, run in the game thread before it reads the controller (MainActivity takes the text)
static std::mutex conLock;static std::vector<std::string>conQueue;extern std::atomic<int>g_dump;void consoleCommand(const std::string&s){if(s=="#frame"||s=="#bench"){g_dump=s=="#frame"?1:-1;return;}std::lock_guard<std::mutex>g(conLock);conQueue.push_back(s);}
// The pages "Pause" (also "load game" in the title), "save" and "load" open without a selected entry, the first press of up or down then takes the first button of the list, which is "help" or "back".
// With a controller the uppermost entry is selected as soon as the page has been there for a moment (not at once: a second press of A must not load or save anything).
extern volatile bool g_hideTouch;double nowSec();
// B on the pages "save" and "load" does what the button "back" does
std::atomic<bool>g_pageBack;
static void menuSelect(){static auto inst=(char**)guestSymbol("__ZN3ISE14ISEUIInterface7m_pInstE");static double since;if(!inst||!*inst)return;char*i=*inst;auto str=[](char*s){return((const char*(*)(void*))0x10a3dc0)(s);};auto press=[&](int k){((void(*)(char*,int))0x10bff60)(i,k);};
 char*top=*(int*)(i+56)>0?*(char**)(*(char**)(i+48)+8):nullptr;bool back=g_pageBack.exchange(false),pause=top&&!strcmp(str(top+4),"Pause");static const char load[]="Pause.SaveLoad.",button[]="Pause.SaveLoad.BIK_PauseMenu_Button";
 // after a change of page the selection still names a button of the page before, which nobody sees any more
 if(pause&&g_hideTouch&&*str(i+100)){std::string s=str(i+100);auto seen=[&](const std::string&n){char*e=((char*(*)(char*,const char*))0x10bd7f4)(top,n.c_str());return e&&e[32]&&e[33];};bool ok=true;for(size_t p=s.find('.',6);ok&&p!=s.npos;p=s.find('.',p+1))ok=seen(s.substr(0,p));if(!ok||!seen(s))((void(*)(char*))0x10c1454)(i);}
 if(back&&pause&&!strncmp(str(i+100),load,15)){for(int n=0;n<8&&strcmp(str(i+100),button);n++)press(3);if(!strcmp(str(i+100),button)){char*e=((char*(*)())0x5f9f40)();((int(*)(char*,int,int,int))0x60b1e0)(e,164,3,0);}return;}
 if(!g_hideTouch||!pause||*str(i+100)){since=0;return;}double t=nowSec();if(!since)since=t;if(t-since<0.6)return;since=0;
 press(3);for(int n=0;n<8;n++){std::string was=str(i+100);press(2);if(was==str(i+100))break;}}
// When a page of the menus is closed (AISEUIScreen::execUnloadUIPackageFile) the engine removes unused objects and names, while the render thread may still be drawing the last picture and look up a name:
// a rare crash in FName::Init, seen when the pause menu was opened. Everywhere else the engine waits for the render thread first (FThreadLockStepExecution::BlockIfWorkerBusy), and names are only touched under
// FName::NameTableCS. Both are made up for here.
double nowSec();// The level also keeps two lists of objects it deletes at the start of the next picture (ULevel::CleanupDestroyed). What the clean-up has already deleted is taken out of them.
static char*g_level;static void(*destroyed0)(char*,int);static void destroyed(char*level,int force){g_level=level;destroyed0(level,force);}
struct Objects{char**p;int n;};static bool alive(char*o){auto a=(Objects*)0x24839d4;for(int i=0;i<a->n;i++)if(a->p[i]==o)return true;return false;}
static void(*collect0)(unsigned long long);static void collect(unsigned long long keep){void*step=*(void**)0x248b3c8;if(step)((void(*)(void*))0x5dae0c)(step);collect0(keep);
 if(!g_level||!alive(g_level))return;for(int at:{352,340}){char**l=*(char***)(g_level+at);int n=*(int*)(g_level+at+4);for(int i=0;i<n;i++)if(l[i]&&!alive(l[i]))l[i]=nullptr;}}
static void(*deleteName0)(int);static void deleteName(int i){static auto lock=(int(*)(void*))resolveSymbol("_pthread_mutex_lock"),unlock=(int(*)(void*))resolveSymbol("_pthread_mutex_unlock");char*cs=*(char**)0x247b924;if(cs)lock(cs+4);deleteName0(i);if(cs)unlock(cs+4);}
// tests: "?name" lists the actors whose name contains it, "@actor x y z yaw" puts an actor somewhere
static void actors(const std::string&s){struct A{char**p;int n;}*o=(A*)0x24839d4;static int buf[2048];float x,y,z;int yaw;char want[128];bool go=s[0]=='@'&&sscanf(s.c_str()+1,"%127s %f %f %f %d",want,&x,&y,&z,&yaw)==5;std::string w=go?want:s.substr(1);int shown=0;
 for(int i=0;i<o->n&&shown<60;i++){char*a=o->p[i];if(!a)continue;buf[0]=0;((void(*)(void*,int*))0x590c24)(a,buf);std::string n;for(int*c=buf;*c&&n.size()<300;c++)n+=*c<128?(char)*c:'?';if(n.find(w)==n.npos)continue;if(n.find(w)>n.find(' ')||n.find("Default__")!=n.npos)continue;float*l=(float*)(a+448);int*r=(int*)(a+460);shown++;
  if(go){char*lv=*(char**)(a+228);int ok=((int(*)(char*,char*,float,float,float,int,int,int,int))(*(uptr**)lv)[77])(lv,a,x,y,z,0,1,0,1);r[1]=yaw;LOG("moved %s: %d",n.c_str(),ok);}else LOG("actor %s at %.0f %.0f %.0f rot %d %d",n.c_str(),l[0],l[1],l[2],r[0],r[1]);}}
static void(*padFrame0)(void*,uptr);extern int g_gameTid;static void padFrame(void*v,uptr dt){if(!g_gameTid)g_gameTid=(int)syscall(__NR_gettid);std::vector<std::string>q;{std::lock_guard<std::mutex>g(conLock);q.swap(conQueue);}
 // "!command": the same with the answer in the log
 for(auto&s:q)if(s[0]=='!'){static void**en=(void**)guestSymbol("_GEngine");static std::string out;struct Dev{void**v;int pad[8];}d={};typedef void(*Fn)();static Fn v[8];for(auto&x:v)x=[]{};v[2]=(Fn)(void(*)(void*,const int*,int))[](void*,const int*p,int){for(;p&&*p;p++)out+=*p<128?(char)*p:'?';out+='\n';};d.v=(void**)v;std::vector<int>w(s.begin()+1,s.end());w.push_back(0);
  out.clear();if(en&&*en)((int(*)(void*,const int*,void*))0xa6737c)(*en,w.data(),&d);LOG("console: %s",s.c_str());for(size_t p=0;p<out.size()&&p<60000;p+=900)LOG("> %s",out.substr(p,900).c_str());s="";}
 for(auto&s:q){if(s.empty())continue;if(s[0]=='?'||s[0]=='@'){actors(s);continue;}static void*f=guestSymbol("__Z20EngineConsoleCommandRK11TStringBaseI14TSIMDAllocatorE");std::vector<uint32_t>w(s.begin(),s.end());w.push_back(0);struct{const uint32_t*p;int n,cap;}t={w.data(),(int)w.size(),(int)w.size()};LOG("console: %s",s.c_str());if(f)((void(*)(void*))f)(&t);LOG("console done");}
 menuSelect();padFrame0(v,dt);}
// The game lays its interface out in points (568x320) and draws them one to one as pixels. The canvas matrix enlarges it to the real screen.
// FPlayerSceneNode::RenderCachedData draws the whole 3D picture
static void*(*filmStart0)(void*,int*,void*);static void*filmStart(void*c,int*name,void*s){void*r=filmStart0(c,name,s);struct WS{int*p;int n,m;}n={};((void(*)(WS*,int*))(0x58cd28+g_slide))(&n,name);auto t=[](int*p,int k){std::string s;for(int i=0;p&&i<k&&i<60&&p[i];i++)s+=(char)p[i];return s;};LOG("game page %s film %s",t(n.p,n.n).c_str(),r?t(*(int**)((char*)r+116),*(int*)((char*)r+120)).c_str():"-");return r;}
void scenePass(bool begin);static void(*sceneDraw0)(void*,void*,int);static void sceneDraw(void*n,void*r,int a){scenePass(true);sceneDraw0(n,r,a);scenePass(false);}
// While a controller is used, the buttons that are only there for the finger are not handed to the renderer. The game itself does not notice; a touch brings them back.
// An interface element: name with the whole path ("HUD.WeaponPad.ReloadButton") at +8, its drawing request at +136. Progress bars pass further requests of their own, they are told apart by the caller:
// only ISEUIObject::Update (return address 0x10c9018) passes the one inside the element.
volatile bool g_hideTouch;static void(*uiRequest0)(char*);
static bool forFinger(char*o){static const char*const names[]={"BIK_HUD_CrouchButton","WeaponPad","PauseButton","MapButton","ReloadButton","ShootingButton","LeftPad","LeftTouchPoint","RightTouchPoint","WP_Selected","Arrow_Ammo","Arrow_Crouch","Arrow_Map","Arrow_Pause"};
 const char*n=*(char**)(o+8);if(!n||strncmp(n,"HUD.",4))return false;n+=4;for(auto k:names){size_t l=strlen(k);if(!strncmp(n,k,l)&&(!n[l]||n[l]=='.'))return true;}return false;}
static void uiRequest(char*r){if(g_hideTouch&&__builtin_return_address(0)==(void*)0x10c9018&&forFinger(r-136))return;uiRequest0(r);}
static void uiWatch(){auto slot=(void(**)(char*))0x248c2f4;if(*slot&&*slot!=uiRequest){uiRequest0=*slot;*slot=uiRequest;}}
static void(*renderUI0)(char*,char*);
static void renderUI(char*engine,char*canvas){uiWatch();char*u=canvas?*(char**)(canvas+144):nullptr;float s=pointScale();if(!u||s==1){renderUI0(engine,canvas);return;}
 auto flush=(void(*)(char*))0xbad65c;float*m=(float*)(u+112);flush(u);for(int i=0;i<8;i++)m[i]*=s;renderUI0(engine,canvas);flush(u);for(int i=0;i<8;i++)m[i]/=s;}
void patchCode(char*,size_t){
 if(void*o=hook(0x1862424,0xe92d40f0,0xe28d700c,alignThunk(F(padFrame))))padFrame0=(void(*)(void*,uptr))o;
 if(void*o=hook(0x5a30c0,0xe92d40f0,0xe28d700c,alignThunk(F(collect))))collect0=(void(*)(unsigned long long))o;
 if(void*o=hook(0xad88dc,0xe92d40f0,0xe28d700c,alignThunk(F(destroyed))))destroyed0=(void(*)(char*,int))o;
 if(void*o=hook(0x58c220,0xe92d40f0,0xe28d700c,alignThunk(F(deleteName))))deleteName0=(void(*)(int))o;
 if(void*o=hook(0xec35c0,0xe92d40f0,0xe28d700c,F(filmStart)))filmStart0=(void*(*)(void*,int*,void*))o;
 if(void*o=hook(0x10972b8,0xe92d40f0,0xe28d700c,alignThunk(F(sceneDraw))))sceneDraw0=(void(*)(void*,void*,int))o;
 if(void*o=hook(0x60ecb4,0xe92d40f0,0xe28d700c,alignThunk(F(renderUI))))renderUI0=(void(*)(char*,char*))o;
 // -[EAGLView CreateFramebuffer:]: no multisampling, whatever the device type says
 // SendEventToUpSight: usage statistics of a service that is not used
 p32(0x189faf8,0xe92d40f0,0xe12fff1e,"statistics");
 if(p32(0x187fe6c,0xe3a01001,0xe3a01000,"msaa"))memset((void*)0x1a75f80,0,24);
}
