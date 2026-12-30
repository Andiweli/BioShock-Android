// Reading ahead on slow storage. While a level is loaded the game reads 150 MB in tens of thousands of small pieces from some 160 files, and waits for each of them.
// The places are always the same. Where that takes more than two seconds they are noted ("ahead/<level>.txt", in the order of their use); from then on a thread of its own fetches them
// a little earlier, while the game is still busy with the data before.
#include "hsa.h"
#include <map>
#include <mutex>
#include <algorithm>
#include <vector>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
double nowSec();void texStart(const std::string&list,const std::string&other);void texDone();uint64_t spotFile(int f,const char*path);bool spotSkip(uint64_t file,uint64_t pos,char*p,size_t n);void spotRead(uint64_t file,uint64_t pos,const char*p,size_t n);void spotDone();
enum{K=16<<10,GROUP=(1<<20)/K,LEAD=(8<<20)/K,ONCE=16}; // pieces of 16 KB, sorted in groups of 1 MB, at most 8 MB before the game: more would push out what it has not read yet
struct Piece{int f,k;};struct File{std::string name;std::vector<uint8_t>used;std::vector<int>place;};
static std::mutex m;static std::vector<File*>files;static std::map<std::string,int>ids;static std::vector<Piece>order,plan;static volatile bool on;static volatile int gameAt;static int farAt,farN;static bool begun,working;static std::string level;static pthread_t worker;static double waited;static off64_t fpos[1024];static uint64_t fspot[1024];static int fid[1024];static __thread bool beside;
static std::string listName(){return g_docs+"/../ahead/"+level+".txt";}
// A level that is loaded from within the game asks in another order than the first one after the start: it has a list of its own ("+"). As long as there is none the other one has to do.
static bool second,borrowed;
static int idOf(const std::string&p){auto i=ids.find(p);if(i!=ids.end())return i->second;File*f=new File;f->name=p;files.push_back(f);return ids[p]=(int)files.size()-1;}
static void*run(void*){std::vector<char>b(ONCE*K);int fd=-1,cur=-1;long long got=0;double t=nowSec();size_t n=plan.size();
 for(size_t g=0;g<n&&on;g+=GROUP){while(on&&(long)g>gameAt+(long)LEAD)usleep(4000);std::vector<Piece>v;{std::lock_guard<std::mutex>l(m);for(size_t i=g;i<g+GROUP&&i<n;i++){File*f=files[plan[i].f];if((size_t)plan[i].k>=f->used.size()||!f->used[plan[i].k])v.push_back(plan[i]);}}
  std::sort(v.begin(),v.end(),[](const Piece&a,const Piece&b){return a.f!=b.f?a.f<b.f:a.k<b.k;});
  for(size_t i=0;i<v.size()&&on;){size_t j=i+1;while(j<v.size()&&v[j].f==v[i].f&&v[j].k-v[j-1].k<=2&&v[j].k-v[i].k<ONCE)j++;if(v[i].f!=cur){if(fd>=0)close(fd);std::string s;{std::lock_guard<std::mutex>l(m);s=files[cur=v[i].f]->name;}fd=open(s.c_str(),O_RDONLY|O_CLOEXEC);}
   if(fd>=0){ssize_t r=pread64(fd,b.data(),(size_t)(v[j-1].k-v[i].k+1)*K,(off64_t)v[i].k*K);if(r>0)got+=r;}i=j;}}
 if(fd>=0)close(fd);LOG("ahead: %lld MB of %lld MB fetched in %.1f s",got>>20,(long long)n*K>>20,nowSec()-t);return nullptr;}
static void start(const std::string&name){level=name;bool within=second;borrowed=false;if(name!="start"){second=true;if(within)level+="+";}std::string from=listName();if(within&&access(from.c_str(),R_OK)){from=g_docs+"/../ahead/"+name+".txt";borrowed=true;}order.clear();plan.clear();gameAt=farN=0;waited=0;for(File*f:files){f->used.clear();f->place.clear();}
 if(FILE*f=fopen(from.c_str(),"r")){char p[600];int id=-1,a,n;while(fgets(p,sizeof p,f)){if(*p=='/'){p[strcspn(p,"\r\n")]=0;const char*in=strstr(p,"/bioshock.app/");id=idOf(in?g_docs.substr(0,g_docs.rfind('/'))+in:p);/* the game folder may have been moved since */}else if(id>=0&&sscanf(p,"%d %d",&a,&n)==2&&a>=0&&n>0&&a+n<200000)for(int k=a;k<a+n;k++){auto&v=files[id]->place;if(v.size()<=(size_t)k)v.resize(k+1,-1);v[k]=(int)plan.size();plan.push_back({id,k});}}fclose(f);}
 on=true;texStart(g_docs+"/../ahead/"+level+".tex",g_docs+"/../ahead/"+name+".tex");if(!plan.empty())working=!pthread_create(&worker,nullptr,run,nullptr);}
