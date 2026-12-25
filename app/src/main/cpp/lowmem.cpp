// The game was written for iOS, where a program's memory always lies below 2 GB. It computes lengths as "found position minus start" and
// treats a failed search as a negative number, which only works with such addresses. 32 bit programs on 64 bit Android get their memory above
// 2 GB, so there the game's own memory and the stacks of its threads are placed below that line. Old devices start with low addresses, but
// a long game reaches the line there too (crash in the pause menu of the OUYA): their large blocks go to the unused space below 1 GB.
#include "hsa.h"
#include <sys/mman.h>
#include <sys/syscall.h>
#include <pthread.h>
#include <malloc.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
static const uptr LINE=0x80000000u; static size_t PAGE=16384;
static bool on,large;static const size_t BIG=64<<10; static pthread_mutex_t mapLock=PTHREAD_MUTEX_INITIALIZER,heapLock=PTHREAD_MUTEX_INITIALIZER;
static struct{uptr a,b;}areas[]={{0x53000000,0x6fc00000},{0x33000000,0x53000000},{0x02800000,0x12c00000},{0x75000000,0x7fc00000}};
static unsigned area;static uptr cursor=0x53000000;static size_t lowTotal;
void lowInit(){static bool done;if(done)return;done=true;void*t=mmap(0,1<<20,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0),*h=malloc(40),*g=malloc(200000);
 on=(t!=MAP_FAILED&&(uptr)t>=LINE)||(uptr)h>=LINE||(uptr)g>=LINE;if(t!=MAP_FAILED)munmap(t,1<<20);free(h);free(g);
#ifdef BSI_EMUL
 if(getenv("BSI_LOWMEM"))on=true;
#endif
 if(!on){large=true;PAGE=4096;areas[0]={0x02800000,0x3f000000};areas[1]={0x70000000,0x7fc00000};areas[2]=areas[3]={0,0};cursor=areas[0].a;}
 LOG("memory below 2 GB: %s",on?"all blocks are arranged by the port":"large blocks are arranged by the port");}
