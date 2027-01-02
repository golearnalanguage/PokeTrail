#pragma once
#include "forms.hpp"
#include "wheel.hpp"
#include "render.hpp"
namespace trail {
inline void fishView(View& v,float strength=1){
 v.pitch=.601f+.031f*strength;
 v.pivot={0,.079f,-.155f};v.zoom=1.13f;
}
inline void rollPose(int id,Pose& pose,View& v,float fold,float angle,float side){
 float a=sat(fold),still=1-a;
 auto& m=model(id);
 if(id==Karp){
  // A flop goes over the long axis of the fish, not around the cursor.
  v.flip=angle;v.pitch+=.16f*a;v.roll*=1-.77f*a;
  return;
 }
 auto& q=forms(id).ball;
 if(id==Bulb){
  float pulse=.5f-.5f*cos(angle);
  m.sample(pose,550,.353f+.039f*pulse,.70f*a);
  v.pitch=mix(v.pitch,.42f+.067f*pulse,a);
  v.yaw+=angle;v.roll=mix(v.roll,.051f*sin(angle),a);
  v.stretch=mix(v.stretch,-.066f+.04f*pulse,a);
  v.vines*=still;
 }else{
  for(int i=0;i<m.nb;i++)pose[i]=mix(pose[i],q[i],a);
  // A little slack is taken up before the long tail reaches the head.
  if(id==Mew)pose[35].scale=pose[35].scale*(1-.326f*sq(sin(pi*a)));
  v.stretch*=still;v.roll*=still;
  if(id==Turtle){
   v.detail.withdraw=a;
   v.pivot={0,-.021f*a,-.042f*a};
   v.tumble=1.13f*a;v.yaw+=angle;
   v.pitch=mix(v.pitch,.635f+.046f*sin(angle),a);
   v.zoom+=.20f*a;
  }else if(optional(id)){
   // Match the spin axis to each silhouette. A glider banks around its
   // flight path. The star pirouettes vertically, with trailing ribbons.
   // The others rotate through a tucked posture about the centre of mass.
   if(id==Jirachi){
    v.yaw+=angle;v.pitch=mix(v.pitch,.342f,a);
    v.roll+=.103f*a*sin(angle);v.zoom+=.084f*a;
   }else if(id==Snivy){
    v.yaw+=angle;v.pitch=mix(v.pitch,.393f,a);
    v.roll+=a*.087f*sin(angle);v.zoom+=.063f*a;
    v.pivot={.035f*a,0,0};
   }else if(id==Emolga){
    v.flip=angle*side;v.pitch=mix(v.pitch,.157f,a);
    v.roll+=a*.068f*sin(angle);v.zoom-=.12f*a;
   }else if(id==Rowlet){
    v.yaw+=angle;
    v.pitch=mix(v.pitch,.292f,a);
    v.pivot={.001f*a,-.001f*a,.002f*a};
    v.zoom+=a*.035f;
   }else{
    // Tumble in the animal's moving local frame. The wheel controls
    // phase only; yaw and elevation continue to follow the pointer.
    v.pivot=(id==Piplup?Vec{0,-.030f,-.009f}:Vec{0,-.039f,-.012f})*a;
    v.tumble=side*angle;v.pitch=mix(v.pitch,.165f,.28f*a);
    v.zoom+=a*(id==Eevee?.20f:.14f);
    float soften=smooth(.35f,.98f,a);
    if(id==Eevee)v.rounded={.105f,.064f,.605f*soften};
    else v.rounded={.108f,.068f,.48f*soften};
   }
   v.vines*=still;v.snare*=still;
  }else{
   Vec focus=id==Pika?Vec{0,-.041f,-.051f}:id==Ember?Vec{0,-.056f,-.028f}:Vec{0,-.064f,.034f};
   v.pivot=focus*a;
   v.tumble=angle*side;
   v.pitch=mix(v.pitch,.172f,a);
   v.zoom+=a*(id==Mew?.109f:-.081f);
  }
 }
 v.headYaw*=still;v.tailYaw*=still;v.tailLift*=still;
 auto& d=v.detail;
 d.bud=d.bud*still;
 d.headPitch*=still;d.headRoll*=still;d.hips*=still;
 d.earPitch*=still;d.earTilt*=still;d.earEnd*=still;d.earBend*=still;
 for(int i=0;i<2;i++){
  d.arm[i]=d.arm[i]*still;d.elbow[i]=d.elbow[i]*still;
  d.flick[i]*=still;d.after[i]*=still;
  if(id==Rowlet){
   // A wing adjusts to the turn before its feather tips. No banking
   // of the axis, even while the direction of the wheel is reversing.
   float s=i?-1.f:1.f;
   d.arm[i].y-=s*.109f*a*sin(angle);
   d.elbow[i].y-=s*.144f*a*sin(angle-.60f);
  }
 }
 for(int i=0;i<7;i++){d.curl[i]*=still;d.lift[i]*=still;}
}
}