static int fileId(const char*path){std::unique_lock<std::mutex>l(m);if(!begun){begun=true;start("start");}size_t n=strlen(path);const char*s=strrchr(path,'/');if(!on&&s&&n>4&&!strcasecmp(path+n-4,".bsm")){if(working){l.unlock();pthread_join(worker,nullptr);l.lock();working=false;}start(std::string(s+1,path+n-4));}return idOf(path);}
// The game reads number n of the list. Single reads from far behind (a level loaded from within the game begins with some) must not send the reader there: 32 in a row have to come from that place.
static void moved(int n){if(n>gameAt+2*LEAD){farN=farN&&abs(n-farAt)<=GROUP?farN+1:1;farAt=n;if(farN<32)return;}farN=0;gameAt=n;}
// time: how long the game waited for it
static void note(int id,off64_t at,size_t n,double time){if(!on||!n)return;std::lock_guard<std::mutex>l(m);waited+=time;File*f=files[id];size_t e=(size_t)((at+n-1)/K);if(f->used.size()<=e)f->used.resize(e+1);for(size_t k=(size_t)(at/K);k<=e;k++)if(!f->used[k]){f->used[k]=1;order.push_back({id,(int)k});if(k<f->place.size()&&f->place[k]>gameAt)moved(f->place[k]);}}
void aheadOpen(int fd,const char*path,bool reading){if(fd<0||fd>=1024)return;fpos[fd]=0;fid[fd]=reading?fileId(path)+1:0;fspot[fd]=reading?spotFile(fd,path):0;}
void aheadClose(int fd){if(fd>=0&&fd<1024)fid[fd]=0;}
int64_t aheadSeek(int fd,int64_t to,int how){int64_t r=lseek64(fd,to,how);if(r>=0&&fd>=0&&fd<1024)fpos[fd]=r;return r;}
ssize_t aheadRead(int fd,void*p,size_t n){if(fd<0||fd>=1024)return read(fd,p,n);double t=on?nowSec():0;ssize_t r=read(fd,p,n);if(r>0){if(on&&fid[fd])note(fid[fd]-1,fpos[fd],r,t?nowSec()-t:0);fpos[fd]+=r;}return r;}
// The file reader of the game: +104 file, +132 position, +4256 not 0: a packed file (there are none). Texture levels have a size of 2^n.
int(*gameSerialize)(char*,char*,int);
int serialize(char*s,char*p,int n){auto at=[&](int o)->int&{return*(int*)(s+o);};int fd=at(104);if(n<512||n&(n-1)||fd<0||fd>=1024||!fspot[fd]||at(4256))return gameSerialize(s,p,n);uint64_t pos=(uint32_t)at(132);
 if(spotSkip(fspot[fd],pos,p,n)){((void(*)(char*,int))(uptr)((uint32_t*)(uptr)*(uint32_t*)s)[20])(s,(int)(pos+n));return 0;}int r=gameSerialize(s,p,n);spotRead(fspot[fd],pos,p,n);return r;}
void aheadBeside(bool b){beside=b;}
// the level is there
void aheadDone(){if(beside)return;texDone();spotDone();std::lock_guard<std::mutex>l(m);if(!on)return;on=false;size_t miss=0;for(auto&p:order){auto&v=files[p.f]->place;if((size_t)p.k>=v.size()||v[p.k]<0)miss++;}LOG("ahead: %s used %d MB, %d MB not on the list of %d MB, waited %.1f s",level.c_str(),(int)(order.size()*K>>20),(int)(miss*K>>20),(int)(plan.size()*K>>20),waited);
 if(plan.empty()?waited<2:!borrowed&&miss*10<=order.size()&&plan.size()*4<=order.size()*5)return;mkdir((g_docs+"/../ahead").c_str(),0777);std::string part=listName()+".part";FILE*f=fopen(part.c_str(),"w");if(!f)return;int id=-1;for(size_t i=0;i<order.size();){size_t j=i+1;while(j<order.size()&&order[j].f==order[i].f&&order[j].k==order[j-1].k+1)j++;if(order[i].f!=id)fprintf(f,"%s\n",files[id=order[i].f]->name.c_str());fprintf(f,"%d %d\n",order[i].k,(int)(j-i));i=j;}
 bool ok=!ferror(f);ok&=!fclose(f);if(!ok||rename(part.c_str(),listName().c_str()))unlink(part.c_str());}
