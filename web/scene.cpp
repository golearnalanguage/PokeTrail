#include "../portable/hero.hpp"
#include "optional_assets.hpp"
using namespace trail;
namespace {
vector<BYTE> bytes;
LiveScene scene;
Paint* drawing=&scene.canvas;
vector<unsigned> rgba;
Showcase hero;
}
#define ENTRY(name) extern "C" __attribute__((export_name(#name)))
ENTRY(seed) void seed(unsigned n){scene.pet.dizzy.turns.dice=n;}
ENTRY(reserve) BYTE* reserve(int i,unsigned count){
 if(!known(i)||count!=(valid(i)?assetChecks[i][0]:extraChecks[i-Count][0]))return nullptr;
 bytes.resize(count);return bytes.data();
}
ENTRY(install) int install(int i){
 if(!optional(i))return readModel(i,bytes.data(),unsigned(bytes.size()));
 if(!validModelBytes(bytes.data(),unsigned(bytes.size()),extraChecks[i-Count]))return 0;
 auto item=std::make_shared<Rig>();
 item->load(i,bytes.data(),bytes.size());library.active=std::move(item);return 1;
}
ENTRY(releaseExtra) void releaseExtra(){library.active.reset();}
ENTRY(residentExtra) int residentExtra(){return library.active?library.active->id:-1;}
static bool ready(int i){
 return valid(i)?model(i).nb!=0:optional(i)&&library.active&&library.active->id==i;
}
ENTRY(selectPet) int selectPet(int i,float x,float y,int size,int distance){
 if(!ready(i))return 0;
 scene.pet.cfg.distance=clamp(distance,0,MaxDistance);
 // Keep the pointer's liquid contour alive across a model download,
 // while discarding every pose and gesture of the previous character.
 bool swapping=scene.pet.initial&&scene.pet.id!=i&&scene.pet.waiting.visible();
 auto indicator=scene.pet.waiting;
 scene.reset(i,x,y,float(size));
 if(swapping)scene.pet.waiting=indicator;
 return 1;
}
ENTRY(sendEvent) void sendEvent(int e,float a,float x,float y){scene.input(e,a,x,y);}
ENTRY(followPet) void followPet(float x,float y,float dt,float width,float height,int flags,int pin,float size,float power,float scale,int distance){
 drawing=&scene.canvas;
 scene.pet.cfg.distance=clamp(distance,0,MaxDistance);
 scene.frame({x,y},dt,rect(0,0,width,height),flags,pin,size,power,scale);
}
ENTRY(showcase) void showcase(int i,float size,float dt,float x,float y,int state){
 if(!ready(i))return;
 drawing=&hero.canvas;
 hero.show(i,clamp(size,48.f,720.f),dt,x,y,state);
}
ENTRY(commandCount) int commandCount(){return int(drawing->ops.size());}
ENTRY(commands) const Op* commands(){return drawing->ops.data();}
ENTRY(points) const V* points(){return drawing->vertices.data();}
ENTRY(imageWidth) int imageWidth(){return drawing->w;}
ENTRY(imageHeight) int imageHeight(){return drawing->h;}
ENTRY(sprite) const unsigned* sprite(){
 size_t n=size_t(drawing->w)*drawing->h;rgba.resize(n);
 for(size_t i=0;i<n;i++){
  unsigned c=drawing->image[i],a=c>>24;
  if(a==255)rgba[i]=0xff000000|((c&255)<<16)|(c&0xff00)|((c>>16)&255);
  else if(!a)rgba[i]=0;
  else{
   auto straight=[&](int k){return min(255u,(((c>>k)&255)*255+a/2)/a);};
   rgba[i]=(a<<24)|(straight(0)<<16)|(straight(8)<<8)|straight(16);
  }
 }
 return rgba.data();
}
ENTRY(status) int status(){const auto& p=scene.pet;
 return (p.id&7)|((p.id&8)<<13)|(p.down?8:0)|(p.wheel.active()?16:0)|(p.dizzy.active()?32:0)|(p.nap>1?64:0)|(p.idle>2?128:0)|
  (p.dizzy.imbalance>.02f?256:0)|(p.dizzy.down>.4f?512:0)|(p.isBusy?1024:0)|
  (p.waiting.visible()?2048:0)|(p.dizzy.laps<<12);
}
