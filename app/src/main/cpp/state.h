// The game sets everything anew for every single thing it draws and takes it back afterwards: 770 texture bindings, 770 buffer bindings and 600 shader values for 135 things in one picture,
// most of them without any effect. Every one of these calls costs a lock and a check in the driver. So the wishes are only noted, and the driver hears of them when something is drawn, and only of what is different then.
#pragma once
struct Uni{int n=0,first=-1;std::vector<uint32_t>v;}; // the last value of a shader variable
struct St{GLuint unit=0,realUnit=0,want[16][2]={},have[16][2]={},buf[2]={},prog=0,realProg=0;uint32_t dirty=0,arr=0,realArr=0;int texGen=0,bufGen=0,progGen=0;std::vector<std::vector<Uni>>uni;};
static St stNone;static std::atomic<int>texGen,bufGenN,progGen;static std::atomic<St*>uniOwner;
static St*sta(){St*s=tl()->st;return s?s:&stNone;}
static void stMark(St*s,GLuint u){if(s->want[u][0]!=s->have[u][0]||s->want[u][1]!=s->have[u][1])s->dirty|=1u<<u;else s->dirty&=~(1u<<u);}
// A name that was deleted (by any thread) can come back as another texture: then nothing is certain any more.
static void stGen(St*s){int g=texGen;if(g==s->texGen)return;s->texGen=g;for(int u=0;u<16;u++){for(GLuint&h:s->have[u])if(h)h=~0u;stMark(s,u);}}
static void stUnit(St*s,GLuint u){if(s->realUnit!=u){glActiveTexture(GL_TEXTURE0+u);s->realUnit=u;}}
static void stApply(St*s,GLuint u){for(int k=0;k<2;k++)if(s->want[u][k]!=s->have[u][k]){stUnit(s,u);glBindTexture(k?GL_TEXTURE_CUBE_MAP:GL_TEXTURE_2D,s->want[u][k]);s->have[u][k]=s->want[u][k];}s->dirty&=~(1u<<u);}
static void stActive(GLenum u){u-=GL_TEXTURE0;if(u<16)sta()->unit=u;}
// before anything that works on the texture itself
static St*stTex(){St*s=sta();stGen(s);stApply(s,s->unit);stUnit(s,s->unit);return s;}
static void stBind(GLenum t,GLuint x){St*s=sta();s->want[s->unit][t==GL_TEXTURE_CUBE_MAP]=x;stMark(s,s->unit);}
static void qDrain();static void stDelTex(GLsizei n,const GLuint*o){qDrain();St*s=sta();for(int i=0;i<n;i++)if(o[i])for(int u=0;u<16;u++)for(GLuint&w:s->want[u])if(w==o[i])w=0;glDeleteTextures(n,o);texGen++;stGen(s);}
static void stArr(GLuint i,bool on){St*s=sta();if(i<32)s->arr=on?s->arr|1u<<i:s->arr&~(1u<<i);}
static void stArrays(St*s){for(uint32_t d=s->arr^s->realArr;d;d&=d-1){int i=__builtin_ctz(d);if(s->arr>>i&1)glEnableVertexAttribArray(i);else glDisableVertexAttribArray(i);}s->realArr=s->arr;}
static void stProg(St*s){if(s->prog!=s->realProg){glUseProgram(s->prog);s->realProg=s->prog;}}
static void bufReal(int k,GLuint r){St*s=sta();int g=bufGenN;if(g!=s->bufGen){s->bufGen=g;for(GLuint&b:s->buf)if(b)b=~0u;}if(s->buf[k]!=r){glBindBuffer(k?GL_ELEMENT_ARRAY_BUFFER:GL_ARRAY_BUFFER,r);s->buf[k]=r;}}
static void bufNeed(int k);
static void stDraw(bool elements){St*s=sta();stGen(s);while(s->dirty)stApply(s,__builtin_ctz(s->dirty));if(s->arr!=s->realArr)stArrays(s);stProg(s);if(elements)bufNeed(1);}
static void stAll(){stDraw(true);bufNeed(0);stTex();}
// Shader values: true = the program has this value already.
static bool uniSame(GLint l,int n,int words,const void*v){if(l<0)return true;St*s=sta();int g=progGen;if(uniOwner!=s||g!=s->progGen){uniOwner=s;s->progGen=g;s->uni.clear();}if(l>511){stProg(s);return false;}
 if(s->prog>=s->uni.size())s->uni.resize(s->prog+64);auto&p=s->uni[s->prog];if(p.size()<(size_t)l+n)p.resize(l+n+8);Uni&x=p[l];
 if(x.first==l&&x.n==n&&!memcmp(x.v.data(),v,words*4))return true;
 // arrays: a value written into the middle of one, or one written over single values, makes the others unknown
 for(int i=l;i<l+n&&i<(int)p.size();i++){int f=p[i].first;if(f>=0&&f!=l){int e=f+p[f].n;for(int j=f;j<e&&j<(int)p.size();j++)if(p[j].first==f)p[j].first=-1;}}
 if(x.first==l&&x.n>n)for(int j=l+n;j<l+x.n&&j<(int)p.size();j++)if(p[j].first==l)p[j].first=-1;
 x.n=n;x.v.assign((const uint32_t*)v,(const uint32_t*)v+words);for(int i=l;i<l+n;i++)p[i].first=l;stProg(s);return false;}
