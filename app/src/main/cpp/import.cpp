// First start: reads the IPA (iOS 1.3.5), checks it and stores the game files. Large files are written piece by piece, nothing big is held in memory.
#include "hsa.h"
#include <jni.h>
#include <zlib.h>
#include <android/asset_manager_jni.h>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include "texts.h"
typedef std::vector<uint8_t> Bytes;
// results, the texts are in strings.xml (import_error_<n>)
enum{OK=0,RUNNING=1,NOT_IPA=2,OTHER_GAME=3,OTHER_VERSION=4,ENCRYPTED=5,DAMAGED=6,NO_SPACE=7,WRITE_FAILED=8,NOT_LOCAL=9,NOT_VOICE=10};
static std::atomic<int>result{OK};static std::atomic<long long>doneB,totalB;
struct Entry{std::string name;uint32_t crc,csize,size,off;int method;};
static bool rd(int fd,void*p,size_t n,off64_t at){uint8_t*b=(uint8_t*)p;while(n){ssize_t r=pread64(fd,b,n,at);if(r<=0){if(r<0&&errno==EINTR)continue;return false;}b+=r;n-=r;at+=r;}return true;}
static uint32_t u16(const uint8_t*p){return p[0]|p[1]<<8;}static uint32_t u32(const uint8_t*p){return u16(p)|u16(p+2)<<16;}
static int listZip(int fd,std::vector<Entry>&v){off64_t n=lseek64(fd,0,SEEK_END);if(n<0)return NOT_LOCAL;if(n<100)return NOT_IPA;size_t t=n<66000?(size_t)n:66000;Bytes b(t);if(!rd(fd,b.data(),t,n-t))return NOT_LOCAL;long e=-1;for(long i=(long)t-22;i>=0;i--)if(u32(&b[i])==0x06054b50){e=i;break;}if(e<0)return NOT_IPA;
 uint32_t cnt=u16(&b[e+10]),sz=u32(&b[e+12]),at=u32(&b[e+16]);if(at==0xffffffff||(off64_t)at+sz>n)return NOT_IPA;Bytes c(sz);if(!rd(fd,c.data(),sz,at))return DAMAGED;size_t p=0;for(uint32_t i=0;i<cnt;i++){if(p+46>sz||u32(&c[p])!=0x02014b50)return DAMAGED;uint32_t l=u16(&c[p+28]);if(p+46+l>sz)return DAMAGED;v.push_back({std::string((char*)&c[p+46],l),u32(&c[p+16]),u32(&c[p+20]),u32(&c[p+24]),u32(&c[p+42]),(int)u16(&c[p+10])});p+=46+l+u16(&c[p+30])+u16(&c[p+32]);}return OK;}
static int noWrite(){return errno==ENOSPC?NO_SPACE:WRITE_FAILED;}
static int put(int o,const uint8_t*b,size_t n){while(n){ssize_t r=write(o,b,n);if(r<=0){if(r<0&&errno==EINTR)continue;return noWrite();}b+=r;n-=r;}return OK;}
static int writeFile(const std::string&f,const void*b,size_t n){int o=open(f.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);if(o<0)return noWrite();int r=put(o,(const uint8_t*)b,n);if(close(o)&&!r)r=noWrite();return r;}
// Unpacks one entry into the file o, or into mem when o is -1.
static int unpack(int fd,const Entry&e,int o,Bytes*mem){uint8_t h[30];if(!rd(fd,h,30,e.off)||u32(h)!=0x04034b50)return DAMAGED;off64_t at=(off64_t)e.off+30+u16(h+26)+u16(h+28);if(e.method&&e.method!=8)return DAMAGED;
 const size_t N=256<<10;Bytes in(N),out(e.method?N:0);uint32_t left=e.csize,crc=crc32(0,nullptr,0),got=0;z_stream z;memset(&z,0,sizeof z);if(e.method&&inflateInit2(&z,-15)!=Z_OK)return DAMAGED;int r=OK,zr=Z_OK;
 auto give=[&](const uint8_t*b,size_t n)->int{got+=n;if(got>e.size)return DAMAGED;crc=crc32(crc,b,n);if(mem){mem->insert(mem->end(),b,b+n);return OK;}return put(o,b,n);};
 while(left&&!r){size_t n=left<N?left:N;if(!rd(fd,in.data(),n,at)){r=DAMAGED;break;}at+=n;left-=n;if(!e.method)r=give(in.data(),n);else{z.next_in=in.data();z.avail_in=n;while(!r&&zr!=Z_STREAM_END){z.next_out=out.data();z.avail_out=N;zr=inflate(&z,Z_NO_FLUSH);if(zr!=Z_OK&&zr!=Z_STREAM_END&&zr!=Z_BUF_ERROR){r=DAMAGED;break;}size_t k=N-z.avail_out;if(k)r=give(out.data(),k);if(!z.avail_in&&z.avail_out)break;}}if(!mem)doneB+=n;}
 if(e.method)inflateEnd(&z);if(!r&&(got!=e.size||crc!=e.crc||(e.method&&zr!=Z_STREAM_END)))r=DAMAGED;return r;}
