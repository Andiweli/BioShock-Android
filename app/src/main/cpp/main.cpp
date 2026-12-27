// Entry points from Java, game thread, crash log.
#include "hsa.h"
#include <jni.h>
#include <pthread.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/system_properties.h>
#include <sys/stat.h>
#include <android/native_window_jni.h>
volatile bool g_quit,g_paused;extern int g_memMB;extern std::string g_lang,g_country;
void later(double s,std::function<void()>f);double nowSec();void touchEvent(int id,int phase,float x,float y);void padConnected(bool on);void padPause();void appEvent(int e);void glWindowChanged(ANativeWindow*w);void audioPause(bool p);
void setupExceptions();void setupSys2();void silenceServices();
static struct sigaction old[32];
std::string memAt(uptr a){int fd[2];if(pipe(fd))return"";uptr b[12]={};std::string r;if(write(fd[1],(void*)a,sizeof b)==(ssize_t)sizeof b&&read(fd[0],b,sizeof b)>0)for(uptr v:b){char t[40];snprintf(t,40,"%lx ",(unsigned long)v);r+=t;}close(fd[0]);close(fd[1]);return r;}
// the memory areas around some addresses; reads the list without taking memory of its own
static void mapsLog(std::initializer_list<uptr>a){int f=open("/proc/self/maps",O_RDONLY);if(f<0)return;static char buf[8192];size_t have=0;char last[200]="";bool shown=false,after=false;for(;;){ssize_t n=read(f,buf+have,sizeof buf-1-have);if(n<=0)break;have+=n;buf[have]=0;char*l=buf;for(char*e;(e=strchr(l,'\n'));l=e+1){*e=0;unsigned long x=0,y=0;sscanf(l,"%lx-%lx",&x,&y);bool hit=false;for(uptr v:a)hit|=v>=x&&v<=y;if(hit||after){if(hit&&!shown&&*last)LOG("map %s",last);LOG("map %s",l);}after=hit;shown=hit;snprintf(last,sizeof last,"%s",l);}have-=l-buf;memmove(buf,l,have);}close(f);}
static void onSig(int s,siginfo_t*i,void*c){ucontext_t*u=(ucontext_t*)c;static volatile int busy;if(__sync_add_and_fetch(&busy,1)>1){for(;;)pause();}
 auto&m=u->uc_mcontext;char nm[40]="",pt[64];snprintf(pt,64,"/proc/self/task/%d/comm",gettid());if(int f=open(pt,O_RDONLY);f>=0){ssize_t n=read(f,nm,39);if(n>0)nm[n-(nm[n-1]=='\n')]=0;close(f);}
 LOG("SIGNAL %d addr %p thread %d %s pc %08lx lr %08lx",s,i->si_addr,gettid(),nm,m.arm_pc,m.arm_lr);LOG("r0 %08lx r1 %08lx r2 %08lx r3 %08lx r4 %08lx r5 %08lx r6 %08lx",m.arm_r0,m.arm_r1,m.arm_r2,m.arm_r3,m.arm_r4,m.arm_r5,m.arm_r6);LOG("r7 %08lx r8 %08lx r9 %08lx r10 %08lx r11 %08lx r12 %08lx sp %08lx",m.arm_r7,m.arm_r8,m.arm_r9,m.arm_r10,m.arm_fp,m.arm_ip,m.arm_sp);
 {uptr*w=(uptr*)(m.arm_sp&~(uptr)3);for(int k=0;k<96;k+=8)LOG("stack %08lx %08lx %08lx %08lx %08lx %08lx %08lx %08lx",(unsigned long)w[k],(unsigned long)w[k+1],(unsigned long)w[k+2],(unsigned long)w[k+3],(unsigned long)w[k+4],(unsigned long)w[k+5],(unsigned long)w[k+6],(unsigned long)w[k+7]);LOG("own code at %lx",(unsigned long)onSig);}
 mapsLog({(uptr)i->si_addr,m.arm_pc,m.arm_lr,m.arm_r1,m.arm_r2});
 LOG("r0 -> %s",memAt(m.arm_r0).c_str());LOG("r4 -> %s",memAt(m.arm_r4).c_str());backtraceLog(m.arm_pc,m.arm_lr,m.arm_sp);sigaction(s,&old[s],nullptr);busy=0;}
