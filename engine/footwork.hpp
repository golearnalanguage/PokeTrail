#pragma once
#include "pursuit.hpp"
#include "rig.hpp"
namespace trail {
// Convert a step on the desktop into ground travel plus a small
// change in the bend of the supporting leg. At a shallow camera pitch
// a depth-only stride barely moves vertically on the screen.
inline Vec footTarget(V step,float yaw,float pitch,bool front,float contact){
 float c=cos(yaw),s=sin(yaw);
 float depth=step.y*1.34f;
 float residual=step.y-depth*sin(pitch);
 float limit=(front?.032f:.055f)*(1-.38f*smooth(.0f,.04f,residual));
 float rise=residual/sqrt(sqrt(1+sq(sq(residual/limit))));
 return Vec{c*step.x-s*depth,-s*step.x-c*depth,-rise*contact};
}
// The pointer never waits for the animal. A short walk and a running
// catch share one approach clock, even if the drag starts mid-stride.
struct Approach{
 V start{},travel{},launch{};
 float phase=1,duration=.26f,amount=0,weight=0,motion=0;
 Damped transfer;
 bool active=false;
 int count=2;
 void startAt(int id,V body,V tip,V velocity,float size,float space,bool drag){
  start=body;
  launch=velocity/sqrt(1+velocity.len2()/sq(size*46.f));
  float depth=id==Ember?.51f:onFourFeet(id)?.26f:.32f;
  float side=id==Ember?.20f:onFourFeet(id)?.44f:.35f;
  travel=(tip-body)/size+V{signf(body.x-tip.x)*side,-depth};
  float span=travel.len();
  amount=smooth(.025f,.52f,span);
  float room=smooth(.02f,.75f,space/size);
  duration=.204f+.062f*sat(span)+.118f*room;
  if(hovering(id))duration*=.91f;
  count=span>.97f?3:2;
  phase=0;active=true;
  motion=drag?1.f:smooth(.55f,2.9f,velocity.len()/size);
  transfer={motion};weight=1-motion;
 }
 float progress()const{return Pursuit::walkTime(phase);}
 float close()const{return smooth(.36f,.81f,phase);}
 void advance(bool holding,bool drag,float dt){
  if(!active)return;
  phase=sat(phase+dt/duration);
  if(drag&&motion<1){
   // When a press turns into a drag mid-step, start with zero blend
   // velocity so neither the body nor its support foot jumps tracks.
   transfer.to(1,43.f,.997f,dt);
   motion=sat(transfer.x);
  }
  weight=holding?1-motion:weight*exp(-dt*36.f);
  if(phase>=1||(!holding&&weight<.0001f)){active=false;weight=0;}
 }
 V stepTo(V anchor,V goal,float contact)const{
  if(!active)return mix(anchor,goal,contact);
  float t=phase*duration;
  V takeoff=start+launch*(t/sqrt(1+sq(t/.058f)));
  // Stay on the chase path until the reaching step. Only then line up
  // the skinned hand with the live marker. Carry in the launch velocity.
  V chase=mix(takeoff,anchor,smooth(0,.38f,phase));
  V reach=mix(chase,goal,smooth(.29f,.985f,phase));
  return mix(reach,mix(takeoff,goal,progress()),weight);
 }
 float step(Articulation& a,int id,float yaw)const{
  if(weight<=0||amount<=0||!stepsOnGround(id))return 0;
  float bar=phase*count,raise=0;
  for(int j=0;j<(onFourFeet(id)?4:2);j++){
   bool front=j>=2;
   int order=(j&1)^int(travel.x<0)^int(front);
   float tick=bar-(front?.066f:0);
   int k=order+2*int(floor((tick-order)*.5f));
   float f=sat(tick-k);
   float lo=k<2?0.f:(k-.5f)/count,hi=k<0?0:k>=count-2?1.f:(k+1.5f)/count;
   float t=mix(Pursuit::walkTime(lo),Pursuit::walkTime(hi),smooth(.046f,.94f,f));
   V d=travel*(t-progress());
   d*=1/sqrt(1+d.len2()/sq(front?.093f:.164f));
   float lift=k<0||k>=count?0:sq(sin(pi*f))*amount;
   float up=front?.055f:.087f;
   a.toe[j]+=(footTarget(d,yaw,.18f,front,1-.55f*lift)+Vec{0,-.016f*lift,up*lift})*weight;
   a.flex[j]-=.204f*weight*lift;
   if(!front)raise+=lift;
  }
  return raise*weight;
 }
};

// The fingers stay on the grab point. The supporting legs keep taking
// steps underneath them, with cadence measured from actual travel.
struct CarrySteps{
 Damped blend,x,y,stride,reach[2];
 float phase=.125f;
 void tick(V velocity,float size,float dt,bool dragging){
  float speed=velocity.len()/size;
  float w=dragging?smooth(.20f,1.38f,speed):0.f;
  blend.to(w,dragging?32.f:28.f,.98f,dt);
  V d=velocity/max(.22f*size,velocity.len());
  x.to(d.x,29.f,.92f,dt);y.to(d.y,29.f,.92f,dt);
  if(!dragging&&blend.x<.001f)return;
  float cadence=1.09f+4.64f*(1-exp(-.213f*speed));
  // Match the velocity of a supporting paw to the ground. At high
  // speeds shorten its contact time instead of stretching the leg.
  stride.to(min(.249f,speed/(tau*cadence)),36.f,.93f,dt);
  phase=cycle(phase+dt*cadence);
  for(int i=0;i<2;i++){
   float r=-cos(tau*(phase+cadence*.017f-(i?.034f:0)))*stride.x;
   float limit=i?.085f:.143f;
   reach[i].to(r/sqrt(sqrt(1+sq(sq(r/limit)))),92.f,.945f,dt);
  }
 }
 float apply(Articulation& a,int id,float yaw,float pitch,float amount)const{
  float w=amount*sat(blend.x);
  if(!stepsOnGround(id)||w<.001f)return 0;
  V forward{x.x,y.x};
  float lift=0;
  for(int j=0;j<(onFourFeet(id)?4:2);j++){
   bool front=j>=2;
   int offset=(j&1)^int(front);
   float t=phase+offset*.5f-(front?.034f:0);
   float h=sq(max(0.f,sin(tau*t)));
   float along=reach[front].x*(offset?-1.f:1.f)*(id==Ember?.91f:1.f);
   Vec target=footTarget(forward*along,yaw,pitch,front,1-h);
   a.toe[j]+=(target+Vec{0,0,h*(front?.055f:.081f)})*w;
   a.flex[j]-=.224f*w*h;
   if(!front)lift+=h;
  }
  return lift*w;
 }
};
// Contact schedule for walking home and the two small braking steps.
struct Footwork{
 struct Foot{
  Damped x,y,z,flex;
  void drive(Vec target,float angle,float dt){
   x.to(target.x,104.f,.96f,dt);y.to(target.y,104.f,.96f,dt);
   z.to(target.z,89.f,.94f,dt);flex.to(angle,82.f,.95f,dt);
  }
 } foot[4];
 Damped support,weight,sway,bob,anticipation;
 float landing=0,lead=1,clock=2;
 static float toeX(int id,int limb,float yaw){
  constexpr float half[]={.127f,.18f,.2f,.165f,0,0,.123f,.122f,0,.133f,.073f,.127f};
  constexpr float depth[]={.026f,-.013f,.242f,.013f,0,0,.03f,.176f,0,.034f,.039f,.014f};
  float u=half[id]*(limb%2?-1.f:1.f),v=limb<2?depth[id]:-.25f;
  return cos(yaw)*u-sin(yaw)*v;
 }
 static float plantedX(const Pursuit& p,int id,int limb,float at){
  return p.plan(id,at).x+toeX(id,limb,p.angleAt(at));
 }
 // Only deliberate travel can initiate a braking pair. The first step
 // finishes on the foot opposite the last high point of the walk cycle.
 void track(const Pursuit& p,int id,float size,float gait,float dt,bool engaged,float tightness){
  if(!stepsOnGround(id))return;
  if(p.stillAge<.001f){
   landing=max(landing*exp(-7.f*dt),smooth(1.15f,6.1f,p.steps)*p.focus);
   lead=sin(tau*gait)>0?1.f:-1.f;clock=0;
  }else if(clock<1.f)clock+=dt;
  if(engaged||clock>.54f)landing=0;
  support.to(p.movingHome?1.f:0.f,p.movingHome?55.f:26.f,.98f,dt);
  float preparing=smooth(.52f,.73f,p.stillAge)*p.attention;
  anticipation.to(max(p.plant,.86f*preparing),42.f,.98f,dt);
  float ground=0,shift=0,pass=0;
  // Match the support phase to the lag of the actual body spring, even
  // with the follow speed slider at either end.
  float delay=Pursuit::stepDelay(tightness);
  float u=p.movingHome?(p.parkTime-delay)/p.parkDuration:0.f;
  int steps=p.parkSteps;
  float bar=u*steps;
  int first=p.landing.x>p.stance.x?0:1;
  for(int j=0;j<(onFourFeet(id)?4:2);++j){
   Vec ds{};float tilt=0;
   float s=(j%2?-1.f:1.f);
   bool front=j>=2;
   if(p.movingHome&&p.stepAmount>.005f){
    // The supporting leg aims at a fixed patch until its mate lands.
    // Diagonal pairs move together on Bulbasaur.
    int off=(j%2)^first^int(front);
    float a=bar-(front?.107f:0);
    int k=off+2*int(floor((a-off)*.5f));
    float f=sat(a-k),phase=smooth(.034f,.948f,f);
    float lo=k<2?0.f:(k-.5f)/steps,hi=k<0?0:k>=steps-2?1.f:(k+1.5f)/steps;
    float goal=mix(plantedX(p,id,j,lo),plantedX(p,id,j,hi),phase);
    float contact=(p.feet.x-p.origin.x)/size+toeX(id,j,p.yaw.a);
    float dx=goal-contact,limit=front?.079f:(onFourFeet(id)?.140f:.152f);
    float r=sq(sq(dx/limit));
    dx=dx/sqrt(sqrt(sqrt(1+r*r)));
    float envelope=smooth(.008f,.29f,p.stepAmount)*(1-smooth(.975f,1.185f,u));
    float lift=k<0||k>=steps?0:sq(sin(pi*f))*p.stepAmount;
    float height=front?.042f:onFourFeet(id)?.069f:.077f;
    height+=p.gripFloor*(front?.008f:.016f);
    float raise=lift*height;
    float toe=lift*cos(pi*f);
    tilt=lift*(-.174f+.219f*cos(pi*f));
    float yaw=p.yaw.a;
    float dy=0;
    if(p.gripFloor>0||abs(p.arrivalLift-p.departureLift)>.001f){
     // The planted paw accounts for both the ground path and the
     // ascending screen projection, on the same clock as the hip.
     float line=mix(p.plan(id,lo).y,p.plan(id,hi).y,phase);
     float liftAtStep=mix(p.stepLift(lo),p.stepLift(hi),phase);
     float dy0=line-(p.feet.y-p.origin.y)/size+(p.elevation()-liftAtStep)*(1-ease(p.gripFloor));
     dy=dy0/sqrt(sqrt(1+sq(sq(dy0/(front?.073f:.110f)))));
    }
    ds=footTarget({dx,dy},yaw,.16f+.14f*p.cam,front,1-.63f*lift);
    ds=(ds+Vec{.012f*lift*s,-.025f*lift,raise})*envelope;
    if(!front){
     ground+=lift;shift-=s*lift;pass+=s*toe;
    }
   }else if(landing>.001f){
    float f=sat((clock-(lead*s*(front?-1.f:1.f)>0?.102f:.257f)-(front?.021f:0))/.199f);
    float lift=landing*sq(sin(pi*f));
    float power=lift*(front?.56f:1.f);
    ds={.018f*power*s,-.038f*power,.057f*power};
    tilt=-.195f*power;
    if(!front){ground+=lift*.64f;shift-=s*lift*.6f;pass+=s*lift*.74f;}
   }
   foot[j].drive(ds,tilt,dt);
  }
  bob.to(ground,69.f,.92f,dt);sway.to(shift,55.f,.95f,dt);weight.to(pass,58.f,.9f,dt);
 }
 float walking()const{return sat(support.x);}
 void apply(Articulation& a,float strength)const{
  for(int i=0;i<4;i++){
   const auto& f=foot[i];
   a.toe[i]=Vec{f.x.x,f.y.x,f.z.x}*strength;a.flex[i]=f.flex.x*strength;
  }
  a.step=anticipation.x*strength;
  a.beat=weight.x*strength;
 }
};
}