// A file of an interrupted import that is already complete need not be unpacked again.
static bool there(const std::string&f,const Entry&e){struct stat s;if(stat(f.c_str(),&s)||s.st_size!=(off_t)e.size)return false;int fd=open(f.c_str(),O_RDONLY);if(fd<0)return false;Bytes b(256<<10);uint32_t c=crc32(0,nullptr,0);ssize_t n;while((n=read(fd,b.data(),b.size()))>0)c=crc32(c,b.data(),n);close(fd);return!n&&c==e.crc;}
// The program itself: right version, not encrypted, code unchanged (the patches and addresses belong to exactly this code).
// Two versions of the program are known. The second one, changed for iOS 8.4, leaves out one call: [moviePlayer stop] before a film starts (patches.cpp puts it back).
static int checkBinary(const Bytes&b){if(b.size()<4096||u32(&b[0])!=0xfeedface||u32(&b[4])!=12)return OTHER_VERSION;size_t p=28;uint32_t n=u32(&b[16]);int r=OTHER_VERSION;for(uint32_t i=0;i<n&&p+56<b.size();i++){uint32_t c=u32(&b[p]),l=u32(&b[p+4]);if(c==0x21&&u32(&b[p+16]))return ENCRYPTED;
  if(c==1)for(size_t z=p+56;z+68<=p+l&&z+68<=b.size();z+=68)if(!memcmp(&b[z],"__text\0",7)){size_t f=u32(&b[z+40]),s=u32(&b[z+36]);if(f+s>b.size())return DAMAGED;uint32_t k=(uint32_t)crc32(crc32(0,nullptr,0),&b[f],s);if(k==0xb35a5c2a||k==0x92bd25b3)r=OK;}
  p+=l;}return r;}
// Localized<language>.lbf holds the original texts of a language (UTF-16 names). In this IPA the loose files of English and French were replaced by Russian ones.
static int restoreTexts(const std::string&out,const char*lang){std::string f=out+"/Localized"+lang+".lbf";FILE*h=fopen(f.c_str(),"rb");if(!h)return OK;fseek(h,0,SEEK_END);Bytes b(ftell(h));rewind(h);size_t g=fread(b.data(),1,b.size(),h);fclose(h);if(g!=b.size())return DAMAGED;
 std::vector<std::string>have;if(DIR*d=opendir(out.c_str())){while(dirent*e=readdir(d))have.push_back(e->d_name);closedir(d);}
 size_t p=0;int n=0;while(p<b.size()){size_t l=b[p++];if(l&0x80||p+l*2+4>b.size())return DAMAGED;std::string name;for(size_t i=0;i<l;i++){uint32_t c=u16(&b[p+i*2]);if(c)name+=(char)(c<128?c:'_');}p+=l*2;uint32_t s=u32(&b[p]);p+=4;if(s>b.size()-p)return DAMAGED;size_t d=name.find_last_of("/\\");if(d!=name.npos)name=name.substr(d+1);if(name.empty()||name[0]=='.')return DAMAGED;for(auto&h:have)if(!strcasecmp(h.c_str(),name.c_str()))name=h; // same file, other capital letters
  if(int r=writeFile(out+"/"+name,&b[p],s))return r;p+=s;n++;}LOG("import: %d original texts of %s",n,lang);return OK;}
