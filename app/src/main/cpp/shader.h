// The game's shader programs. Before every level it makes some 300 of them, each compiled and linked twice; that is most of the loading time.
// A finished program is kept in shaders.bin where the driver allows it (OES_get_program_binary), and nothing is linked twice.
#include <unordered_map>
#include <array>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
typedef std::array<uint64_t,2> Key;struct KeyHash{size_t operator()(const Key&k)const{return(size_t)k[0];}};
static void mix(Key&k,const void*p,size_t n){const char*c=(const char*)p;for(uint64_t w;n;){size_t m=n<8?n:8;w=m;memcpy(&w,c,m);c+=m;n-=m;k[0]=(k[0]^w)*0x9E3779B97F4A7C15ull;k[0]^=k[0]>>29;k[1]=(k[1]+w)*0xC2B2AE3D27D4EB4Full;k[1]^=k[1]>>31;}}
struct ShSrc{std::string s;Key h;bool made;};struct ShBin{off64_t at;uint32_t n,fmt;};
struct ShProg{std::vector<GLuint>want,has;Key bind{{1,2}},done{{0,0}};};
static std::mutex shM;static std::unordered_map<GLuint,ShSrc>shSrc;static std::unordered_map<GLuint,ShProg>shProg;static std::unordered_map<Key,ShBin,KeyHash>shBin;
static int shFile=-1;static off64_t shEnd;static bool shInit;static double shT[4];static int shN[4];static const char*shWhy="";
static void(*pBin)(GLuint,GLenum,const void*,GLint);static void(*gBin)(GLuint,GLsizei,GLsizei*,GLenum*,void*);
static double shMs(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
struct ShT{int i;double t=shMs();~ShT(){shT[i]+=shMs()-t;shN[i]++;}};
struct ShHead{Key k;uint32_t n,fmt;Key sum;};
static void shOpen(){shInit=true;GLint nf=0;const char*e=(const char*)glGetString(GL_EXTENSIONS);if(!e||!strstr(e,"GL_OES_get_program_binary")){shWhy="driver cannot";return;}glGetIntegerv(0x87FE,&nf);if(nf<1){shWhy="no format";return;}
 pBin=(decltype(pBin))eglGetProcAddress("glProgramBinaryOES");gBin=(decltype(gBin))eglGetProcAddress("glGetProgramBinaryOES");if(!pBin||!gBin){shWhy="no function";return;}
 // the driver's name and version belong to the file: after a system update everything is made anew
 Key me{{7,1}};for(GLenum q:{GL_VENDOR,GL_RENDERER,GL_VERSION}){const char*s=(const char*)glGetString(q);if(s)mix(me,s,strlen(s));}
 shFile=open((g_docs+"/../shaders.bin").c_str(),O_RDWR|O_CREAT|O_CLOEXEC,0666);if(shFile<0){shWhy="no file";return;}
 Key was{{0,0}};if(pread64(shFile,&was,sizeof was,0)!=(ssize_t)sizeof was||was!=me){if(ftruncate(shFile,0)||pwrite64(shFile,&me,sizeof me,0)!=(ssize_t)sizeof me){close(shFile);shFile=-1;shWhy="cannot write";return;}}
 shEnd=sizeof me;struct stat64 st;fstat64(shFile,&st);ShHead h;while(shEnd+(off64_t)sizeof h<=st.st_size&&pread64(shFile,&h,sizeof h,shEnd)==(ssize_t)sizeof h&&h.n&&h.n<(8u<<20)&&shEnd+(off64_t)sizeof h+h.n<=st.st_size){shBin[h.k]={shEnd+(off64_t)sizeof h,h.n,h.fmt};shEnd+=sizeof h+h.n;}
 LOG("shaders: %d finished programs on disk, %d KB",(int)shBin.size(),(int)(shEnd>>10));}
static bool shOk(GLuint p){GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);return ok;}
static bool shFromDisk(GLuint p,const Key&k){auto i=shBin.find(k);if(i==shBin.end())return false;ShT t{2};std::vector<char>b(i->second.n);ShHead h;off64_t a=i->second.at;Key s{{3,4}};
 if(pread64(shFile,&h,sizeof h,a-sizeof h)==(ssize_t)sizeof h&&pread64(shFile,b.data(),b.size(),a)==(ssize_t)b.size()){mix(s,b.data(),b.size());if(s==h.sum){pBin(p,i->second.fmt,b.data(),(GLint)b.size());while(glGetError());if(shOk(p))return true;}}
 shBin.erase(i);return false;}
