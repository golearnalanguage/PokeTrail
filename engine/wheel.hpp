#pragma once
#include "spring.hpp"
namespace trail {
// Distance is in turns. Input reports change the drive, never the angle.
// A running motor can be re-engaged anywhere in its braking curve, including
// while unfolding, without rewinding the pose or restarting a clip.
struct WheelMotion {
 enum class State { Rest, Pull, Coast, Open };
 State state=State::Rest;
 Damped rate,tuck,pressure,opening;
 // A separate light envelope survives a re-engaged scroll, even if
 // the body has unfolded or the motor is turning the other way.
 Damped radiance;
 float glowTime=0;
 float crown()const{
  float breath=sin(pi*max(0.f,glowTime-.42f)/1.64f);
  return smooth(.044f,.974f,radiance.x)*(1-.113f*sq(breath));
 }
 void illuminate(float dt){
  bool lit=state==State::Pull||(state==State::Coast&&interval-elapsed>.209f);
  radiance.to(lit?1.f:0.f,lit?10.95f:10.4f,.999f,dt);
  // A slow pulse independent of the angle, the wheel and the frame rate.
  glowTime+=dt;
  if(glowTime>2.06f)glowTime-=1.64f;
  if(!lit&&radiance.x<.001f&&abs(radiance.v)<.011f){radiance={};glowTime=0;}
 }
 float unfurl=0;
 float age=0,quiet=10,elapsed=0,interval=1,drive=1,impulse=0;
 float start=0,travel=0,entry=0,accel=0,turns=0;
 float bearing=-1,patience=.205f;
 bool active()const{return state!=State::Rest;}
 float fold()const{return sat(tuck.x);}
 float angle()const{return tau*turns;}
 bool turning()const{return active()&&(state!=State::Open||fold()>.81f);}
 void add(float delta,float yaw){
  if(!active()||(state==State::Open&&fold()<.40f)){
   age=turns=0;rate={};pressure={};
   // Keep the sign of the spin continuous across changes in heading.
   // This sets the motor polarity, independently of the animal's yaw.
   bearing=signf(sin(yaw)-.001f);
   patience=.205f;
  }
  if(quiet>.005f&&quiet<.41f&&active())
   patience=clamp(max(quiet*1.17f,patience*.87f),.205f,.335f);
  unfurl=0;drive=signf(delta);quiet=0;state=State::Pull;
  impulse=min(2.2f,impulse+.47f*clamp(abs(delta),.05f,2.f));
 }
 void release(float a,float target){
  float velocity=max(.65f,abs(rate.x));
  float s=signf(rate.x);
  start=turns;entry=rate.x;elapsed=0;
  float remain=1-cycle(s*start);
  if(remain<velocity*.060f)remain+=1;
  interval=clamp(1.29f*remain/max(velocity,.97f*abs(target)),.121f,.419f);
  travel=s*remain;
  accel=clamp(a,-.6f*velocity/interval,.6f*velocity/interval);
  state=State::Coast;
 }
 void coast(float h){
  elapsed+=h;
  float u=sat(elapsed/interval);
  float s=entry*interval,k=accel*sq(interval)*.5f;
  float a=10*travel-6*s-3*k,b=-15*travel+8*s+3*k,c=6*travel-3*s-k;
  turns=start+u*(s+u*(k+u*(a+u*(b+u*c))));
  rate.x=(s+u*(2*k+u*(3*a+u*(4*b+u*5*c))))/interval;
  rate.v=(2*k+u*(6*a+u*(12*b+u*20*c)))/sq(interval);
  if(u>=1){turns=round(start+travel);rate={};state=State::Open;}
 }
 void advance(float dt,int id){
  if(!active()){
   if(id==Jirachi&&radiance.x>0)illuminate(dt);
   return;
  }
  int n=max(1,int(ceil(dt*300.f)));
  float h=dt/n;
  for(int i=0;i<n;i++){
   age+=h;quiet+=h;
   impulse*=exp(-h*8.f);pressure.to(sat(impulse),31,.99f,h);
   if(state==State::Pull){
    constexpr float velocity[]={2.83f,3.21f,2.70f,2.71f,2.68f,2.21f,2.34f,2.39f,2.27f,2.69f,2.51f,2.61f};
    float startTime=id==Turtle?0.f:id==Karp?.010f:id==Mew?.092f:.073f;
    // The turtle draws its limbs inward while already twisting.
    float ratio=smooth(startTime,startTime+(id==Turtle?.025f:.075f),age);
    float target=drive*(velocity[id]+.69f*pressure.x)*ratio;
    float before=rate.x;
    rate.to(target,rate.x*target<0?38.f:57.f,.999f,h);
    turns+=.5f*h*(before+rate.x);
    // Rebase only by full revolutions, so the clock retains subpixel
    // precision on long scrolls and high-resolution trackpads.
    if(abs(turns)>4)turns-=round(turns);
    if(quiet>patience)release(rate.v,target);
   }else if(state==State::Coast)coast(h);
   if(id==Jirachi)illuminate(h);
   bool open=state==State::Open||
             (state==State::Coast&&elapsed>interval-min(.051f,.204f*interval));
   if(!open)tuck.to(1.f,id==Mew?23.6f:(id==Eevee||id==Piplup)?28.f:35.f,.99f,h);
   else{
    // Ease back out along a finite path. The tail has longer to travel.
    // Carry both position and velocity into any renewed scroll input.
    if(unfurl==0)opening=tuck;
    float duration=id==Mew?.264f:id==Turtle?.218f:(id==Eevee||id==Piplup)?.242f:.209f;
    unfurl+=h;
    float u=sat(unfurl/duration),b=1-u;
    float pos=b*b*b*(1+3*u+6*u*u),dpos=-30*sq(u*b);
    float tangent=u*b*b*b*(1+3*u),dtangent=b*b*(1+2*u-15*u*u);
    tuck.x=opening.x*pos+opening.v*duration*tangent;
    tuck.v=opening.x*dpos/duration+opening.v*dtangent;
    if(u>=1){state=State::Rest;tuck={};turns=0;break;}
   }
  }
 }
};
}