bool lowOn(){return on;}bool lowBig(size_t n){return large&&n>=BIG;}
void*lowMap(size_t n){n=(n+PAGE-1)&~(PAGE-1);pthread_mutex_lock(&mapLock);
 for(int pass=0;pass<2;pass++){for(;area<sizeof areas/sizeof*areas;){if(cursor+n<=areas[area].b){void*p=mmap((void*)cursor,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
   if((uptr)p==cursor){cursor+=n;lowTotal+=n;pthread_mutex_unlock(&mapLock);return p;}if(p!=MAP_FAILED)munmap(p,n);cursor=(cursor+(1<<20))&~(uptr)((1<<20)-1);}
  else if(++area<sizeof areas/sizeof*areas)cursor=areas[area].a;}
  area=0;cursor=areas[0].a;}
 pthread_mutex_unlock(&mapLock);LOG("no room below 2 GB for %u KB (%u MB used)",(unsigned)(n>>10),(unsigned)(lowTotal>>20));void*p=mmap(0,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);return p==MAP_FAILED?nullptr:p;}
void lowUnmapped(size_t n){__atomic_fetch_sub(&lowTotal,n,__ATOMIC_RELAXED);}
// ---- blocks for the game's malloc: 16 bytes of head, then the block. Sizes in steps of 16 bytes up to 1 KB, then four steps per doubling.
struct Head{uint32_t magic,cap,back;int cls;};static const uint32_t MAGIC=0xb10c5a1e;static const int CLASSES=64+36;static const size_t LARGE=512<<10;
static void*freeList[CLASSES];static uptr bump,bumpEnd;
static int classFor(size_t n,size_t&cap){if(n<=1024){int c=n?(int)((n-1)>>4):0;cap=(size_t)(c+1)<<4;return c;}int k=31-__builtin_clz((unsigned)(n-1));cap=(((n-1)>>(k-2))+1)<<(k-2);return 64+(k-10)*4+(int)((n-1)>>(k-2))-4;}
static Head*headOf(void*p){if(!(on||large)||(uptr)p>=LINE||(uptr)p<0x10000||((uptr)p&15))return nullptr;Head*h=(Head*)p-1;return h->magic==(MAGIC^(uint32_t)(uptr)p)?h:nullptr;}
static void*finish(char*raw,size_t cap,int cls){Head*h=(Head*)raw;h->cap=(uint32_t)cap;h->cls=cls;h->back=0;h->magic=MAGIC^(uint32_t)(uptr)(h+1);return h+1;}
void*lowAlloc(size_t n){if(n>=LINE-65536)return nullptr;if(n>LARGE||large){size_t t=(n+sizeof(Head)+PAGE-1)&~(PAGE-1);char*r=(char*)lowMap(t);return r?finish(r,t-sizeof(Head),-1):nullptr;}
 size_t cap;int c=classFor(n,cap);pthread_mutex_lock(&heapLock);void*p=freeList[c];if(p){freeList[c]=*(void**)p;pthread_mutex_unlock(&heapLock);return finish((char*)p-sizeof(Head),cap,c);}
 size_t need=cap+sizeof(Head);if(bumpEnd-bump<need){size_t t=2<<20;char*r=(char*)lowMap(t);if(!r){pthread_mutex_unlock(&heapLock);return nullptr;}if((uptr)r!=bumpEnd)bump=(uptr)r;bumpEnd=(uptr)r+t;}
 char*r=(char*)bump;bump+=need;pthread_mutex_unlock(&heapLock);return finish(r,cap,c);}
bool lowFree(void*p){Head*h=headOf(p);if(!h)return false;if(h->back){char*q=(char*)p-h->back;h->magic=0;return lowFree(q);}h->magic=0;
 if(h->cls<0){size_t t=h->cap+sizeof(Head);munmap(h,t);lowUnmapped(t);return true;}int c=h->cls;pthread_mutex_lock(&heapLock);*(void**)p=freeList[c];freeList[c]=p;pthread_mutex_unlock(&heapLock);return true;}
size_t lowSize(void*p){Head*h=headOf(p);return h?h->cap:0;}
void*lowAligned(size_t a,size_t n){if(a<=16)return lowAlloc(n);char*r=(char*)lowAlloc(n+a+sizeof(Head));if(!r)return nullptr;uptr q=((uptr)r+a-1)&~(uptr)(a-1);if(q==(uptr)r)return r;
 uint32_t cap=lowSize(r);Head*h=(Head*)q-1;h->cap=cap-(uint32_t)(q-(uptr)r);h->cls=0;h->back=(uint32_t)(q-(uptr)r);h->magic=MAGIC^(uint32_t)q;return(void*)q;}
// ---- stacks: used again once their thread has really ended (detached) or was joined
struct Stack{char*p;size_t n;int tid;pthread_t h;bool detached,joined;};static std::vector<Stack>stacks;static pthread_mutex_t stackLock=PTHREAD_MUTEX_INITIALIZER;
void*lowStack(pthread_attr_t*at,size_t n){if(!on)return nullptr;char*p=nullptr;pthread_mutex_lock(&stackLock);
 for(auto&s:stacks)if(s.n==n&&(s.joined||(s.detached&&s.tid&&syscall(__NR_tgkill,getpid(),s.tid,0)<0&&errno==ESRCH))){p=s.p;s.tid=0;s.h=0;s.joined=s.detached=false;break;}
 if(!p&&(p=(char*)lowMap(n)))stacks.push_back({p,n,0,0,false,false});pthread_mutex_unlock(&stackLock);if(p)pthread_attr_setstack(at,p,n);return p;}
void lowStackStarted(){if(!on)return;char here;pthread_mutex_lock(&stackLock);for(auto&s:stacks)if(&here>=s.p&&&here<s.p+s.n)s.tid=(int)syscall(__NR_gettid);pthread_mutex_unlock(&stackLock);}
void lowStackThread(void*p,pthread_t h,bool detached){if(!p)return;pthread_mutex_lock(&stackLock);for(auto&s:stacks)if(s.p==p){s.h=h;s.detached=detached;}pthread_mutex_unlock(&stackLock);}
void lowStackDone(pthread_t h,bool joined){if(!on)return;pthread_mutex_lock(&stackLock);for(auto&s:stacks)if(s.h==h&&!s.joined&&!s.detached){if(joined)s.joined=true;else s.detached=true;break;}pthread_mutex_unlock(&stackLock);}