// every thread needs its own stack for the signal handler
void threadSetup(){static pthread_key_t k;static pthread_once_t once=PTHREAD_ONCE_INIT;pthread_once(&once,[]{pthread_key_create(&k,[](void*p){stack_t s={};s.ss_flags=SS_DISABLE;s.ss_size=65536;sigaltstack(&s,nullptr);free(p);});});if(pthread_getspecific(k))return;lowStackStarted();void*p=malloc(65536);pthread_setspecific(k,p);stack_t ss={};ss.ss_sp=p;ss.ss_size=65536;sigaltstack(&ss,nullptr);}
std::string g_binary;
void fixTexts(const std::string&bundle,const std::string&dir);void*gameThread(void*){pthread_setname_np(pthread_self(),"BSMain");threadSetup();struct sigaction a;memset(&a,0,sizeof a);a.sa_sigaction=onSig;a.sa_flags=SA_SIGINFO|SA_ONSTACK;for(int s:{SIGSEGV,SIGBUS,SIGILL,SIGABRT,SIGFPE,SIGTRAP})sigaction(s,&a,&old[s]);
 fixTexts(g_bundle,g_docs+"/../texts");setupObjC();setupSys();setupSys2();setupExceptions();setupApple();setupGL();setupAudio();if(!loadImage(g_binary.c_str()))return nullptr;silenceServices();runInitialisers();initAppleLate();chdir(g_bundle.c_str());void profAll();profAll();LOG("starting the game");static const char*av[]={"bioshock",nullptr};int r=((int(*)(int,const char**))guestEntry())(1,av);LOG("game ended %d",r);return nullptr;}
#define J(r,n) extern "C" JNIEXPORT r JNICALL Java_com_ast_bioshockios_MainActivity_##n
J(jboolean,nReserve)(JNIEnv*,jclass){return reserveImage();}
J(void,nInit)(JNIEnv*e,jclass,jstring dir,jstring lang,jstring country,jboolean tablet,jint memMB){auto s=[&](jstring j){const char*c=e->GetStringUTFChars(j,nullptr);std::string r=c;e->ReleaseStringUTFChars(j,c);return r;};std::string d=s(dir);g_bundle=d+"/bioshock.app";
 char t[PROP_VALUE_MAX]="";__system_property_get("debug.hsa.docs",t);g_docs=d+(*t=='1'?"/DocumentsTest":"/Documents"); // tests get their own folder for saved games
 g_binary=g_bundle+"/bioshock";mkdir(g_docs.c_str(),0777);g_lang=s(lang);g_country=s(country);g_tablet=tablet;g_memMB=memMB;}