static int menuTexts(const std::string&out,AAssetManager*am){auto file=[&](const char*l){std::string t;if(FILE*f=fopen((out+"/"+l+".lproj/Localizable.strings").c_str(),"rb")){char c[4096];size_t n;while((n=fread(c,1,sizeof c,f)))t.append(c,n);fclose(f);}return t;};
 for(auto l:{"en","fr"}){if(!textsRussian(file(l))){LOG("import: menu texts %s are the original ones",l);continue;}AAsset*a=am?AAssetManager_open(am,(std::string("texts/")+l+".txt").c_str(),AASSET_MODE_BUFFER):nullptr;if(!a){LOG("menu texts %s missing in the app",l);continue;}
  std::string t=textsMake(file("de"),std::string((const char*)AAsset_getBuffer(a),AAsset_getLength(a)));AAsset_close(a);if(t.empty()){LOG("import: no names for the menu texts");continue;}if(int r=writeFile(out+"/"+l+".lproj/Localizable.strings",t.data(),t.size()))return r;LOG("import: menu texts %s made",l);}return OK;}
static bool skip(const std::string&n){auto pre=[&](const char*s){return n.compare(0,strlen(s),s)==0;};return pre("_CodeSignature")||pre("SC_Info")||n=="iTunesArtwork"||((pre("Default")||pre("Icon"))&&n.size()>4&&n.compare(n.size()-4,4,".png")==0);}
static int run(int fd,const std::string&dir,AAssetManager*am){std::vector<Entry>all,v;int r=listZip(fd,all);if(r)return r;std::string app;for(auto&e:all)if(e.name.compare(0,8,"Payload/")==0&&e.name.size()>15&&e.name.compare(e.name.size()-15,15,".app/Info.plist")==0&&e.name.find('/',8)==e.name.size()-11)app=e.name.substr(0,e.name.size()-10);if(app.empty())return NOT_IPA;
 long long total=0,need=0;const Entry*bin=nullptr;bool info=false;for(auto&e:all){if(e.name.compare(0,app.size(),app)||e.name.back()=='/')continue;std::string n=e.name.substr(app.size());if(n.find("..")!=n.npos||n[0]=='/')return NOT_IPA;if(skip(n))continue;if(n=="Info.plist"){Bytes b;if(unpack(fd,e,-1,&b))return DAMAGED;std::string s((char*)b.data(),b.size());if(s.find("com.2k.bioshock")==s.npos)return OTHER_GAME;if(s.find("1.3.5")==s.npos)return OTHER_VERSION;info=true;}
  Entry x=e;x.name=n;v.push_back(x);total+=e.csize;need+=e.size+4096;}
 for(auto&e:v)if(e.name=="bioshock")bin=&e;if(!info||!bin)return OTHER_GAME;{Bytes b;b.reserve(bin->size);if(unpack(fd,*bin,-1,&b))return DAMAGED;if((r=checkBinary(b)))return r;}
 std::string out=dir+"/bioshock.app";unlink((dir+"/import.ok").c_str());unlink((dir+"/voice.ok").c_str());mkdir(out.c_str(),0777);
 // what is there already is replaced and counts as free. 200 MB more for the converted textures and saved games
 long long have=0;need+=200ll<<20;struct stat s;for(auto&e:v)if(!stat((out+"/"+e.name).c_str(),&s))have+=s.st_size;if(!stat((dir+"/textures.bin").c_str(),&s))have+=s.st_size;struct statvfs f;if(!statvfs(dir.c_str(),&f)){long long fr=(long long)f.f_bavail*f.f_frsize;LOG("import: %lld MB free, %lld MB there, %lld MB needed",fr>>20,have>>20,need>>20);if(fr+have<need)return NO_SPACE;}
 totalB=total;std::set<std::string>dirs;for(auto&e:v)for(size_t p=0;(p=e.name.find('/',p))!=e.name.npos;p++){std::string d=out+"/"+e.name.substr(0,p);if(dirs.insert(d).second)mkdir(d.c_str(),0777);}
 // two at a time: unpacking and writing overlap
 std::atomic<size_t>next{0};std::atomic<int>bad{OK};auto work=[&]{size_t k;while(!bad&&(k=next++)<v.size()){const Entry&e=v[k];std::string to=out+"/"+e.name;if(there(to,e)){doneB+=e.csize;continue;}int o=open(to.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);int r=o<0?noWrite():unpack(fd,e,o,nullptr);if(o>=0&&close(o)&&!r)r=noWrite();if(r){LOG("import: %s failed (%d)",e.name.c_str(),r);int z=OK;bad.compare_exchange_strong(z,r);}}};
 std::thread second(work);work();second.join();if(bad)return bad;
 for(auto l:{"int","fra"})if((r=restoreTexts(out,l)))return r;
 if((r=menuTexts(out,am)))return r;
 sync();static const char ok[]="1.3.5 1\n";return writeFile(dir+"/import.ok",ok,sizeof ok-1);}
