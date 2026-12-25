// The menu texts in English and French. In a Russian IPA their two files hold Russian texts; then they are made anew:
// the names of the entries, which are the English texts for the most part, come from the German file of the player's own IPA,
// assets/texts/<language>.txt adds what differs from the name. Its lines are "<FNV-1a of the name> <text>". An IPA with its original texts keeps them.
#pragma once
#include <map>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdlib>
static uint32_t textHash(const std::string&s){uint32_t h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
static bool textsRussian(const std::string&t){int n=0;for(unsigned char c:t)n+=c==0xd0||c==0xd1;return n>100;}
// the names in the file, still with their escapes
static std::vector<std::string>textNames(const std::string&t){std::vector<std::string>o;size_t p=0;auto str=[&](std::string&s){size_t b=++p;while(p<t.size()&&t[p]!='"')p+=t[p]=='\\'?2:1;if(p>=t.size())return false;s=t.substr(b,p++-b);return true;};
 while(p<t.size()){char c=t[p],d=p+1<t.size()?t[p+1]:0;if(c=='/'&&d=='/'){while(p<t.size()&&t[p]!='\n')p++;}else if(c=='/'&&d=='*'){p=t.find("*/",p+2);if(p==t.npos)break;p+=2;}else if(c=='"'){std::string k,v;if(!str(k))break;while(p<t.size()&&t[p]!='"'&&t[p]!=';')p++;if(p<t.size()&&t[p]=='"'){if(!str(v))break;o.push_back(k);}}else p++;}return o;}
static std::string textsMake(const std::string&german,const std::string&own){std::map<uint32_t,std::string>m;for(size_t p=0;p<own.size();){size_t e=own.find('\n',p);if(e==own.npos)e=own.size();if(e-p>=9)m[(uint32_t)strtoul(own.substr(p,8).c_str(),nullptr,16)]=own.substr(p+9,e-p-9);p=e+1;}
 std::string o;for(auto&k:textNames(german)){auto i=m.find(textHash(k));o+="\""+k+"\" = \""+(i==m.end()?k:i->second)+"\";\n";}return o;}