J(void,nSurface)(JNIEnv*e,jclass,jobject sf,jint w,jint h){static bool started;ANativeWindow*n=sf?ANativeWindow_fromSurface(e,sf):nullptr;if(!started){if(!n)return;started=true;g_win=n;g_w=w;g_h=h;LOG("surface %dx%d",w,h);pthread_t t;pthread_attr_t at;pthread_attr_init(&at);lowInit();if(!lowStack(&at,8<<20))pthread_attr_setstacksize(&at,8<<20);pthread_create(&t,&at,gameThread,nullptr);return;}glWindowChanged(n);}
J(void,nTouch)(JNIEnv*,jclass,jint id,jint ph,jfloat x,jfloat y){touchEvent(id,ph,x,y);}
J(void,nAxes)(JNIEnv*,jclass,jfloat lx,jfloat ly,jfloat rx,jfloat ry,jfloat lt,jfloat rt){g_pad.lx=lx;g_pad.ly=ly;g_pad.rx=rx;g_pad.ry=ry;g_pad.lt=lt;g_pad.rt=rt;}
extern std::atomic<bool>g_pageBack,g_subPage;extern std::atomic<int>g_fingerPage; // one of the pages for the finger is open: only the D-pad, A and B (or Start) are for it, nothing else may reach the game behind it
void padButton(int b,bool d){if(d&&(b==1||(b==12&&g_fingerPage))){g_pageBack=true;if(g_subPage)return;}if(d&&g_fingerPage&&b&&(b<6||b>9))return;bool*p[]={&g_pad.a,&g_pad.b,&g_pad.x,&g_pad.y,&g_pad.l1,&g_pad.r1,&g_pad.up,&g_pad.down,&g_pad.left,&g_pad.right};static double t0[14];if(b<0||b>13)return;if(b==12&&d)padPause();bool*q=b<10?p[b]:b==12?&g_pad.start:b==13?&g_pad.back:nullptr;float*f=b==10?&g_pad.lt:&g_pad.rt;
 // the game samples once per frame: a very short press stays visible for a moment
 double wait=0;if(d)t0[b]=nowSec();else wait=0.07-(nowSec()-t0[b]);auto set=[=]{if(q)*q=d;else*f=d;};if(wait>0)later(wait,set);else mainPost(set);}
J(void,nButton)(JNIEnv*,jclass,jint b,jboolean d){padButton(b,d);}
// tests: "#keys [times*]a b x y l r U D L R S 800" presses buttons one after the other (l r = L1 R1, S = start), numbers are pauses in milliseconds
int menuBack();extern volatile bool g_hideTouch;void padKeys(std::string s){g_hideTouch=true;padConnected(true);pthread_t t;pthread_create(&t,nullptr,[](void*p)->void*{std::string s=*(std::string*)p;delete(std::string*)p;while(g_paused&&!g_quit)usleep(20000);usleep(300000);/* am start pauses the app for a moment, a press would get lost there */int times=1;size_t star=s.find('*');if(star!=s.npos){times=atoi(s.c_str());s=s.substr(star+1);}
 for(int n=0;n<times&&!g_quit;n++){LOG("keys: round %d",n+1);for(size_t i=0;i<s.size();){if(s[i]==' '){i++;continue;}if(isdigit(s[i])){int ms=atoi(&s[i]);while(i<s.size()&&isdigit(s[i]))i++;for(double t=nowSec()+ms/1000.;nowSec()<t;)usleep(20000);continue;}static const char k[]="abxylrUDLR  S";const char*f=strchr(k,s[i++]);if(!f)continue;if(*f=='b'&&menuBack())continue;auto wait=[]{for(double t=nowSec()+0.09;nowSec()<t;)usleep(10000);};padButton(f-k,true);wait();padButton(f-k,false);wait();}}LOG("keys: done");return nullptr;},new std::string(s));pthread_detach(t);}
void consoleCommand(const std::string&s);J(void,nConsole)(JNIEnv*e,jclass,jstring s){const char*c=e->GetStringUTFChars(s,nullptr);consoleCommand(c);e->ReleaseStringUTFChars(s,c);}
J(void,nQuiet)(JNIEnv*,jclass,jboolean on){extern bool g_quiet;g_quiet=on;}
int menuBack();J(jint,nMenuBack)(JNIEnv*,jclass){return menuBack();}
J(void,nPad)(JNIEnv*,jclass,jboolean on){padConnected(on);}
extern volatile bool g_hideTouch;J(void,nHideTouch)(JNIEnv*,jclass,jboolean on){g_hideTouch=on;}
J(void,nActive)(JNIEnv*,jclass,jboolean on){if(on)g_paused=false;appEvent(on);audioPause(!on);if(!on)usleep(100000),g_paused=true;}
