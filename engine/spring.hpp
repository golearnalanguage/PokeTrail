#pragma once
#include "core.hpp"
namespace trail {
// Position and velocity for a closed-form damped oscillator. Frequency is in rad/s.
struct Damped {
 float x=0,v=0;
 void to(float target,float frequency,float damping,float dt) {
  float h=frequency*dt,z=clamp(damping,.01f,.9998f),b=sqrt(1-z*z);
  float c=cos(h*b),s=sin(h*b)/b,k=exp(-z*h),p=x-target;
  x=target+k*((c+z*s)*p+s*v/frequency);
  v=k*(-frequency*s*p+(c-z*s)*v);
 }
 // Integrate a linearly moving goal for a whole display interval.
 // x is displacement relative to the goal and v is absolute velocity.
 // Integrating the ramp avoids refresh-dependent lag or stair steps.
 void track(float ds,float dt,float frequency,float damping){
  float speed=ds/dt;
  v-=speed;
  to(-2*damping*speed/frequency,frequency,damping,dt);
  v+=speed;
 }
};
struct Chase{
 Damped x,y;
 // Keep the state in the same space as the visible support. Compressing
 // the lag *after* integration put a fraction of each raw mouse report
 // straight back into the motion. Increase the restoring force gradually
 // with distance instead, evaluated halfway along this integration step.
 V sample(V dp,float dt,float speed,float size,float space=0.f){
  float base=mix(19.f,57.f,speed),limit=size*mix(2.23f,1.08f,speed);
  V midpoint=V{x.x,y.x}-dp*.5f;
  if(space>0){
   // Opening the resting gap also gives a sustained stroke more travel.
   // Use the spring's actual deflection so a tiny adjustment still feels
   // immediate. No new state to drop on a reversal or a missed report.
   float d2=midpoint.len2();
   float stretch=1.f+space/(.84f*size+.60f*space)*(1-.67f*speed)*d2/(d2+sq(.39f*size));
   base/=stretch;
   limit*=stretch;
  }
  float r2=midpoint.len2()/sq(limit);
  float gain=.41f*sq(r2)*base;
  float w=base+gain/sqrt(1+sq(gain/(88.f-base)));
  if(space>0){
   // On a hard stop the stored velocity can carry the body past the
   // marker. Recover the braking force before the remaining travel
   // drops below a single stride. Tangential speed is a turn, not a stop.
   float rate=-V{x.v,y.v}.dot(midpoint)/(midpoint.len2()+sq(.20f*size));
   float faster=max(0.f,min(88.f,rate)-w);
   w+=faster*smooth(0.f,.27f*w,faster)*smooth(0.f,12.f,space);
  }
  x.track(dp.x,dt,w,.905f);y.track(dp.y,dt,w,.905f);
  return {x.x,y.x};
 }
};
}