static void shToDisk(GLuint p,const Key&k){if(shFile<0)return;ShT t{3};GLint n=0;glGetProgramiv(p,0x8741,&n);if(n<=0||n>=(8<<20))return;std::vector<char>b(sizeof(ShHead)+n);GLsizei r=0;GLenum f=0;gBin(p,n,&r,&f,b.data()+sizeof(ShHead));if(glGetError()||r<=0)return;
 ShHead h{k,(uint32_t)r,f,{{3,4}}};mix(h.sum,b.data()+sizeof h,r);memcpy(b.data(),&h,sizeof h);if(pwrite64(shFile,b.data(),sizeof h+r,shEnd)!=(ssize_t)sizeof h+r){if(ftruncate(shFile,shEnd)){}close(shFile);shFile=-1;return;}shBin[k]={shEnd+(off64_t)sizeof h,(uint32_t)r,f};shEnd+=sizeof h+r;}
static void shMake(GLuint s){auto i=shSrc.find(s);if(i==shSrc.end()||i->second.made)return;ShT t{0};i->second.made=true;const char*c=i->second.s.c_str();glShaderSource(s,1,&c,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char b[600]="";glGetShaderInfoLog(s,600,nullptr,b);LOG("shader %d failed: %s",s,b);}}
static void shLink(GLuint p){std::lock_guard<std::mutex>l(shM);if(!shInit)shOpen();auto&g=shProg[p];Key k=g.bind;for(GLuint s:g.want){auto i=shSrc.find(s);if(i!=shSrc.end())mix(k,&i->second.h,sizeof(Key));}
 if(k==g.done)return;/* the game links every program a second time without having changed it */if(!(shFile>=0&&shFromDisk(p,k))){for(GLuint s:g.want){shMake(s);if(std::find(g.has.begin(),g.has.end(),s)==g.has.end()){glAttachShader(p,s);g.has.push_back(s);}}
  {ShT t{1};glLinkProgram(p);if(!shOk(p)){char b[600]="";glGetProgramInfoLog(p,600,nullptr,b);LOG("program %d failed: %s",p,b);return;}}shToDisk(p,k);}
 g.done=k;progGen++;if((shN[1]+shN[2])%100==0)LOG("shaders: compile %d in %.0f ms, link %d in %.0f, from disk %d in %.0f, to disk %d in %.0f %s",shN[0],shT[0],shN[1],shT[1],shN[2],shT[2],shN[3],shT[3],shWhy);}
static void shSource(GLuint sh,std::string&s){std::lock_guard<std::mutex>l(shM);auto&x=shSrc[sh];x.h={{5,6}};mix(x.h,s.data(),s.size());x.s.swap(s);x.made=false;}
static void shAttach(GLuint p,GLuint s){std::lock_guard<std::mutex>l(shM);shProg[p].want.push_back(s);}
static void shDetach(GLuint p,GLuint s){std::lock_guard<std::mutex>l(shM);auto&g=shProg[p];auto i=std::find(g.want.begin(),g.want.end(),s);if(i!=g.want.end())g.want.erase(i);i=std::find(g.has.begin(),g.has.end(),s);if(i!=g.has.end()){g.has.erase(i);glDetachShader(p,s);}}
static void shBind(GLuint p,GLuint a,const char*n){std::lock_guard<std::mutex>l(shM);auto&g=shProg[p];mix(g.bind,&a,4);mix(g.bind,n,strlen(n));glBindAttribLocation(p,a,n);}
static void shDrop(GLuint s){std::lock_guard<std::mutex>l(shM);shSrc.erase(s);glDeleteShader(s);}
static void shDropProg(GLuint p){std::lock_guard<std::mutex>l(shM);shProg.erase(p);glDeleteProgram(p);progGen++;}
static void shAsk(GLuint s,GLenum q,GLint*v){{std::lock_guard<std::mutex>l(shM);auto i=shSrc.find(s);if(i!=shSrc.end()&&!i->second.made&&(q==GL_COMPILE_STATUS||q==GL_INFO_LOG_LENGTH)){*v=q==GL_COMPILE_STATUS;return;}}/* faults are reported when it is linked */glGetShaderiv(s,q,v);}
