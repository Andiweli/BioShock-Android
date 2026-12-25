// Measuring aid, off by default: adb shell setprop debug.hsa.prof 1 (time per render target) or 2 (time per shader program, sources to files/prof).
// 3 = where the render thread waits (no glFinish). debug.hsa.x: 1 = tiny picture (shows the cost without pixels), read at start: 16 = no trilinear filter, 32 = ground without reflection, 256 = no thread of its own for the driver.
// glFinish after every step makes the frame slower, only the shares count.
#pragma once
#include <sys/system_properties.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <algorithm>
#include <set>
#include <array>
#include <dlfcn.h>
struct ProfE{double t;int draws;long verts;int w,h;};
static int profOn,profFrames;static long profThread;static GLuint profFB,profProg;static int profW,profH;static double profT0;static std::map<unsigned,ProfE>profAcc;
long g_waitThread;double g_waitMs;int g_waits;
static double profMs(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static int profX;static double profC[10];static int profN[10];
static int g_bufNew,g_bufAgain;
static bool profMine(){return profOn&&profThread==(long)pthread_self();}
struct ProfT{double t;int k;ProfT(int k):t(profOn==3&&profMine()?profMs():0),k(k){}~ProfT(){if(t){profC[k]+=profMs()-t;profN[k]++;}}};
static int profProp(const char*n){char b[PROP_VALUE_MAX]="";__system_property_get(n,b);return atoi(b);}
static double profCpu(){timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static void profPass(GLuint next){if(!profMine())return;if(profOn==1){glFinish();double t=profMs();auto&e=profAcc[profFB];e.t+=t-profT0;if(profW>e.w){e.w=profW;e.h=profH;}profT0=t;}profFB=next;}
// debug.hsa.x 64, read at start: all shader sources to files/prof/<number>.txt and the list which program uses which (the game deletes its shaders after linking)
static std::map<GLuint,int>g_shFile;
static void profSource(GLuint sh,const std::string&s){std::string d=g_docs+"/../prof";mkdir(d.c_str(),0777);static std::map<size_t,int>known;size_t h=std::hash<std::string>()(s);auto i=known.find(h);int n;if(i!=known.end())n=i->second;else{n=(int)known.size()+1;known[h]=n;if(FILE*o=fopen((d+"/"+std::to_string(n)+".txt").c_str(),"wb")){fwrite(s.data(),1,s.size(),o);fclose(o);}}g_shFile[sh]=n;}
static void profAttach(GLuint p,GLuint s){if(FILE*o=fopen((g_docs+"/../prof/list.txt").c_str(),"ab")){fprintf(o,"%u %d\n",p,g_shFile[s]);fclose(o);}}
static void profBefore(){if(profOn==2&&profMine()){glFinish();profT0=profMs();}}
static void profDraw(int n){if(!profMine())return;auto&e=profAcc[profOn==1?profFB:profProg];e.draws++;e.verts+=n;if(profOn==2){glFinish();e.t+=profMs()-profT0;e.w=profW;e.h=profH;}}
static void profDump(GLuint p){std::string d=g_docs+"/../prof";mkdir(d.c_str(),0777);GLuint sh[4];GLsizei n=0;glGetAttachedShaders(p,4,&n,sh);for(int i=0;i<n;i++){GLint ty=0,l=0;glGetShaderiv(sh[i],GL_SHADER_TYPE,&ty);glGetShaderiv(sh[i],GL_SHADER_SOURCE_LENGTH,&l);std::string b(l+1,0);glGetShaderSource(sh[i],l+1,nullptr,&b[0]);char f[32];snprintf(f,32,"/%u.%s",p,ty==GL_VERTEX_SHADER?"vs":"fs");if(FILE*o=fopen((d+f).c_str(),"wb")){fwrite(b.data(),1,strlen(b.c_str()),o);fclose(o);}}}
// 4 = samples: where in the game code the render thread stands (call site, also while it waits inside the driver)
#include <errno.h>
#include <signal.h>
#include <ucontext.h>
#include <sys/syscall.h>
#include <unistd.h>
extern uptr g_text0,g_text1,g_slide;
static volatile int profTid,profSn;static uptr profS[1024][7];int g_gameTid;
static int profPipe[2]={-1,-1};static bool profReadable(uptr a){if(profPipe[1]<0)return false;char c;if(write(profPipe[1],(void*)a,1)!=1)return false;return read(profPipe[0],&c,1)==1;}
static void profSig(int,siginfo_t*,void*u){int n=profSn;if(n>=1024)return;auto&c=((ucontext_t*)u)->uc_mcontext;
#ifdef __aarch64__
 uptr pc=c.pc,lr=c.regs[30],sp=c.sp;
#else
 uptr pc=c.arm_pc,lr=c.arm_lr,sp=c.arm_sp;
#endif
 auto in=[](uptr a){return a>=g_text0&&a<g_text1;};uptr*o=profS[n];memset(o,0,sizeof profS[0]);o[0]=pc;int k=1;if(in(pc))o[k++]=pc;
 // the game keeps (previous frame, return address) pairs: the first pair that leads on to two more is a real one
 uptr end=(sp+4096)&~(uptr)4095;int er=errno;while(end<sp+0x6000&&profReadable(end))end+=4096;errno=er; // a young thread has little stack
 auto pair=[&](uptr f){uptr*q=(uptr*)f;return f>=sp&&f+8<end&&!(f&3)&&q[0]>f&&q[0]<f+0x4000&&in(q[1]&~(uptr)1);};
 for(uptr f=sp;f+8<sp+0x1800&&f+8<end;f+=4)if(pair(f)&&pair(*(uptr*)f)&&pair(**(uptr**)f)){while(k<7&&pair(f)){o[k++]=((uptr*)f)[1];f=*(uptr*)f;}break;}profSn=n+1;}
static void*profSampler(void*){for(;;){usleep(3000);int who=profOn==5?g_gameTid:profTid;if(profOn>=4&&who)syscall(__NR_tgkill,getpid(),who,SIGPROF);}return nullptr;}
static void profSamples(){bool who=true;for(int i=0;i<std::min((int)profSn,64);i++)for(int j=1;j<7;j++)if(profS[i][j]-g_slide-0xa846f8<0x36f8)who=false;if(FILE*sf=(mkdir((g_docs+"/../prof").c_str(),0777),fopen((g_docs+"/../prof/samples"+(who?"4":"5")+".txt").c_str(),"ab"))){for(int i=0;i<std::min((int)profSn,1024);i++){Dl_info di;uptr pc=profS[i][0];if(pc>=g_text0&&pc<g_text1)fprintf(sf,"img");else if(dladdr((void*)pc,&di)&&di.dli_fname){const char*s=strrchr(di.dli_fname,'/');fprintf(sf,"%s:%s",s?s+1:di.dli_fname,di.dli_sname?di.dli_sname:"?");}else fprintf(sf,"?");for(int j=1;j<7;j++)if(profS[i][j])fprintf(sf," %lx",(long)(profS[i][j]-g_slide));fputc('\n',sf);}fclose(sf);}std::map<std::array<uptr,6>,int>h;std::map<uptr,int>m;int n=profSn;for(int i=0;i<n;i++){{std::array<uptr,6>a;for(int j=0;j<6;j++)a[j]=profS[i][j+1];h[a]++;}Dl_info d;if(profS[i][0]<g_text0||profS[i][0]>=g_text1)m[dladdr((void*)profS[i][0],&d)?(uptr)d.dli_fbase:0]++;else m[1]++;}
 std::vector<std::pair<int,std::array<uptr,6>>>v;for(auto&x:h)v.push_back({x.second,x.first});std::sort(v.rbegin(),v.rend());LOG("prof4 %d samples",n);for(auto&x:m){Dl_info d;LOG("prof4 %3d%% in %s",x.second*100/(n?n:1),x.first==1?"game code":x.first&&dladdr((void*)x.first,&d)&&d.dli_fname?d.dli_fname:"kernel or unknown");}
 for(size_t i=0;i<v.size()&&i<16;i++){std::string s;char q[20];for(uptr a:v[i].second)if(a){snprintf(q,20," %lx",(long)(a-g_slide));s+=q;}LOG("prof4 %3d%% img%s",v[i].first*100/(n?n:1),s.c_str());}}
static void profPresent(){static bool st;if(profOn>=4&&!st){st=true;if(profPipe[0]<0)pipe(profPipe);profTid=syscall(__NR_gettid);struct sigaction a;memset(&a,0,sizeof a);a.sa_sigaction=profSig;a.sa_flags=SA_SIGINFO|SA_RESTART;sigaction(SIGPROF,&a,nullptr);pthread_t t;pthread_create(&t,nullptr,profSampler,nullptr);}static double last;static std::set<unsigned>seen;profThread=(long)pthread_self();if(profOn){profPass(profFB);profFrames++;}double t=profMs();if(t-last<3000)return;last=t;if(profOn>=4&&profSn){int k=profOn;profOn=0;profSamples();profOn=k;}profSn=0;
 if(profOn&&profOn<3&&profFrames){std::vector<std::pair<unsigned,ProfE>>v(profAcc.begin(),profAcc.end());std::sort(v.begin(),v.end(),[](const std::pair<unsigned,ProfE>&a,const std::pair<unsigned,ProfE>&b){return a.second.t>b.second.t;});double f=profFrames;
  for(size_t i=0;i<v.size()&&i<12;i++){auto&e=v[i].second;LOG("prof%d %s %u: %.1f ms, %.1f draws, %.0f vertices, %dx%d",profOn,profOn==1?"target":"program",v[i].first,e.t/f,e.draws/f,e.verts/f,e.w,e.h);if(profOn==2&&i<8&&seen.insert(v[i].first).second)profDump(v[i].first);}}
 static double cpu;double c=profCpu();if(profOn==3&&profFrames){double f=profFrames;static const char*nm[10]={"swap","upload","fence","draw","clear","get","finish","flush","error","status"};std::string o;char q[60];for(int i=0;i<10;i++)if(profN[i]){snprintf(q,60," %s %.1f ms/%.1fx",nm[i],profC[i]/f,profN[i]/f);o+=q;}LOG("prof3 buffers made %d, used again %d",g_bufNew,g_bufAgain);LOG("prof3 cpu %.1f ms%s wait %.1f ms/%.1fx",(c-cpu)/f,o.c_str(),g_waitMs/f,g_waits/f);}g_waitMs=0;g_waits=0;g_waitThread=profThread;cpu=c;memset(profC,0,sizeof profC);memset(profN,0,sizeof profN);
 profX=profProp("debug.hsa.x");profOn=profProp("debug.hsa.prof");if(profOn==6)profOn=0;profAcc.clear();profFrames=0;profT0=profMs();}
// 6, read at start: all threads that run, every 10 ms, and every 100 ms also those that wait, to files/prof/all.txt (for loading, when no pictures are shown)
static volatile int allN,allTid,allAt;static uptr allS[7];static void allSig(int s,siginfo_t*i,void*u){int was=profSn;profSn=1023;uptr keep[7];profSig(s,i,u);memcpy((void*)allS,profS[1023],sizeof allS);profSn=was;__atomic_store_n(&allN,1,__ATOMIC_RELEASE);}
#include <dirent.h>
#include <fcntl.h>
void profAll(){if(profProp("debug.hsa.prof")!=6)return;if(profPipe[0]<0)pipe(profPipe);struct sigaction a;memset(&a,0,sizeof a);a.sa_sigaction=allSig;a.sa_flags=SA_SIGINFO|SA_RESTART|SA_ONSTACK;sigaction(SIGPROF,&a,nullptr);pthread_t t;pthread_create(&t,nullptr,[](void*)->void*{mkdir((g_docs+"/../prof").c_str(),0777);std::string mem;mem.reserve(6<<20);char ln[400];double t0=profMs();int me=syscall(__NR_gettid);for(int n=0;profMs()-t0<300e3&&(n%50||profProp("debug.hsa.prof")==6);n++){
 if(DIR*d=opendir("/proc/self/task")){while(auto*e=readdir(d)){int tid=atoi(e->d_name);if(!tid||tid==me)continue;char p[64],b[256]="";snprintf(p,64,"/proc/self/task/%d/stat",tid);int h=open(p,O_RDONLY);if(h<0)continue;ssize_t r=read(h,b,255);close(h);if(r<=0)continue;b[r]=0;char*q=strrchr(b,')');char st=q?q[2]:'?';if(st!='R'&&st!='D'&&n%10)continue;std::string name(strchr(b,'(')+1,q);allN=0;if(syscall(__NR_tgkill,getpid(),tid,SIGPROF))continue;for(int k=0;k<40&&!__atomic_load_n(&allN,__ATOMIC_ACQUIRE);k++)usleep(100);if(!allN)continue;
   int q2=snprintf(ln,400,"%d %c %d %s|",(int)(profMs()-t0),st,tid,name.c_str());Dl_info di;uptr pc=allS[0];if(pc>=g_text0&&pc<g_text1)q2+=snprintf(ln+q2,400-q2,"img");else if(dladdr((void*)pc,&di)&&di.dli_fname){const char*s=strrchr(di.dli_fname,'/');s=s?s+1:di.dli_fname;if(!strcmp(s,"libbsi.so")||!di.dli_sname)q2+=snprintf(ln+q2,400-q2,"%s:+%lx",s,(long)(pc-(uptr)di.dli_fbase));else q2+=snprintf(ln+q2,400-q2,"%s:%s",s,di.dli_sname);}else q2+=snprintf(ln+q2,400-q2,"?");for(int j=1;j<7;j++)if(allS[j])q2+=snprintf(ln+q2,400-q2," %lx",(long)(allS[j]-g_slide));mem+=ln;mem+='\n';}closedir(d);}usleep(8000);}
 if(FILE*f=fopen((g_docs+"/../prof/all.txt").c_str(),"wb")){fwrite(mem.data(),1,mem.size(),f);fclose(f);LOG("prof: written");}return nullptr;},nullptr);pthread_detach(t);}