// SpeechPackage.<language>, the voice pack that 2K offered for the game: a zip with the sound banks, some sound packages and films of one language.
// The game would read it from another folder and then miss everything the pack does not have, so its files take the place of those from the IPA. The banks have the same order in all languages.
static int runVoice(int fd,const std::string&dir,const std::string&mark){std::vector<Entry>all,v;int r=listZip(fd,all);if(r)return r==NOT_IPA?NOT_VOICE:r;std::string out=dir+"/bioshock.app";std::map<std::string,std::string>have;auto low=[](std::string s){for(auto&c:s)if(c>='A'&&c<='Z')c+=32;return s;};
 for(std::string d:{std::string("/"),std::string("/IOSAudio/")})if(DIR*h=opendir((out+d).c_str())){while(dirent*e=readdir(h))have[low(e->d_name)]=out+d+e->d_name;closedir(h);}
 long long total=0,big=0;bool bank=false;for(auto&e:all){if(e.name.find('/')!=e.name.npos||e.name.find('\\')!=e.name.npos)continue;std::string n=low(e.name);if(n.size()>4&&n.compare(n.size()-4,4,".mp4")==0)n.replace(n.size()-4,4,".m4v");auto i=have.find(n);if(i==have.end()){LOG("voice pack: %s is not part of the game",e.name.c_str());continue;}
  Entry x=e;x.name=i->second;v.push_back(x);total+=e.csize;if(n=="streams_1_audio.fsb")bank=true;if((long long)e.size>big)big=e.size;}
 if(!bank)return NOT_VOICE;struct statvfs f;if(!statvfs(dir.c_str(),&f)&&(long long)f.f_bavail*f.f_frsize<big+(16ll<<20))return NO_SPACE;totalB=total;unlink((dir+"/voice.ok").c_str());
 // each file is complete before it replaces the old one: after an interruption the game still has a whole file everywhere
 for(auto&e:v){if(there(e.name,e)){doneB+=e.csize;continue;}std::string t=out+"/voice.tmp";int o=open(t.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);r=o<0?noWrite():unpack(fd,e,o,nullptr);if(o>=0&&close(o)&&!r)r=noWrite();if(!r&&rename(t.c_str(),e.name.c_str()))r=noWrite();if(r){unlink(t.c_str());LOG("voice pack: %s failed (%d)",e.name.c_str(),r);return r;}}
 LOG("voice pack: %d files replaced",(int)v.size());sync();return writeFile(dir+"/voice.ok",mark.data(),mark.size());}
#define J(r,n) extern "C" JNIEXPORT r JNICALL Java_com_ast_bioshockios_ImportActivity_##n
J(void,nStart)(JNIEnv*e,jclass,jint fd,jstring dir,jobject assets,jstring voice){if(result==RUNNING){close(fd);return;}const char*c=e->GetStringUTFChars(dir,nullptr);std::string d=c;e->ReleaseStringUTFChars(dir,c);std::string mark;if(voice){c=e->GetStringUTFChars(voice,nullptr);mark=c;e->ReleaseStringUTFChars(voice,c);}static jobject keep;if(!keep)keep=e->NewGlobalRef(assets);AAssetManager*am=AAssetManager_fromJava(e,keep);result=RUNNING;doneB=0;totalB=0;std::thread([fd,d,am,mark]{timespec a,b;clock_gettime(CLOCK_MONOTONIC,&a);int r=mark.empty()?run(fd,d,am):runVoice(fd,d,mark);close(fd);clock_gettime(CLOCK_MONOTONIC,&b);LOG("import result %d after %ld s",r,(long)(b.tv_sec-a.tv_sec));result=r;}).detach();}
J(jint,nResult)(JNIEnv*,jclass){return result;}
J(jint,nPermille)(JNIEnv*,jclass){long long t=totalB;return t?(jint)(doneB*1000/t):0;}
