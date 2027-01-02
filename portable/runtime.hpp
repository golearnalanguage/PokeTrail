#pragma once
#define TRAIL_PORTABLE 1
#include "assets.hpp"
#include "../engine/draw.hpp"
namespace trail {
inline bool validModelBytes(const BYTE* data,unsigned n,const unsigned* spec){
 if(!data||n!=spec[0])return false;
 // Reject stale/corrupt model caches before touching any rig offsets.
 static const auto table=[]{
  array<unsigned,256> t{};
  for(unsigned i=0;i<256;i++){
   unsigned c=i;
   for(int j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));
   t[i]=c;
  }
  return t;
 }();
 unsigned hash=~0u;
 for(unsigned j=0;j<n;j++)hash=(hash>>8)^table[(hash^data[j])&255];
 return (~hash)==spec[1];
}
inline bool readModel(int i,const BYTE* data,unsigned n){
 if(!valid(i)||!validModelBytes(data,n,assetChecks[i]))return false;
 auto& m=library.rigs[i];
 if(!m.nb)m.load(i,data,n);
 return m.nb>0;
}
struct LiveScene {
 Pet pet;Paint canvas;
 float presence=1;
 void reset(int id,float x,float y,float size){
  pet.cfg.theme=id;pet.cfg.size=clamp(int(size),Smallest,Biggest);
  pet.reset({x,y});
 }
 void input(int event,float amount,float x,float y){
  if(event>=0&&event<=6)pet.eventAt(Event(event),clamp(amount,-6.f,6.f),{x,y});
 }
 void advance(V p,float dt,R desktop,int flags,int pointer,float size,float power){
  auto& cfg=pet.cfg;
  cfg.outline=flags&1;cfg.effects=flags&2;cfg.autoFade=flags&4;cfg.keep=flags&8;
  cfg.size=clamp(int(size),Smallest,Biggest);cfg.power=clamp(int(power),0,100);
  bool busy=pointer==8;
  pet.screen=desktop;pointer=busy?0:clamp(pointer,0,6);
  pet.advance(p,dt,flags&16,false,busy,pointer==1,Pin(pointer));
  // During an explicit preview the live companion can fade away over
  // the controls. Keep the advancing pose and the hotspot independent.
  bool controls=flags&32;
  presence=follow(presence,controls?0.f:1.f,controls?33.f:22.f,dt);
 }
 void draw(float scale,bool separateContact=false){
  float original=pet.opacity;
  pet.opacity*=presence;
  canvas.begin(scale);pet.paint(canvas,separateContact);
  pet.opacity=original;
 }
 void frame(V p,float dt,R desktop,int flags,int pointer,float size,float power,float scale){
  advance(p,dt,desktop,flags,pointer,size,power);
  draw(scale);
 }
};
}
