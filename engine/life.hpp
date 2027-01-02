#pragma once
#include "pursuit.hpp"
#include "render.hpp"
namespace trail {
// A click adds velocity instead of replacing the pose. The ears or
// shoulder react first, then the wing tips, ruff, crest or tail.
// Lobes overlap on rapid input without advancing the cursor itself.
struct FollowThrough {
 Damped tap,tilt,end,tip,tail;
 float age=2;
 void impulse(float force,float sign){
  age=0;
  tap.v=clamp(tap.v+39.f*force,-48.f,48.f);
  tilt.v=clamp(tilt.v+32.f*force*sign,-43.f,43.f);
 }
 void advance(float dt){
  if(age>=1.35f)return;
  age+=dt;
  int n=max(1,int(ceil(dt*240)));
  for(int j=0;j<n;++j){
   float h=dt/n;
   tap.to(0,31,.486f,h);tilt.to(0,25,.51f,h);
   end.to(tap.x,38.f,.582f,h);tip.to(end.x,31.f,.55f,h);
   tail.to(tilt.x,23.f,.64f,h);
  }
 }
 void apply(View& v,int id,float weight)const{
  if(age>=1.35f||weight<.0001f)return;
  auto& a=v.detail;
  float p=weight*tap.x,q=weight*end.x,t=weight*tip.x;
  float s=weight*tilt.x,f=weight*tail.x;
  switch(id){
   case Pika:
    a.earPitch+=.177f*p;a.earBend+=.226f*(q-.54f*t);
    a.earTilt+=.092f*s;v.tailLift+=.107f*t;v.tailYaw-=.103f*f;break;
   case Turtle:
    a.headRoll-=.091f*s;v.tailYaw+=.217f*f;a.lift[1]+=.096f*t;
    a.elbow[0].x+=.28f*q;a.elbow[1].x+=.27f*t;break;
   case Bulb:
    a.flick[0]+=.235f*(p+.31f*s);a.flick[1]+=.212f*(q-.29f*s);
    a.bud={.154f*(p-.68f*t),-.078f*f,.102f*s};break;
   case Ember:
    for(int k=0;k<5;k++)a.lift[k]+=.063f*mix(p,t,.25f*k);
    a.curl[4]-=.144f*f;a.headRoll+=.048f*s;break;
   case Mew:
    a.arm[0].x-=.26f*s;a.arm[1].x+=.26f*s;
    a.flick[0]+=.136f*p;a.flick[1]+=.139f*q;
    for(int k=0;k<7;k++)a.lift[k]+=.061f*mix(q,t,k/6.f);break;
   case Karp:
    a.fin+=.37f*q+.265f*t;a.lift[1]-=.094f*t;break;
   case Piplup:
    a.arm[0].y-=.246f*p;a.arm[1].y+=.246f*p;
    a.elbow[0].y-=.234f*q;a.elbow[1].y+=.234f*q;
    a.headRoll+=.084f*s;a.lift[0]+=.24f*t;break;
   case Eevee:
    a.earPitch+=.187f*p;a.earTilt+=.121f*s;
    a.earBend+=.26f*q;a.earEnd+=.115f*f;
    v.tailYaw-=.26f*f;a.lift[1]+=.132f*t;break;
   case Jirachi:
    a.earTilt+=.243f*s;a.earPitch-=.21f*q;
    for(int k=0;k<6;k++)a.lift[k]+=.115f*mix(p,t,.2f*k);
    a.earBend-=.228f*f;break;
   case Emolga:
    a.earPitch+=.13f*p;a.earBend+=.215f*q;v.tailYaw+=.265f*f;
    a.elbow[0].y-=.197f*q;a.elbow[1].y+=.197f*q;break;
   case Snivy:
    a.headRoll+=.067f*s;v.tailYaw+=.168f*f;a.lift[2]+=.162f*t;break;
   case Rowlet:
    a.headRoll+=.108f*s;a.headPitch+=.076f*(p-t);
    a.elbow[0].y-=.26f*q;a.elbow[1].y+=.26f*q;a.lift[0]+=.19f*t;break;
  }
 }
};
// Local offsets layered on top of the source clips. The little movements
// have separate envelopes; interrupting one never snaps a joint to rest.
struct Mannerisms {
 Damped ears[2],tips[2],tail[7],lift[7],look,perk,halfStep,weight,beg;
 float since=0,side=1;
 int turn=0;
 static float twitch(float t){
  return at(t,0,.061f)-.41f*at(t,.091f,.057f)+.48f*at(t,.187f,.059f);
 }
 void tick(int id,float idle,float dt,float coast){
  if(idle<since&&since>.28f){turn=(turn+1)%7;side=(turn%2?-1.f:1.f);}
  since=idle;
  // Ears finish the braking step. Later the leading ear listens first,
  // the other joins in after a short delay. The next rest changes sides.
  float t=fmod(idle,8.91f);
  float start=2.08f+.057f*((turn*5+id)%6);
  float settle=coast*at(idle,.492f,.091f);
  float notice=at(t,start+.04f,.224f)+.75f*at(t,6.96f,.246f);
  look.to(side*(notice-.19f*at(t,start+.334f,.15f)),29.f,.90f,dt);
  perk.to(.87f*settle+.62f*notice+.75f*at(t,6.54f,.26f),34.f,.84f,dt);
  for(int j=0;j<2;j++){
   bool first=(j==0)==(side>0);
   float ear=twitch(t-start-(first?0:.152f))*(first?1.f:.66f);
   ear+=twitch(t-6.86f-(first?.125f:0))*(first?.55f:.94f);
   ear+=settle*(first?.49f:.72f);
   ears[j].to(ear,62.f,.75f,dt);
   tips[j].to(ears[j].x,39.f,.61f,dt);
  }
  // Propagate a wave from the root to the tip. Body length and segment
  // count govern how long the tip keeps moving after the rump has stopped.
  int count=id==Mew?7:id==Ember||id==Jirachi?6:id==Bulb?0:(id==Emolga||id==Snivy?4:3);
  for(int j=0;j<count;j++){
   float x=t-j*(id==Mew?.044f:.036f);
   float a=x-(start+.724f);
   float sway=at(a,.01f,.373f)*sin(tau*(1.34f*a+.2f));
   sway+=.67f*at(x,7.71f,.358f)*sin(tau*(x-7.55f)*1.48f);
   float release=coast*at(idle-.027f*j,.341f,.142f);
   tail[j].to(side*(sway-.48f*release),36.f,.78f,dt);
   lift[j].to(at(a,.054f,.229f)+release*.79f-.43f*at(a,.312f,.143f)+.59f*at(x,7.73f,.33f),37.f,.81f,dt);
  }
  halfStep.to(side*(at(t,3.239f,.093f)+.83f*at(t,7.336f,.122f)),52.f,.89f,dt);
  beg.to(side*(.87f*settle+.62f*notice+.75f*at(t,6.54f,.26f)),34.f,.84f,dt);
  weight.to(side*(at(t,3.248f,.218f)+.83f*at(t,7.342f,.195f)),39.f,.94f,dt);
 }
 bool active()const{
  // Keep short ear flicks and paw adjustments on the display clock.
  return abs(ears[0].v)+abs(ears[1].v)+abs(tips[0].v)+abs(tips[1].v)>.145f||
         abs(halfStep.v)+abs(tail[0].v)+abs(beg.v)>.33f;
 }
 void apply(View& v,int id,float w)const{
  auto& a=v.detail;
  constexpr float flick[]={.322f,0,.372f,0,.354f,0,0,.41f,.154f,.373f,0,0};
  for(int j=0;j<2;j++){
   a.flick[j]=ears[j].x*w*flick[id];
   a.after[j]=(tips[j].x-.42f*ears[j].x)*w*.22f;
  }
  const float horizontal[]={.208f,.249f,0,.128f,.121f,.116f,0,.194f,.041f,.139f,.132f,.097f};
  const float vertical[]={.179f,.228f,0,.100f,.098f,.102f,0,.153f,.041f,.11f,.095f,.053f};
  for(int j=0;j<7;j++){
   a.curl[j]+=tail[j].x*horizontal[id]*w;
   a.lift[j]+=lift[j].x*vertical[id]*w;
  }
  float attentive=perk.x*w,shift=weight.x*w,step=abs(halfStep.x)*w;
  a.headPitch-=attentive*(id==Turtle?.166f:.09f);
  a.headRoll+=look.x*w*(id==Turtle?.149f:id==Ember?.113f:.075f);
  v.headYaw+=look.x*w*.091f;
  if(stepsOnGround(id)){
   float leg=signf(halfStep.x);
   int j=leg>0?0:1;
   if(onFourFeet(id))j+=2;
   a.toe[j]+=Vec{ .019f*leg,-.024f,.045f}*step;
   a.flex[j]-=.178f*step;
   v.roll-=shift*.033f;a.headRoll+=shift*.018f;
  }
  if(id==Turtle||id==Ember||id==Mew||optional(id))a.paw=w*(beg.x+.66f*halfStep.x);
  if(id==Karp)a.fin=.9f*attentive+.68f*step;
 }
};
}
