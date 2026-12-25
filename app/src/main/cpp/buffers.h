// The game makes and deletes a vertex buffer for almost every moving thing in every picture. That is cheap on Apple's driver, but not on Android
// (Tegra 3: a quarter of the render thread). So the game gets its own numbers, and the real buffers are used again three pictures after their deletion,
// when the graphics chip is done with them.
#pragma once
#include <deque>
struct Buf{GLuint real;int cls,slot;GLsizeiptr len;bool used,empty;};struct OldBuf{GLuint real;int frame;};
static std::mutex bufM;static std::vector<Buf>bufs(1);static std::vector<GLuint>bufFree;static std::deque<OldBuf>bufPool[2][20];
static int bufSlot(GLenum t){return t==GL_ELEMENT_ARRAY_BUFFER;}
static int bufClass(GLsizeiptr n){int c=0;for(GLsizeiptr s=256;s<n;s*=2)c++;return c;}
static void bufGen(GLsizei n,GLuint*o){std::lock_guard<std::mutex>l(bufM);for(int i=0;i<n;i++){if(bufFree.empty()){bufs.push_back({});o[i]=(GLuint)bufs.size()-1;}else{o[i]=bufFree.back();bufFree.pop_back();}bufs[o[i]]={0,-1,0,0,true,true};}}
static void bufBind(GLenum t,GLuint b){tl()->buf[bufSlot(t)]=b;}
static void bufNeed(int k){GLuint b=tl()->buf[k],r=0;if(b){std::lock_guard<std::mutex>l(bufM);if(b<bufs.size())r=bufs[b].real;if(!r)return;/* bound when its data comes */}bufReal(k,r);}
static void bufData(GLenum t,GLsizeiptr n,const void*d,GLenum u){int k=bufSlot(t),c=bufClass(n);GLuint b=tl()->buf[k],r=0;bool mine=c<20&&(u!=GL_STATIC_DRAW||n<=65536),again=false,had=false,keep=false;if(!b){bufReal(k,0);glBufferData(t,n,d,u);return;}
 {std::lock_guard<std::mutex>l(bufM);if(b>=bufs.size())return;Buf&x=bufs[b];if(!tl()->play)x.len=n;if(x.real){had=true;keep=x.cls>=0&&n<=((GLsizeiptr)256<<x.cls);c=x.cls;if(!keep)x.cls=-1;if(keep&&x.empty)had=false,again=true,r=x.real;if(d)x.empty=false;}else if(mine){auto&q=bufPool[k][c];if(!q.empty()&&g_frames>=q.front().frame+3){r=q.front().real;q.pop_front();x.real=r;x.cls=c;x.slot=k;x.empty=!d;again=true;g_bufAgain++;}}}
 if(had){bufNeed(k);if(keep){glBufferData(t,(GLsizeiptr)256<<c,nullptr,GL_DYNAMIC_DRAW);if(d)glBufferSubData(t,0,n,d);}else glBufferData(t,n,d,u);return;}
 if(!again)glGenBuffers(1,&r);bufReal(k,r);if(!again){glBufferData(t,mine?(GLsizeiptr)256<<c:n,mine?nullptr:d,mine?GL_DYNAMIC_DRAW:u);std::lock_guard<std::mutex>l(bufM);Buf&x=bufs[b];x.real=r;x.cls=mine?c:-1;x.slot=k;x.empty=!d;g_bufNew++;}
 if(mine&&d)glBufferSubData(t,0,n,d);}
static void bufDelete(GLsizei n,const GLuint*o){TLS*tls=tl();for(int i=0;i<n;i++){GLuint b=o[i],r=0;if(!b)continue;for(int k=0;k<2;k++)if(tls->buf[k]==b)tls->buf[k]=0;
  {std::lock_guard<std::mutex>l(bufM);if(b>=bufs.size()||!bufs[b].used)continue;Buf&x=bufs[b];if(x.real){if(x.cls>=0&&bufPool[x.slot][x.cls].size()<256)bufPool[x.slot][x.cls].push_back({x.real,g_frames});else r=x.real;}x={};bufFree.push_back(b);}if(r){for(GLuint&h:sta()->buf)if(h==r)h=0;glDeleteBuffers(1,&r);bufGenN++;}}}
static void bufFilled(GLenum t){GLuint b=tl()->buf[bufSlot(t)];std::lock_guard<std::mutex>l(bufM);if(b<bufs.size())bufs[b].empty=false;}
static void bufLenSet(GLenum t,GLsizeiptr n){GLuint b=tl()->buf[bufSlot(t)];std::lock_guard<std::mutex>l(bufM);if(b<bufs.size())bufs[b].len=n;} // when the call is only written down
static GLsizeiptr bufLen(GLenum t){GLuint b=tl()->buf[bufSlot(t)];std::lock_guard<std::mutex>l(bufM);return b<bufs.size()?bufs[b].len:0;}
