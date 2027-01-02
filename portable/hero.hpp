#pragma once
#include "runtime.hpp"
namespace trail {
struct Showcase {
 Paint canvas;Body body;Mannerisms life;IdleGestures gestures;VineAttack attack;
 int id=-1;
 float time=0,hop=2,hold=0,kickTime=3,second=3;
 float doubleTime=.42f;
 bool effects=true;
 Damped yaw,look,raise;
 WheelMotion rotation;
 void show(int i,float size,float dt,float x,float y,int state){
  if(i!=id){id=i;time=.2f;hop=2;hold=0;life={};yaw={};look={};raise={};
    rotation={};gestures.restart();attack={};kickTime=second=3;
  }
  dt=clamp(dt,0.f,.105f);time+=dt;hop+=dt;
  kickTime=min(3.f,kickTime+dt);
  if(i==Snivy&&(state&16)){
   attack.trigger(false,true);kickTime=3;
  }else if(state&1){
    if(i==Snivy){
     bool paired=kickTime<doubleTime;
     attack.trigger(paired);kickTime=paired?3.f:0.f;
    }else if(i==Mew&&kickTime<doubleTime&&second>=3)second=max(.258f,kickTime+.006f);
    else {hop=0;kickTime=0;second=3;}
  }
  hold=(state&2)?hold+dt:0;
  bool fish=i==Karp;
  const auto& m=model(i);
  yaw.to(clamp(x,-1.f,1.f),11,.91f,dt);
  look.to(clamp(y,-1.f,1.f),14,.86f,dt);
  raise.to(smooth(0,.14f,hold),31,.96f,dt);
  if(i==Snivy){
   if(state&2)kickTime=3.f;
   attack.tick(dt,(state&14)!=0,rotation.turning());
  }
  gestures.tick(i,fmod(time,IdleGestures::period),dt,
                !state&&hop>.56f&&!attack.active()&&!rotation.active()&&raise.x<.02f,true);
  life.tick(i,time,dt,0);
  float jump=sq(sin(pi*sat(hop/.52f)));
  float act=raise.x;
  Pose q;m.sample(q,0,cycle(time/max(.75f,m.clip(0).duration)));
  gestures.prepare(m,q,true);
  float blink=cycle((time+.45f)/3.67f);
  float intensity=max(gestures.blink(i),smooth(.0f,.015f,blink)*(1-smooth(.023f,.043f,blink)));
  if(i==Mew)m.sample(q,30,cycle(time*.55f),.245f+.057f*sin(time*1.41f));
  if(!fish&&intensity>.0001f)m.sample(q,281,.35f,intensity,2);
  if(i==Pika||i==Turtle||i==Bulb)m.sample(q,550,i==Turtle?.45f:.65f,.73f+.06f*sin(time*3.25f),3);
  float play=cycle(time/IdleGestures::period);
  if(!fish&&gestures.pick(i,1)==IdleGestures::Glance&&play>.36f&&play<.59f){
   float f=(play-.36f)/.23f;
   m.sample(q,560,f,smooth(0,.16f,f)*(1-smooth(.74f,.99f,f))*(i==Mew?.18f:.67f)*(1-act));
  }
  if(i==Mew){
    for(int foot=0;foot<2;foot++){
      float u=(kickTime-(foot?second:0.f))/.253f;
      if(u<=0||u>=1)continue;
      float k=smooth(.033f,.369f,u)*(1-smooth(.47f,.985f,u));
      const auto& target=forms(i).kick[foot];
      for(int j=20;j<35;j++)q[j]=mix(q[j],target[j],k);
    }
    jump*=.29f;
  }else if(!fish&&jump>0){
   constexpr float weight[]={.64f,.255f,.38f,.54f,0,0,.105f,.54f,.23f,.30f,.49f,.202f};
   m.sample(q,550,sat(hop/.52f),weight[i]*jump);
  }
  const float angle[]={-30,-28,-25,-32,-17,-52,-23,-33,-18,-23,-35,-19};
  View v;
  v.yaw=(angle[i]+3.4f*sin(time*1.24f)+24*yaw.x)*rad;
  v.pitch=(i==Mew?.027f:.080f)+.014f*cos(time)+.045f*look.x;
  v.fire=time;v.rim=max(2.f,size*.021f);
  v.roll=(i==Mew?.045f*cos(time*2):.0f)+.065f*jump+.03f*act;
  if(fish){fishView(v);v.yaw=-1.04f+.105f*sin(time*1.76f)+.52f*yaw.x;v.roll=.055f*sin(time*3.2f)+jump*.21f;}
  life.apply(v,i,.69f);
  v.headYaw+=yaw.x*.185f;
  v.detail.headPitch-=look.x*.164f+.115f*jump;
  if(optional(i)){
   if(i==Eevee)v.tailYaw+=.205f*sin(time*4.8f);
   if(i==Jirachi)for(int j=0;j<6;j++)v.detail.lift[j]+=.034f*sin(time*2.61f-j*.384f);
   if(i==Rowlet)v.headYaw+=.36f*sin(time*1.28f)*(1-act);
   if(i==Snivy){v.tailYaw+=.161f*sin(time*2.79f);v.snare=act;}
   if(i==Emolga)v.eyeClosure=intensity;
   if(act>.0001f){
    auto& grasp=forms(i).grasp;
    for(int j=0;j<m.nb;j++)q[j]=mix(q[j],mix(grasp[0][j],grasp[1][j],smooth(.1f,.92f,act)),act);
   }
  }
  if(effects&&(i==Pika||i==Emolga)){v.charge=act;v.chargeAge=hold+.14f;}
  if(i==Snivy)attack.apply(v,1-rotation.fold());
  if(i==Bulb){v.vines=act;v.snare=act;}
  if(i==Ember)v.detail.paw+=act;
  float center=0;
  // Drive the same bone poses and acceleration as the little cursor.
  if(state&12)rotation.add((state&4)?1.f:-1.f,v.yaw);
  rotation.advance(dt,i);
  if(i==Jirachi&&effects)v.crownLight=rotation.crown();
  float lift=gestures.apply(v,i,effects,gestures.previewWeight(i,.76f)*(1-rotation.fold()));
  if(i==Emolga)lift+=gestures.glidePreview(m,q,(1-act)*(1-rotation.fold()));
  if(rotation.active()){
    float fold=rotation.fold(),phase=rotation.angle();
    if(i==Pika||i==Ember||i==Mew)v.yaw=mix(v.yaw,-1.26f,fold);
    if(i==Eevee||i==Piplup){
      // The large preview has no pursuit path. Use the same smoothed
      // pointer input as its head turn, with room to show either flank.
      v.yaw=mix(v.yaw,-.28f+1.52f*yaw.x,fold);
      v.pitch+=.24f*fold*look.x;
    }
    rollPose(i,q,v,fold,phase,rotation.bearing);
    v.charge*=1-fold;
    constexpr float offset[]={.15f,-.109f,-.009f,-.006f,.024f,.10f,0,0,0,0,0,0};
    center=fold*offset[i];v.zoom*=1.f-.11f*fold;
  }
  body.render(i,q,v,size);
  V p{center*size,size*((hovering(i)?.037f*(sin(time*2.42f)-.9f):.0f)-.082f*jump+.015f*act-lift*.7f)};
  // Keep the projection inside the same headroom on the web and in the Mac panel.
  // A soft knee preserves vertical velocity as a jump nears the upper edge.
  const auto bounds=(i==Jirachi||i==Emolga||(i==Snivy&&attack.active()))?
      R{p.x+body.fitBox.left,p.y+body.fitBox.top,p.x+body.fitBox.right,p.y+body.fitBox.bottom}:body.at(p);
  auto excess=[&](float d,float limit){
    float slack=size*.062f,over=max(.0f,d-size*limit+slack);
    return (over*over)/(over+slack);
  };
  p.y+=excess(-bounds.top,.609f)-excess(bounds.bottom,.660f);
  canvas.begin();
  idleAccents(canvas,body,v,p,size,i,false,true);
  body.draw(canvas,p);
  idleAccents(canvas,body,v,p,size,i,true,true);
  if((i==Pika||i==Emolga)&&v.charge>.001f)cheekArcs(canvas,body,v,p,size*(i==Emolga?.69f:1.f));
 }
};
}
