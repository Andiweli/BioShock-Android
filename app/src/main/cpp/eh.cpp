// C++ exceptions of the original code. iOS builds for 32 bit register every function that has something to clean up or to catch in a list
// (setjmp/longjmp style), the tables behind it are the usual language specific data of the Itanium ABI.
#include "hsa.h"
#include <pthread.h>
#include <atomic>
#define A(...) alignThunk(F(+__VA_ARGS__))
struct Fc{Fc*prev;uint32_t site;uptr data[4];void*personality;const uint8_t*lsda;uptr fp,pc,sp;};
struct Exc{std::atomic<int>rc;int caught;const uptr*type;void(*dtor)(void*);void*adjusted;int selector;uint32_t pad[2];}; // the thrown object follows
struct Tls{Fc*top;std::vector<Exc*>*caught;int uncaught;};
static pthread_key_t key;static Tls*tl(){Tls*t=(Tls*)pthread_getspecific(key);if(!t){t=(Tls*)calloc(1,sizeof(Tls));t->caught=new std::vector<Exc*>;pthread_setspecific(key,t);}return t;}
static void*object(Exc*e){return e+1;}static Exc*header(void*o){return(Exc*)o-1;}
// type information: class (name only), single base class, pointer
static uptr vtClass[12],vtSi[12],vtVmi[12],vtPtr[12],vtFund[12];
struct Ti{const uptr*vt;const char*name;const Ti*base;};static Ti tiW={vtPtr+2,"Pw",nullptr},tiKW={vtPtr+2,"PKw",nullptr};
static bool same(const Ti*a,const Ti*b){return a==b||!strcmp(a->name,b->name);}
static bool match(const Ti*want,const Exc*e,void**obj){const Ti*have=(const Ti*)e->type;void*o=object((Exc*)e);if(!want){*obj=have->name[0]=='P'?*(void**)o:o;return true;} // catch(...)
 if(want->name[0]=='P'){if(have->name[0]!='P')return false;*obj=*(void**)o;return same(want,have)||(want->name[1]=='K'&&!strcmp(want->name+2,have->name+1))||!strcmp(want->name,"Pv");}
 for(const Ti*t=have;t;t=t->vt==vtSi+2?t->base:nullptr)if(same(want,t)){*obj=o;return true;}return false;}
static uptr uleb(const uint8_t*&p){uptr r=0;int s=0;uint8_t b;do{b=*p++;r|=(uptr)(b&127)<<s;s+=7;}while(b&128);return r;}
static int sleb(const uint8_t*&p){int r=0;unsigned s=0;uint8_t b;do{b=*p++;r|=(int)(b&127)<<s;s+=7;}while(b&128);if(s<32&&(b&64))r|=-(1<<s);return r;}
static uptr encoded(const uint8_t*&p,uint8_t enc){const uint8_t*at=p;uptr v=0;switch(enc&15){case 0:case 3:case 11:memcpy(&v,p,4);p+=4;break;case 1:v=uleb(p);break;case 9:v=sleb(p);break;case 2:{uint16_t x;memcpy(&x,p,2);v=x;p+=2;break;}case 10:{int16_t x;memcpy(&x,p,2);v=x;p+=2;break;}default:LOG("unknown pointer encoding %x",enc);}if(!v)return 0;if((enc&0x70)==0x10)v+=(uptr)at;if(enc&0x80)v=*(uptr*)v;return v;}
static int encSize(uint8_t e){switch(e&15){case 2:case 10:return 2;default:return 4;}}
enum{NOTHING,CLEANUP,HANDLER,FATAL};
static int scan(Fc*f,Exc*e,uptr&pad,int&sel,void*&obj){if(!f->lsda)return NOTHING;int site=(int)f->site;if(site==-1)return NOTHING;if(site==0)return FATAL;const uint8_t*p=f->lsda;uint8_t enc=*p++;if(enc!=0xff)encoded(p,enc);uint8_t tenc=*p++;const uint8_t*types=nullptr;if(tenc!=0xff){uptr o=uleb(p);types=p+o;}uint8_t cenc=*p++;(void)cenc;uptr len=uleb(p);const uint8_t*end=p+len,*actions=end;
 while(p<end){uptr lp=uleb(p),act=uleb(p);if(--site)continue;pad=lp;if(!act){sel=0;return CLEANUP;}const uint8_t*a=actions+act-1;bool clean=false;for(;;){int filter=sleb(a);const uint8_t*n=a;int next=sleb(n);
   if(filter>0){const uint8_t*t=types-filter*encSize(tenc);const Ti*w=(const Ti*)encoded(t,tenc);if(match(w,e,&obj)){sel=filter;return HANDLER;}}
   else if(filter<0){const uint8_t*s=types+(-filter-1);bool ok=false;while(uptr i=uleb(s)){const uint8_t*t=types-i*encSize(tenc);const Ti*w=(const Ti*)encoded(t,tenc);if(match(w,e,&obj))ok=true;}if(!ok){sel=filter;return HANDLER;}}
   else clean=true;
   if(!next)break;a+=next;}
  if(clean){sel=0;return CLEANUP;}return NOTHING;}
 LOG("call site %d not in the table",(int)f->site);return NOTHING;}
