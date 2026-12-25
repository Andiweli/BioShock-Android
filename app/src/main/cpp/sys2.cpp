// The rest of the C library that BioShock uses, with the constants and structures of iOS, plus zlib and small parts of CoreFoundation and CoreGraphics.
#include "hsa.h"
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <zlib.h>
#define A(...) alignThunk(F(+__VA_ARGS__))
#define V(...) variadic(F(+__VA_ARGS__))
double nowSec();
struct R4{float x,y,w,h;};
static long procKB(const char*file,const char*name){FILE*f=fopen(file,"r");if(!f)return 0;char l[200];long v=0;size_t n=strlen(name);while(fgets(l,sizeof l,f))if(!strncmp(l,name,n)){v=atol(l+n);break;}fclose(f);return v;}
long freeMemKB(){return procKB("/proc/meminfo","MemFree:")+procKB("/proc/meminfo","Cached:");}
static void*gmmap(void*a,size_t n,int prot,int fl,int fd,uint32_t lo,uint32_t){int f=(fl&1?MAP_SHARED:0)|(fl&2?MAP_PRIVATE:0)|(fl&0x10?MAP_FIXED:0)|(fl&0x1000?MAP_ANONYMOUS:0);if(fl&0x1000)fd=-1;if(lowOn()&&!a&&(fl&0x1000)&&prot==(PROT_READ|PROT_WRITE)){void*q=lowMap(n);if(q)return q;}void*r=mmap(a,n,prot,f,fd,lo);if(r==MAP_FAILED)LOG("mmap of %u KB failed: %s",(unsigned)(n>>10),strerror(errno));return r;}
extern id currentQueue();
void setupSys2(){
 #define P(n) {"_" #n,alignThunk(F(dlsym(RTLD_DEFAULT,#n)))}
 #define Z(n) {"_" #n,alignThunk(F(n))}
 addSyms({P(bsearch),P(clock),P(difftime),P(fgets),P(getc),P(getcwd),P(localtime),P(localtime_r),P(mktime),P(munmap),P(remove),P(rename),P(rmdir),P(sched_yield),P(setvbuf),P(strcoll),P(strcspn),P(strftime),P(strpbrk),P(ungetc),P(wcscat),P(wcschr),P(wcscmp),P(wcslen),{"_wcsncpy",A([](wchar_t*d,const wchar_t*s,size_t n)->wchar_t*{size_t i=0;while(i<n&&(d[i]=s[i]))i++;/* the original fills the rest with zeros: 16 KB for every setting the game reads */if(i<n){size_t e=n-i;memset(d+i,0,(e<64?e:64)*sizeof(wchar_t));}return d;})},P(wcspbrk),P(wcsstr),P(chmod),P(pthread_detach),P(freopen),P(tmpfile),P(sysconf),
 {"_cosh",A([](double a)->double{return cosh(a);})},{"_sinh",A([](double a)->double{return sinh(a);})},{"_tanh",A([](double a)->double{return tanh(a);})},{"_modff",A([](float a,float*b)->float{return modff(a,b);})},
 {"_setlocale",A([](int,const char*)->const char*{return"C";})},{"_system",A([](const char*)->int{return-1;})},{"_tmpnam",F(hsa_ret0)},{"_signal",F(hsa_ret0)},{"_getxattr",A([]()->int{return-1;})},{"_removexattr",A([]()->int{return-1;})},{"_setxattr",A([]()->int{return-1;})},
 {"_raise",A([](int s)->int{LOG("raise %d from %s",s,guestName((uptr)__builtin_return_address(0)).c_str());abort();return 0;})},{"_backtrace",F(hsa_ret0)},{"_backtrace_symbols",F(hsa_ret0)},{"_getdtablesize",A([]()->int{return 1024;})},{"_getrlimit",A([](int,uint64_t*r)->int{r[0]=r[1]=1024;return 0;})},{"_setrlimit",F(hsa_ret0)},
 {"_sysconf",A([](int n)->long{return n==29?4096:n==57||n==58?2:-1;})},{"_host_page_size",A([](uint32_t,uint32_t*s)->int{*s=4096;return 0;})},{"_mach_host_self",A([]()->int{return 3;})},
 {"_host_statistics",A([](uint32_t,int fl,uint32_t*o,uint32_t*n)->int{memset(o,0,*n*4);if(fl==2){extern int g_memMB;long fr=freeMemKB();o[0]=fr/4;long used=g_memMB*1024L-fr;o[1]=used/8;o[2]=used/16;o[3]=used/16;}return 0;})},
 {"_task_info",A([](uint32_t,int,uint32_t*o,uint32_t*n)->int{memset(o,0,*n*4);unsigned long v=0,r=0;FILE*f=fopen("/proc/self/statm","r");if(f){if(fscanf(f,"%lu %lu",&v,&r)!=2)v=r=0;fclose(f);}o[1]=v*4096;o[2]=r*4096;return 0;})},
 {"_mmap",A(gmmap)},{"_mach_wait_until",A([](uint64_t t)->int{timespec n;clock_gettime(CLOCK_MONOTONIC,&n);int64_t d=(int64_t)(t-(n.tv_sec*1000000000ull+n.tv_nsec));if(d>0){timespec s={(time_t)(d/1000000000),(long)(d%1000000000)};nanosleep(&s,nullptr);}return 0;})},
 {"_pthread_mach_thread_np",A([](pthread_t)->int{return gettid();})},{"_pthread_threadid_np",A([](pthread_t,uint64_t*o)->int{*o=gettid();return 0;})},{"_thread_policy_set",F(hsa_ret0)},
 {"_OSAtomicAdd32Barrier",A([](int v,volatile int*p)->int{return __sync_add_and_fetch(p,v);})},{"_OSAtomicCompareAndSwap32Barrier",A([](int o,int n,volatile int*p)->int{return __sync_bool_compare_and_swap(p,o,n);})},{"_OSAtomicCompareAndSwapPtrBarrier",A([](void*o,void*n,void*volatile*p)->int{return __sync_bool_compare_and_swap(p,o,n);})},
 {"___strncpy_chk",A([](char*d,const char*s,size_t n,size_t)->char*{return strncpy(d,s,n);})},{"___strncat_chk",A([](char*d,const char*s,size_t n,size_t)->char*{return strncat(d,s,n);})},
 {"_snprintf",V([](uptr*f,char*s)->uptr{std::string t=gformat((char*)f[2],VA::make(f,3,s));size_t n=f[1];if(n){size_t k=t.size()<n-1?t.size():n-1;memcpy((void*)f[0],t.data(),k);((char*)f[0])[k]=0;}return t.size();})},
 {"_wprintf",V([](uptr*f,char*s)->uptr{std::string q;for(const wchar_t*w=(const wchar_t*)f[0];*w;w++)q+=(char)*w;VA a=VA::make(f,1,s);LOG("wprintf: %s",gformat(q.c_str(),a).c_str());return 0;})},{"_fscanf",A([]()->int{return 0;})},
 {"_dispatch_once",A([](long*p,id b){static pthread_mutex_t m=PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;if(*(volatile long*)p==~0l)return;pthread_mutex_lock(&m);if(*p!=~0l){((void(*)(id))((void**)b)[3])(b);__sync_synchronize();*p=~0l;}pthread_mutex_unlock(&m);})},{"_dispatch_get_current_queue",A([]()->id{return resolveSymbol("__dispatch_main_q");})},
 {"_getifaddrs",A([]()->int{return-1;})},{"_freeifaddrs",F(hsa_ret0)},{"_if_nametoindex",F(hsa_ret0)},{"___cxa_guard_abort",A([](uint8_t*g){extern pthread_mutex_t*gGuard;*g=0;pthread_mutex_unlock(gGuard);})},{"dyld_stub_binder",F(hsa_ret0)},{"_objc_setAssociatedObject",F(hsa_ret0)},
 {"_CC_SHA1",A([](const void*,uint32_t,uint8_t*o)->void*{memset(o,0,20);return o;})},{"_CCHmac",A([](uint32_t,const void*,size_t,const void*,size_t,uint8_t*o){memset(o,0,20);})},{"_CCHmacInit",F(hsa_ret0)},{"_CCHmacUpdate",F(hsa_ret0)},{"_CCHmacFinal",A([](void*,uint8_t*o){memset(o,0,20);})}});
 static void*vt[4];addSyms({{"__objc_empty_vtable",vt},{"__ZNKSt3__120__vector_base_commonILb1EE20__throw_length_errorEv",A([]{LOG("vector too long");abort();})},{"__ZNKSt3__120__vector_base_commonILb1EE20__throw_out_of_rangeEv",A([]{LOG("vector out of range");abort();})},
 {"__ZNSt3__18__rs_getEv",A([](void*)->void*{return nullptr;})},{"__ZNSt3__112__rs_defaultD1Ev",A([](void*o)->void*{return o;})},{"__ZNSt3__112__rs_defaultclEv",A([](void*)->uint32_t{return(uint32_t)mrand48();})}});
 // z_stream has the same layout in both systems for 32 bit
 addSyms({Z(compress),Z(crc32),Z(deflate),Z(deflateEnd),Z(deflateInit2_),Z(get_crc_table),Z(inflate),Z(inflateEnd),Z(inflateInit2_),Z(uncompress)});
 static float ident[6]={1,0,0,1,0,0};static R4 zero,null={INFINITY,INFINITY,0,0};static double nan=NAN;static void*nul[8];
 addSyms({{"_CFAbsoluteTimeGetCurrent",A([]()->double{timeval t;gettimeofday(&t,nullptr);return t.tv_sec+t.tv_usec*1e-6-978307200.0;})},{"_kCFNumberNaN",&nan},{"_kCFTypeDictionaryKeyCallBacks",nul},{"_kCFTypeDictionaryValueCallBacks",nul},{"_CFMakeCollectable",A([](id o)->id{return o;})},
 {"_CGAffineTransformIdentity",ident},{"_CGRectZero",&zero},{"_CGSizeZero",&zero},{"_CGRectNull",&null},{"_CGAffineTransformMakeScale",A([](float*o,float x,float y){o[0]=x;o[1]=o[2]=0;o[3]=y;o[4]=o[5]=0;})},{"_CGAffineTransformMakeRotation",A([](float*o,float a){o[0]=o[3]=cosf(a);o[1]=sinf(a);o[2]=-o[1];o[4]=o[5]=0;})},
 {"_CGRectGetHeight",A([](R4 r)->float{return r.h;})},{"_CGRectGetWidth",A([](R4 r)->float{return r.w;})},{"_CGRectGetMaxX",A([](R4 r)->float{return r.x+r.w;})},{"_CGRectGetMidX",A([](R4 r)->float{return r.x+r.w/2;})},{"_CGRectGetMidY",A([](R4 r)->float{return r.y+r.h/2;})},{"_CGRectGetMinY",A([](R4 r)->float{return r.y;})},
 {"_CGRectIntegral",A([](R4 r)->R4{float x=floorf(r.x),y=floorf(r.y);return{x,y,ceilf(r.x+r.w)-x,ceilf(r.y+r.h)-y};})},{"_CGRectOffset",A([](R4 r,float x,float y)->R4{r.x+=x;r.y+=y;return r;})},{"_CGRectIsEmpty",A([](R4 r)->int{return r.w<=0||r.h<=0;})},{"_CGRectIsNull",A([](R4 r)->int{return isinf(r.x);})},{"_CGRectIntersectsRect",A([](R4 a,R4 b)->int{return a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h;})}});
 for(const char*n:{"_CFHostCreateWithName","_CFHostGetAddressing","_CFHostStartInfoResolution","_SCNetworkReachabilityCreateWithAddress","_SCNetworkReachabilityCreateWithName","_SCNetworkReachabilityGetFlags","_SCNetworkReachabilityScheduleWithRunLoop","_SCNetworkReachabilitySetCallback","_SCNetworkReachabilityUnscheduleFromRunLoop","_CFRunLoopGetCurrent","_NSSetUncaughtExceptionHandler","_UIGraphicsGetCurrentContext"})addSyms({{n,F(hsa_ret0)}});}
