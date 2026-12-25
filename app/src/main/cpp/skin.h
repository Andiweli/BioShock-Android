// The corners of the figures are moved with their bones on the processor (FSkinner::CacheVertices). The game's own code carries every direction through the integer registers and back, twelve times a corner,
// which a Cortex-A9 pays with a stall each time: a tenth of the whole drawing thread in a fight. The same sum without these detours.
#pragma once
#include <arm_neon.h>
namespace skin{struct M{float32x4_t a,b,c,d;};
static inline M get(const float*m){return{vld1q_f32(m),vld1q_f32(m+4),vld1q_f32(m+8),vld1q_f32(m+12)};}
// position (3 floats), three directions (4 bytes each, 0..255 for -1..1) and the place in the picture (2 floats)
static inline void corner(const M&m,const char*in,char*out){static const float half[4]={127.5f,127.5f,127.5f,0};const float32x4_t h=vld1q_f32(half);/* the fourth byte always becomes 0 */float32x4_t p=vld1q_f32((const float*)in);float32x2_t l=vget_low_f32(p),z=vget_high_f32(p);
 vst1q_f32((float*)out,vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(m.d,m.a,l,0),m.b,l,1),m.c,z,0));
 auto turn=[&](uint16x4_t u){float32x4_t v=vsubq_f32(vcvtq_f32_u32(vmovl_u16(u)),h);float32x2_t l=vget_low_f32(v),z=vget_high_f32(v);return vqmovn_u32(vcvtq_u32_f32(vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(h,m.a,l,0),m.b,l,1),m.c,z,0)));};
 uint16x8_t a=vmovl_u8(vld1_u8((const uint8_t*)in+12));uint16x8_t b=vmovl_u8(vld1_u8((const uint8_t*)in+20));
 vst1_u8((uint8_t*)out+12,vqmovn_u16(vcombine_u16(turn(vget_low_u16(a)),turn(vget_high_u16(a)))));uint16x4_t n=turn(vget_low_u16(b));vst1_lane_u32((uint32_t*)(out+20),vreinterpret_u32_u8(vqmovn_u16(vcombine_u16(n,n))),0);
 vst1_u32((uint32_t*)(out+24),vld1_u32((const uint32_t*)(in+24)));}
static void(*old)(void*,const char*,unsigned,const char*,unsigned,const float*,char*);
static void run(const char*rigid,unsigned nr,const char*soft,unsigned ns,const float*bones,char*out){int was=-1;M m;
 for(;nr;nr--,rigid+=36,out+=40){__builtin_prefetch(rigid+160);int b=(uint8_t)rigid[32];if(b!=was){was=b;m=get(bones+16*b);}corner(m,rigid,out);}
 uint32_t wb=0,ww=0;bool have=false;for(;ns;ns--,soft+=40,out+=40){__builtin_prefetch(soft+160);uint32_t b,w;memcpy(&b,soft+32,4);memcpy(&w,soft+36,4);
  if(!have||b!=wb||w!=ww){have=true;wb=b;ww=w;if((w&255)==255)m=get(bones+16*(b&255));else{m.a=m.b=m.c=m.d=vdupq_n_f32(0);for(int k=0;k<4;k++){uint32_t v=w>>8*k&255;if(!v)continue;float32x2_t f=vdup_n_f32(v*(1/255.f));const float*x=bones+16*(b>>8*k&255);m.a=vmlaq_lane_f32(m.a,vld1q_f32(x),f,0);m.b=vmlaq_lane_f32(m.b,vld1q_f32(x+4),f,0);m.c=vmlaq_lane_f32(m.c,vld1q_f32(x+8),f,0);m.d=vmlaq_lane_f32(m.d,vld1q_f32(x+12),f,0);}}}
  corner(m,soft,out);}}
static void cache(void*me,const char*rigid,unsigned nr,const char*soft,unsigned ns,const float*bones,char*out){
 old(me,rigid,0,soft,0,bones,out);run(rigid,nr,soft,ns,bones,out);}}