extern "C" __attribute__((noreturn)) void hsa_unwind_to(uptr fp,uptr pc,uptr sp);
static std::string what(Exc*e){const Ti*t=(const Ti*)e->type;std::string r=t->name;if(!strcmp(t->name,"Pw")||!strcmp(t->name,"PKw")){r+=" \"";for(const wchar_t*w=*(const wchar_t**)object(e);w&&*w&&r.size()<300;w++)r+=*w<127?(char)*w:'?';r+="\"";}return r;}
__attribute__((noreturn)) static void unwind(Exc*e){Tls*t=tl();uptr pad;int sel;void*obj;for(Fc*f=t->top;f;f=f->prev){int k=scan(f,e,pad,sel,obj);if(k==NOTHING)continue;if(k==FATAL){LOG("exception %s in a place that must not throw (%s)",what(e).c_str(),guestName(f->pc).c_str());break;}
  if(k==HANDLER){e->adjusted=obj;e->selector=sel;}t->top=f;f->data[0]=(uptr)object(e);f->data[1]=sel;f->site=pad;hsa_unwind_to(f->fp,f->pc,f->sp);}
 LOG("exception %s: nobody handles it",what(e).c_str());abort();}
static void drop(Exc*e){if(--e->rc==0){if(e->dtor)e->dtor(object(e));free(e);}}
void setupExceptions(){pthread_key_create(&key,nullptr);
 addSyms({{"__Unwind_SjLj_Register",A([](Fc*f){Tls*t=tl();f->prev=t->top;t->top=f;})},{"__Unwind_SjLj_Unregister",A([](Fc*f){tl()->top=f->prev;})},{"__Unwind_SjLj_Resume",A([](void*o){unwind(header(o));})},
 {"___cxa_allocate_exception",A([](size_t n)->void*{Exc*e=(Exc*)calloc(1,sizeof(Exc)+n+16);return object(e);})},{"___cxa_free_exception",A([](void*o){free(header(o));})},
 {"___cxa_throw",A([](void*o,const uptr*type,void(*dtor)(void*)){Exc*e=header(o);e->rc=1;e->type=type;e->dtor=dtor;static int n;if(n++<40)LOG("throw %s in %s",what(e).c_str(),guestName((uptr)__builtin_return_address(0)).c_str());tl()->uncaught++;unwind(e);})},
 {"___cxa_begin_catch",A([](void*o)->void*{Exc*e=header(o);Tls*t=tl();if(!e->caught++)t->uncaught--;t->caught->push_back(e);return e->adjusted;})},
 {"___cxa_end_catch",A([]{Tls*t=tl();if(t->caught->empty())return;Exc*e=t->caught->back();t->caught->pop_back();if(e->caught>0&&--e->caught==0)drop(e);})},
 {"___cxa_rethrow",A([]{Tls*t=tl();if(t->caught->empty()){LOG("rethrow without exception");abort();}Exc*e=t->caught->back();e->rc++;e->selector=0;unwind(e);})},
 {"___cxa_call_unexpected",A([](void*o){LOG("unexpected exception %s",what(header(o)).c_str());abort();})},{"___gxx_personality_sj0",F(hsa_ret0)},
 {"__ZTVN10__cxxabiv117__class_type_infoE",vtClass},{"__ZTVN10__cxxabiv120__si_class_type_infoE",vtSi},{"__ZTVN10__cxxabiv121__vmi_class_type_infoE",vtVmi},{"__ZTVN10__cxxabiv119__pointer_type_infoE",vtPtr},{"__ZTIPw",&tiW},{"__ZTIPKw",&tiKW}});}
