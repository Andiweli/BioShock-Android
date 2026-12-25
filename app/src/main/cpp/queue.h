// Tegra 3 only: the driver takes about as long for a picture as the game's own drawing code, and both ran one after the other in the same thread while two of the four cores had nothing to do.
// So the drawing thread only writes its calls down here, and a thread of its own hands them to the driver at the same time. Whatever has a result is waited for (that is rare while playing).
// While something is loading everything goes straight to the driver as before.
#pragma once
#include <type_traits>
struct QH{uint32_t size;void(*run)(char*);};static_assert(sizeof(QH)==8||sizeof(void*)==8,"");
static const uint32_t Q_N=1u<<21;static char*qBuf;static uint32_t qW,qSeen;static std::atomic<uint32_t>qHead,qTail;static std::atomic<bool>qIdle,qArmed;static uint32_t qAt;
static pthread_mutex_t qM=PTHREAD_MUTEX_INITIALIZER;static pthread_cond_t qGo=PTHREAD_COND_INITIALIZER,qDone=PTHREAD_COND_INITIALIZER;
static std::atomic<bool>qLive;static double qIdleMs;
static bool rec(){return tl()->q;}
static void qPublish(){if(qSeen==qW)return;qSeen=qW;qHead.store(qW);if(qIdle.load()){pthread_mutex_lock(&qM);pthread_cond_signal(&qGo);pthread_mutex_unlock(&qM);}}
static bool qPast(uint32_t at){return(int32_t)(qTail.load()-at)>=0;}
// waits until everything up to there has been handed to the driver
static void qWait(uint32_t at){if(qPast(at))return;pthread_mutex_lock(&qM);while(!qPast(at)){if(!qArmed||(int32_t)(at-qAt)<0)qAt=at;qArmed.store(true);if(qPast(at))break;pthread_cond_wait(&qDone,&qM);}pthread_mutex_unlock(&qM);}
static void*qThread(void*){pthread_setname_np(pthread_self(),"Driver");uint32_t r=qTail;for(;;){uint32_t h=qHead.load();
 if(h==r){double t=profMs();pthread_mutex_lock(&qM);qIdle.store(true);while((h=qHead.load())==r)pthread_cond_wait(&qGo,&qM);qIdle.store(false);pthread_mutex_unlock(&qM);qIdleMs+=profMs()-t;}
 while(r!=h){QH*q=(QH*)(qBuf+(r&(Q_N-1)));uint32_t z=q->size;if(q->run)q->run((char*)(q+1));r+=z;qTail.store(r);
  if(qArmed.load()&&(int32_t)(r-qAt)>=0){pthread_mutex_lock(&qM);qArmed.store(false);pthread_cond_broadcast(&qDone);pthread_mutex_unlock(&qM);}}}return nullptr;}
static char*qRoom(uint32_t z){for(;;){uint32_t left=Q_N-(qW&(Q_N-1)),need=left<z?left+z:z;if(Q_N-(qW-qTail.load(std::memory_order_acquire))<need){qPublish();qWait(qW+need-Q_N);continue;}
 if(left<z){QH*h=(QH*)(qBuf+(qW&(Q_N-1)));h->size=left;h->run=nullptr;qW+=left;}return qBuf+(qW&(Q_N-1));}}
template<class T>static void qPush(const T&f,const void*data=nullptr,uint32_t n=0){static_assert(std::is_trivially_copyable<T>::value,"");const uint32_t a=(sizeof(T)+7)&~7u;uint32_t z=sizeof(QH)+a+((n+7)&~7u);char*p=qRoom(z);QH*h=(QH*)p;h->size=z;
 h->run=[](char*x){(*(T*)x)(x+((sizeof(T)+7)&~7u));};memcpy(p+sizeof(QH),&f,sizeof(T));if(n)memcpy(p+sizeof(QH)+a,data,n);qW+=z;if(qW-qSeen>8192)qPublish();}
template<class T>static void qSync(T f){T*x=&f;qPush([x](char*){(*x)();});qPublish();qWait(qW);}
template<class T>static void qRun(T f){if(rec())qSync(f);else f();}
// Another thread is about to delete something: calls that are still waiting may need it. (Not in the driver thread itself, it would wait for its own end.)
static void qDrain(){TLS*t=tl();if(qLive&&!t->q&&!t->play)qWait(qHead);}
// Makes the functions for the game out of the direct ones: those without result and without addresses are written down, the others are waited for.
template<class Tag,bool Wait,class R,class...A>struct QF{static R(*fn)(A...);static R f(A...a){if(!rec())return fn(a...);if constexpr(!std::is_void<R>::value){R r;qSync([&]{r=fn(a...);});return r;}else if constexpr(Wait||(std::is_pointer<A>::value||...))qSync([&]{fn(a...);});else{auto g=fn;qPush([=](char*){g(a...);});}}};
template<class Tag,bool Wait,class R,class...A>R(*QF<Tag,Wait,R,A...>::fn)(A...);
template<bool Wait,class Tag,class R,class...A>static void*qMake(Tag,R(*f)(A...)){QF<Tag,Wait,R,A...>::fn=f;return alignThunk(F(&QF<Tag,Wait,R,A...>::f));}
#define Q(...) qMake<false>([]{},+__VA_ARGS__)
#define QS(...) qMake<true>([]{},+__VA_ARGS__)
// what the drawing thread itself has to know: which arrays lie in its own memory
struct QA{GLint n;GLenum t;GLboolean k;GLsizei s;const void*p;};static QA qAr[16];static uint32_t qOwn,qArr;static bool qLocal(){return(qOwn&qArr)!=0;}
// The context changes hands.
static bool qStart(){if(!qBuf){qBuf=(char*)memalign(64,Q_N);pthread_t t;if(!qBuf||pthread_create(&t,nullptr,qThread,nullptr))return false;pthread_detach(t);}TLS*t=tl();Ctx*x=t->cur?(Ctx*)st(t->cur)->p:nullptr;if(!x||eglGetCurrentContext()!=x->c)return false;
 qArr=t->st->arr;glFlush();eglMakeCurrent(dpy,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);TLS c=*t;t->q=true;qLive=true;bool ok=false;qSync([&]{TLS*o=tl();*o=c;o->q=false;o->play=true;ok=eglMakeCurrent(dpy,x->s,x->s,x->c);});if(!ok)LOG("driver thread: no context %x",eglGetError());return true;}
static void qStop(){TLS*t=tl();if(!t->q)return;Ctx*x=(Ctx*)st(t->cur)->p;TLS c;qSync([&]{TLS*o=tl();c=*o;glFlush();eglMakeCurrent(dpy,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);});c.q=false;c.play=false;*t=c;qLive=false;if(!eglMakeCurrent(dpy,x->s,x->s,x->c))LOG("drawing thread: no context %x",eglGetError());}
