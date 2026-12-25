// Entry points from Java, game thread, crash log.
#include "hsa.h"
#include <jni.h>
#include <pthread.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <sys/system_properties.h>
#include <sys/stat.h>
#include <android/native_window_jni.h>
volatile bool g_quit,g_paused;extern int g_memMB;extern std::string g_lang,g_country;
void later(double s,std::function<void()>f);double nowSec();void touchEvent(int id,int phase,float x,float y);void padConnected(bool on);void padPause();void appEvent(int e);void glWindowChanged(ANativeWindow*w);void audioPause(bool p);
void setupExceptions();void setupSys2();void silenceServices();
static struct sigaction old[32];
std::string memAt(uptr a){int fd[2];if(pipe(fd))return"";uptr b[12]={};std::string r;if(write(fd[1],(void*)a,sizeof b)==(ssize_t)sizeof b&&read(fd[0],b,sizeof b)>0)for(uptr v:b){char t[40];snprintf(t,40,"%lx ",(unsigned long)v);r+=t;}close(fd[0]);close(fd[1]);return r;}
static void onSig(int s,siginfo_t*i,void*c){ucontext_t*u=(ucontext_t*)c;static volatile int busy;if(__sync_add_and_fetch(&busy,1)>1){for(;;)pause();}
 LOG("SIGNAL %d addr %p thread %d",s,i->si_addr,gettid());
 auto&m=u->uc_mcontext;LOG("r0 %08lx r1 %08lx r2 %08lx r3 %08lx r4 %08lx r5 %08lx r6 %08lx",m.arm_r0,m.arm_r1,m.arm_r2,m.arm_r3,m.arm_r4,m.arm_r5,m.arm_r6);LOG("r7 %08lx r8 %08lx r9 %08lx r10 %08lx r11 %08lx r12 %08lx sp %08lx",m.arm_r7,m.arm_r8,m.arm_r9,m.arm_r10,m.arm_fp,m.arm_ip,m.arm_sp);
 LOG("r0 -> %s",memAt(m.arm_r0).c_str());LOG("r4 -> %s",memAt(m.arm_r4).c_str());backtraceLog(m.arm_pc,m.arm_lr,m.arm_sp);sigaction(s,&old[s],nullptr);busy=0;}
// every thread needs its own stack for the signal handler
void threadSetup(){static pthread_key_t k;static pthread_once_t once=PTHREAD_ONCE_INIT;pthread_once(&once,[]{pthread_key_create(&k,[](void*p){stack_t s={};s.ss_flags=SS_DISABLE;s.ss_size=65536;sigaltstack(&s,nullptr);free(p);});});if(pthread_getspecific(k))return;lowStackStarted();void*p=malloc(65536);pthread_setspecific(k,p);stack_t ss={};ss.ss_sp=p;ss.ss_size=65536;sigaltstack(&ss,nullptr);}
std::string g_binary;
void*gameThread(void*){pthread_setname_np(pthread_self(),"BSMain");threadSetup();struct sigaction a;memset(&a,0,sizeof a);a.sa_sigaction=onSig;a.sa_flags=SA_SIGINFO|SA_ONSTACK;for(int s:{SIGSEGV,SIGBUS,SIGILL,SIGABRT,SIGFPE,SIGTRAP})sigaction(s,&a,&old[s]);
 setupObjC();setupSys();setupSys2();setupExceptions();setupApple();setupGL();setupAudio();if(!loadImage(g_binary.c_str()))return nullptr;silenceServices();runInitialisers();initAppleLate();chdir(g_bundle.c_str());LOG("starting the game");static const char*av[]={"bioshock",nullptr};int r=((int(*)(int,const char**))guestEntry())(1,av);LOG("game ended %d",r);return nullptr;}
#define J(r,n) extern "C" JNIEXPORT r JNICALL Java_com_ast_bioshockios_MainActivity_##n
J(jboolean,nReserve)(JNIEnv*,jclass){return reserveImage();}
J(void,nInit)(JNIEnv*e,jclass,jstring dir,jstring lang,jstring country,jboolean tablet,jint memMB){auto s=[&](jstring j){const char*c=e->GetStringUTFChars(j,nullptr);std::string r=c;e->ReleaseStringUTFChars(j,c);return r;};std::string d=s(dir);g_bundle=d+"/bioshock.app";
 char t[PROP_VALUE_MAX]="";__system_property_get("debug.hsa.docs",t);g_docs=d+(*t=='1'?"/DocumentsTest":"/Documents"); // tests get their own folder for saved games
 g_binary=g_bundle+"/bioshock";mkdir(g_docs.c_str(),0777);g_lang=s(lang);g_country=s(country);g_tablet=tablet;g_memMB=memMB;}
J(void,nSurface)(JNIEnv*e,jclass,jobject sf,jint w,jint h){static bool started;ANativeWindow*n=sf?ANativeWindow_fromSurface(e,sf):nullptr;if(!started){if(!n)return;started=true;g_win=n;g_w=w;g_h=h;LOG("surface %dx%d",w,h);pthread_t t;pthread_attr_t at;pthread_attr_init(&at);lowInit();if(!lowStack(&at,8<<20))pthread_attr_setstacksize(&at,8<<20);pthread_create(&t,&at,gameThread,nullptr);return;}glWindowChanged(n);}
J(void,nTouch)(JNIEnv*,jclass,jint id,jint ph,jfloat x,jfloat y){touchEvent(id,ph,x,y);}
J(void,nAxes)(JNIEnv*,jclass,jfloat lx,jfloat ly,jfloat rx,jfloat ry,jfloat lt,jfloat rt){g_pad.lx=lx;g_pad.ly=ly;g_pad.rx=rx;g_pad.ry=ry;g_pad.lt=lt;g_pad.rt=rt;}
extern std::atomic<bool>g_pageBack;
J(void,nButton)(JNIEnv*,jclass,jint b,jboolean d){if(b==1&&d)g_pageBack=true;bool*p[]={&g_pad.a,&g_pad.b,&g_pad.x,&g_pad.y,&g_pad.l1,&g_pad.r1,&g_pad.up,&g_pad.down,&g_pad.left,&g_pad.right};static double t0[14];if(b<0||b>13)return;if(b==12&&d)padPause();bool*q=b<10?p[b]:b==12?&g_pad.start:b==13?&g_pad.back:nullptr;float*f=b==10?&g_pad.lt:&g_pad.rt;
 // the game samples once per frame: a very short press stays visible for a moment
 double wait=0;if(d)t0[b]=nowSec();else wait=0.07-(nowSec()-t0[b]);auto set=[=]{if(q)*q=d;else*f=d;};if(wait>0)later(wait,set);else mainPost(set);}
void consoleCommand(const std::string&s);J(void,nConsole)(JNIEnv*e,jclass,jstring s){const char*c=e->GetStringUTFChars(s,nullptr);consoleCommand(c);e->ReleaseStringUTFChars(s,c);}
J(void,nQuiet)(JNIEnv*,jclass,jboolean on){extern bool g_quiet;g_quiet=on;}
int menuBack();J(jint,nMenuBack)(JNIEnv*,jclass){return menuBack();}
J(void,nPad)(JNIEnv*,jclass,jboolean on){padConnected(on);}
extern volatile bool g_hideTouch;J(void,nHideTouch)(JNIEnv*,jclass,jboolean on){g_hideTouch=on;}
J(void,nActive)(JNIEnv*,jclass,jboolean on){if(on)g_paused=false;appEvent(on);audioPause(!on);if(!on)usleep(100000),g_paused=true;}
