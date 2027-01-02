#pragma once
#include "render.hpp"
#include "spring.hpp"
namespace trail {
// Input never scrubs a playing attack. Both sides have a local clock,
// including through a double click, a late second release or a quick grab.
struct VineAttack {
 static constexpr float spacing=.231f,duration=.49f;
 struct Side {
  float age=2;
  Damped reach,sweep,follow,lean,impact;
  V mark{},from{};
  float lane=0,priorLane=0;
  float adjust()const{return smooth(0,.104f,age);}
  V target()const{return mix(from,mark,adjust());}
  float separation()const{return mix(priorLane,lane,adjust());}
  void start(V at,bool pair,float delay=0){
   // Even a re-strike on the opposite side of the cursor starts at
   // the currently visible tip, with its previous spread.
   from=active()?target():at;priorLane=active()?separation():float(pair);
   age=-delay;mark=at;lane=float(pair);
  }
  bool active()const{return age<duration||reach.x>.0002f||abs(lean.x)>.0005f;}
  void tick(float dt,bool blocked,bool waiting){
   if(blocked)age=2;
   if(!active())return;
   // Resolve short contacts consistently even on a 30 Hz display.
   int steps=max(1,int(ceil(dt*240.f)));
   float h=dt/steps;
   for(int i=0;i<steps;i++){
    if(!waiting)age=min(2.f,age+h);
    float t=waiting?2.f:age;
    float out=.58f*smooth(.004f,.114f,t)+.42f*smooth(.084f,.175f,t);
    float back=1-smooth(.213f,.418f,t);
    float crack=smooth(.075f,.178f,t)*(1-smooth(.235f,.414f,t));
    float recoil=smooth(.175f,.26f,t)*(1-smooth(.26f,.446f,t));
    impact.to(smooth(.107f,.18f,t)*(1-smooth(.226f,.322f,t)),106.f,.995f,h);
    reach.to(out*back,blocked||waiting||t>=2?64.f:129.f,.956f,h);
    sweep.to(crack,110.f,.90f,h);
    follow.to(recoil,93.f,.94f,h);
    lean.to(-.44f*at(t,.063f,.055f)+at(t,.165f,.079f)-.26f*at(t,.295f,.078f),67.f,.90f,h);
   }
  }
 };
 Side side[2];
 bool active()const{return side[0].active()||side[1].active();}
 float trigger(bool second,bool together=false,V mark={}){
  if(together){
   for(auto& a:side)a.start(mark,true);
   return duration;
  }
  if(!second){side[0].start(mark,false);return duration;}
  float delay=max(0.f,spacing-side[0].age);
  side[1].start(mark,false,delay);
  return delay+duration;
 }
 // A new wheel report retracts an old lash. Conversely a new tap
 // during braking keeps its timing until the collar faces forward.
 void cancel(){for(auto& a:side)a.age=2;}
 void tick(float dt,bool blocked,bool waiting=false){
  for(auto& s:side)s.tick(dt,blocked,waiting);
 }
 void aim(View& v,V origin,float size)const{
  // The point sampled at the click is a fixed destination. During a
  // chase the target can leave the natural reach of a single stroke.
  for(int k=0;k<2;k++)if(v.strike[k].length>.001f){
   V delta=(side[k].target()-origin)/size;
   float gap=delta.len();
   float guide=sat(side[k].impact.x)*smooth(.21f,.51f,gap)*(1-smooth(1.71f,2.4f,gap));
   if(gap>1.04f){
    float over=gap-1.04f;
    delta*= (1.04f+over/(1+5.5f*over))/gap;
   }
   delta.x+=side[k].separation()*(k?1.f:-1.f)*clamp(3.33f/size,.052f,.105f);
   v.strike[k].target=delta*themes[Snivy].unit;
   v.strike[k].guide=guide;
  }
 }
 void apply(View& v,float power)const{
  if(!active()||power<=.0001f)return;
  float load=0,twist=0,back=0;
  for(int i=0;i<2;i++){
   const auto& a=side[i];
   float sign=i?1.f:-1.f;
   float lean=a.lean.x*power;
   v.strike[i]={sat(a.reach.x)*power,sat(a.sweep.x),sat(a.follow.x)};
   load+=lean;twist+=sign*lean;back+=sign*a.follow.x*power;
   // The two little hands are counterweights, not the whip roots.
   v.detail.arm[1-i]+=Vec{-.41f*lean,.16f*sign*lean,.13f*sign*lean};
  }
  float push=load/(1+.29f*abs(load));
  auto& d=v.detail;
  d.chest+=.18f*push;d.breathe+=.059f*push;
  d.headPitch-=.066f*push;d.headRoll+=.101f*twist;
  v.headYaw-=.162f*twist;d.hips+=.12f*twist;
  for(int i=0;i<4;i++){
   d.curl[i]+=(.11f-.027f*i)*twist-(.051f+.026f*i)*back;
   d.lift[i]+=.081f*push;
  }
 }
};
}
