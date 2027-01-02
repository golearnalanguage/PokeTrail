#pragma once
#include "pursuit.hpp"
#include "scroll.hpp"
#include "ink.hpp"
#include "footwork.hpp"
#include "breath.hpp"
#include "dizzy.hpp"
#include "wait.hpp"
#include "vine_attack.hpp"
#include "idle.hpp"
namespace trail {
enum class Event{ Down,Up,Right,RightUp,Middle,MiddleUp,Wheel };
enum class Act{ None,Press,Happy,Look,Dizzy,Drop,Jump,Glance,Wake };
struct Gesture{
 Act type=Act::None;float age=10,duration=1,direction=1;
 float phase()const{return sat(age/duration);}
};
struct Mark {V p;float age=0,scale=1;int type=0;float visibility=1;};
struct Animation{
 Pose pose{},prior{},last{},stage{},published{};float change=0,fade=.064f;bool initial=false;
 void cut(float duration){
  if(initial){prior=published;change=duration;fade=duration;}
 }
 void resolve(float dt,int nb,bool reactive,float sprint){
  if(initial&&change>0){
   change=max(0.f,change-dt);
   float w=ease(1-change/fade);
   for(int i=0;i<nb;++i)pose[i]=mix(prior[i],pose[i],w);
  }
  if(!initial){
   published=stage=last=pose;
   initial=true;return;
  }
  if(dt<=0){pose=published;return;}
  // Smooth *local* animation keys, leaving the root tracker and cursor
  // independent. Integrate the ramp to stay consistent on 60/144/240 Hz.
  int steps=max(1,int(ceil(dt*220)));
  float k=1-exp(-dt*(reactive?58.f:90.f-27.f*sat(sprint))/steps);
  for(int i=0;i<nb;i++){
   for(int n=1;n<=steps;n++){
    Joint raw=n==steps?pose[i]:mix(last[i],pose[i],float(n)/steps);
    stage[i]=mix(stage[i],raw,k);
    published[i]=mix(published[i],stage[i],k);
   }
   last[i]=pose[i];pose[i]=published[i];
  }
 }
};
// Rowlet's walk and flight clips do not put the centre of its round
// body at the same height. Track the centre in the posed mesh, not
// the tip of the beak or the extremum of a flapping wing.
struct RowletContact{
 float entry=0,lift=.314f,flight=0;
 Damped vertical;
 static float torso(const Mat* skin,const Projection& camera,const View& view){
  return camera.apply(skin[4].point({0,.162f,0}),view).y/themes[Rowlet].unit;
 }
 void begin(const Pose& pose,const View& view,const Pursuit& path,V anchor,V marker,float size,float run){
  Mat skin[maxBones];
  model(Rowlet).skin(pose,skin,view.headYaw,view.tailYaw,view.tailLift,view.detail);
  entry=anchor.y+size*torso(skin,Projection(view,Rowlet),view);
  // One height for the entire stroke. Turning through the front,
  // reversing or slowing down must not select a new altitude.
  float moving=path.focus*smooth(.23f,1.05f,abs(path.moveVelocity.x)/size);
  lift=mix(.314f,clamp((marker.y-entry)/size,.231f,.423f),moving);
  vertical={smooth(.10f,1.25f,abs(path.moveVelocity.y)/size)};
  flight=run;
 }
};
struct Pet{
 RowletContact owl;
 Settings cfg;R screen=rect(-1e5f,-1e5f,2e5f,2e5f);
 V tip,velocity,trail,previousDown,pressedAt,anchor,placed,aim{1,-1};
 Pursuit path;Damped side{1},turn{-1},bank;
 static constexpr float bulbFollow=128.f;
 Damped holdLagX,holdLagY,gripWeight,grabX,grabY,paceBlend,runBlend,beat,extension,gazePitch,sideCarry,tipCarry;
 // One simulation clock. Distal joints inherit a delayed
 // copy of their parent's motion so they can finish after the torso.
 WheelMotion wheel;Letter letter;Footwork feet;Approach approach;CarrySteps carrying;Mannerisms life;FireBreath breath;Dizzy dizzy;Waiting waiting;
 Damped recoil,freeBlend{1},sprint,tap,hoverLift,busyBlend,actionHeight,actionRoll,actionStretch,actionNear,flop;
 Heading rollFacing;
 Damped flex[7],pitchWave[7],earBase,earTip,earRoll,earTipRoll;
 bool gripping=false;
 float kickTime=4,secondKick=4;
 VineAttack attack;
 IdleGestures gestures;EmolgaFlight glide;SeatedStart riseStep;
 FollowThrough response;
 float held=0,rightAge=0,midAge=0,previousAge=10,dblTime=.42f;
 bool down=false,rightDown=false,middleDown=false,dragging=false,previousLink=false,isBusy=false;
 float time=0,idle=0,sinceGlance=6,linkAmount=0,opacity=1,speed=0,pace=0,fast=0;
 Reading reading;
 float linkAge=0;
 Damped whip,brace,corner,edgeTilt,edgeBank,shoulderView;
 float gait=0,fly=.32f,press=0,haul=0,hang=0,nap=0;
 float fishFloor=0;
 float bounceAge=5,lastReverse=5,travel=0,reversed=0,stopTime=1;
 Damped spacing;
 float clickAge=5,hoverAge=9,currentSize=DefaultSize;
 V lastDirection{1,0};int id=-1;bool initial=false;
 Gesture anim;Animation rig;View view;Body body;std::deque<Mark> sparks;
 void begin(Act a,float duration,float sign=1,float fade=.07f){
  rig.cut(fade);anim={a,0,duration,sign};
 }
 void rebase(V p,bool button=false){
  auto rect=screen;auto settings=cfg;float dbl=dblTime;
  uint32_t dice=dizzy.turns.dice;
  auto rotation=gestures.classicNext;
  Body memory=move(body);*this=Pet{};body=move(memory);
  gestures.classicNext=rotation;
  dizzy.turns.dice=dice;
  screen=rect;cfg=settings;dblTime=dbl;
  id=cfg.theme;currentSize=float(cfg.size);
  initial=true;tip=previousDown=pressedAt=p;down=button;
  constexpr float stepOff[]={.235f,.805f,.88f,.813f,.18f,.07f,.12f,.68f,.221f,.712f,.761f,.28f};
  gait=stepOff[id];beat.x=id==Mew?.6f:.36f;
  spacing.x=float(clamp(cfg.distance,0,MaxDistance));
  V reach=Pursuit::restingRay(id,{1,-1})*spacing.x;
  aim.x=side.x=p.x>screen.right-currentSize*1.10f-reach.x?-1.f:1.f;
  aim.y=p.y<screen.top+currentSize*1.19f-reach.y?1.f:-1.f;
  dizzy.target=p;path.reset(id,aim,p,currentSize,spacing.x);turn.x=sin(path.yaw.a);time=.15f;compose(0);
 }
 void reset(V p){rebase(p);}
 void wake(){
  if(nap>.12f&&!gestures.perched()){
   rig.cut(.105f);
   if(nap>.96f)begin(Act::Wake,optional(id)?.72f:.5f,1,optional(id)?.094f:.058f);
  }
  nap=0;
  if(anim.type==Act::Glance){rig.cut(.118f);anim={};}
  idle=0;
 }
 void dotEffect(int kind,float weight,V point){
  if(!cfg.effects)return;
  while(sparks.size()>=3)sparks.pop_front();
  sparks.push_back({point,0,weight,kind});
 }
 // Button down reserves a possible tap. Only a completed short press
 // enters the double-tap history or emits an attack, impulse or spark.
 static constexpr float holdThreshold=.175f,dragSlop=5.f;
 bool holding=false;
 float dropPower=1;
 V priorAnchor{},anchorSpeed{},anchorAccel{},releaseAt{},releaseSpeed{},releaseAccel{};
 float sampleTime=0;
 float releaseTime=1,brakeTime=.055f,latchAge=0,edgeOpening=0;
 V visibleCorrection;
 bool hasSpeed=false;
 void tapAtRelease(){
  bool dbl=previousAge-held<dblTime&&(pressedAt-previousDown).len2()<sq(13.f);
  clickAge=0;previousAge=dbl?10.f:held;previousDown=pressedAt;
  // A double click appends one kick. The stroke already in flight never
  // rewinds, and a single click never waits for a double-click timer.
  if(id==Snivy){
   float duration=attack.trigger(dbl,false,pressedAt);
   anim={dbl?Act::Happy:Act::Press,0,duration,1};
  }else if(id==Mew){
   if(dbl){
    secondKick=max(.263f,kickTime+.006f);
    anim={Act::Happy,0,secondKick-kickTime+.296f,1};
   }else{
    kickTime=0;secondKick=4;
    begin(Act::Press,.33f,1,.038f);
   }
  }else if(dbl)begin(Act::Happy,.625f,1,.068f);
  else begin(Act::Press,id==Karp?.45f:.37f,1,.047f);
  if(id!=Snivy)response.impulse(dbl?1.08f:.81f,dbl?-1.f:1.f);
  dotEffect(dbl?1:0,dbl?1.15f:1.f,pressedAt);
 }
 void event(Event e,float amount=0){eventAt(e,amount,tip);}
 // A raw button report can precede the current display sample. Keep
 // contact effects at its location without rewinding the moving root.
 void eventAt(Event e,float amount,V point){
  if(!initial)return;wake();dizzy.interrupt();
  switch(e){
   case Event::Down:{
    if(down)break;
    down=true;held=0;dragging=holding=false;pressedAt=point;
    break;
   }
   case Event::Up:
    if(!down)break;
    // Short drags can start and end between two animation frames.
    if(!holding&&held<holdThreshold&&(point-pressedAt).len2()<=sq(dragSlop))tapAtRelease();
    else{
     previousAge=10;
     if(hang>.18f||approach.active||gripWeight.x>.025f){
      dropPower=smooth(.18f,.84f,hang);
      if(wheel.fold()<.995f){
       // Once let go, the departing hand has its own velocity. Continuing
       // to read the live hotspot here yanks it on the next mouse turn.
       releaseAt=anchor;releaseTime=0;
       if(optional(id)){
        float distance=min(min(tip.x-screen.left,screen.right-tip.x),min(tip.y-screen.top,screen.bottom-tip.y));
        edgeOpening=(1-smooth(.02f,1.04f,distance/currentSize))*smooth(.20f,.9f,hang);
       }
       releaseAccel=anchorAccel;
       releaseSpeed=anchorSpeed+releaseAccel*(.5f*min(.017f,sampleTime));
       // Brake to a single new footprint. A fast drag must not
       // send the pet coasting past the target by a whole body length.
       brakeTime=dizzy.separated?.055f:clamp(.165f*currentSize/max(1.f,releaseSpeed.len()),.012f,.024f);
       if(!dizzy.separated&&!wheel.active()){
        V plant=releaseAt+releaseSpeed*brakeTime;
        if(edgeOpening>0)plant+=visibleCorrection*edgeOpening;
        if(id==Eevee||id==Rowlet||id==Snivy){
         // Reserve the footprint of the opening pose before the first
         // step. An ear, leaf or wing briefly unfolding must not push the
         // body off the boundary and then drag it back toward the corner.
         float margin=currentSize*(id==Rowlet?.584f:id==Eevee?.515f:.462f)+2.f;
         if(width(screen)>2*margin)plant.x=clamp(plant.x,screen.left+margin,screen.right-margin);
         if(height(screen)>2*margin)plant.y=clamp(plant.y,screen.top+margin,screen.bottom-margin);
        }
        path.release(id,plant,tip,currentSize,aim);
       }
      }
      response.impulse(-.67f*dropPower,signf(turn.x));
      begin(Act::Drop,.315f,1,.075f);
      if(dropPower>.5f)dotEffect(0,.75f*dropPower,point);
     }
    }
    down=holding=dragging=false;break;
   case Event::Right:
    rightDown=true;rightAge=0;
    if(id==Snivy){
     previousAge=10;anim={Act::Look,0,attack.trigger(false,true,point),1};
    }else {begin(Act::Look,.54f);response.impulse(.939f,-1.f);}
    dotEffect(2,.85f,point);break;
   case Event::RightUp:rightDown=false;break;
   case Event::Middle:
    middleDown=true;midAge=0;begin(Act::Jump,.59f);
    dotEffect(1,1.f,point);break;
   case Event::MiddleUp:middleDown=false;break;
   case Event::Wheel:
    if(id==Snivy)attack.cancel();
    wheel.add(amount,path.yaw.a+rollFacing.a);break;
  }
  compose(0);
 }
 // Pointer contact moves the pose a little closer; it never relocates the
 // fixed ground point. Idle stance and chase share this same projection.
 V footprint(float size,float stepNear=0,float carry=0)const{
  // The interaction cursor has no influence on the world-space pivot.
  V f=path.offset()*currentSize;
  // Reduce reach smoothly as the marker passes through the chest.
  // A hard cap on the reach produces a hitch when grabbing mid-turn.
  float d=size*stepNear;
  if(abs(d)>.0001f)f*=1-d/sqrt(f.len2()+sq(d/.35f)+sq(size*.135f));
  return f;
 }
 void steer(V delta,float dt){
  float size=currentSize;auto& species=themes[id];
  bool engaged=wheel.active()||down||middleDown||rightDown;
  if(delta.len2()>.000001f)wake();
  dizzy.advance(path,tip,delta,size,dt,engaged,id);
  delta=dizzy.track(tip,delta,size,dt);
  const V goal=dizzy.target;
  const float dist=delta.len();
  if(dist>.001f){
   stopTime=0;
   V motion=delta/dist;float dot=lastDirection.dot(motion);
   if(dot<-.61f&&travel>max(24.f,size*.52f)&&dist/dt>245){
    if(lastReverse<.265f)reversed+=1;else reversed=1;
    travel=0;lastReverse=0;lastDirection=motion;
    if(reversed>=3&&bounceAge>2.55f&&!down&&!rightDown&&!dizzy.separated){
     begin(Act::Dizzy,1.18f);bounceAge=0;reversed=0;
    }
   }else if(dot<-.4f&&dist>2.8f){lastDirection=motion;travel=0;}
   else lastDirection=mix(lastDirection,motion,sat(dist/15)).unit();
   travel=min(125.f,travel+dist);
  }else stopTime+=dt;
  // Reserve a parking place. Use hysteresis near the two edges so tiny
  // corrections to the mouse don't make the resting character swap sides.
  spacing.to(holding?0.f:float(clamp(cfg.distance,0,MaxDistance)),holding?20.f:16.f,1.f,dt);
  V reach=Pursuit::restingRay(id,{1,-1})*spacing.x;
  float need=min(size*(dragging?1.36f:1.10f)+reach.x,width(screen)*.42f);
  if(goal.x>screen.right-need)aim.x=-1;
  else if(goal.x<screen.right-need-.14f*size||goal.x<screen.left+need)aim.x=1;
  float above=min(size*1.19f-reach.y,height(screen)*.50f);
  if(goal.y<screen.top+above)aim.y=1;
  else if(goal.y>screen.top+above+size*.17f||goal.y>screen.bottom-size*1.04f)aim.y=-1;
  // Do not launch the side-step underneath an ongoing wheel stroke.
  if(dizzy.active()&&anim.type==Act::Dizzy){rig.cut(.08f);anim={};}
  engaged=engaged||dizzy.separated;
  if(engaged&&!path.movingHome)path.stillAge=min(path.stillAge,.274f);
  V drive=goal,strideDelta=delta;
  if(id==Eevee){
   float seat=gestures.perched()&&!gestures.cancelling?gestures.seated():0;
   bool starting=!riseStep.active()&&seat>.5f;
   drive=riseStep.guide(goal,strideDelta,size,dt,seat,path.yaw.a,path.feet,engaged);
   // The stride clock was running invisibly while seated. Set the
   // supporting pair before it becomes visible, never during a stride.
   if(starting&&riseStep.active()&&pace<.01f)gait=riseStep.fore==2?.979f:.479f;
  }
  path.update(id,aim,drive,strideDelta,size,dt,cfg.strength(),holding,dizzy.lock,dizzy.heading,
              dizzy.center,dizzy.support,dizzy.carry,spacing.x);
  path.shift+=(drive-goal)/size; // keep the projection relative to the live hotspot
  dizzy.coastHeading(path.yaw);
  float gripFrequency=id==Bulb||id==Snivy?bulbFollow:148.f;
  holdLagX.track(delta.x,dt,gripFrequency,.94f);
  holdLagY.track(delta.y,dt,gripFrequency,.94f);
  feet.track(path,id,size,gait,dt,engaged,cfg.strength());
  trail=path.lag;
  velocity=path.worldVelocity;
  side.x=clamp(path.offset().x*2,-1.f,1.f);
  turn.x=sin(path.yaw.a);
  // The body responds to actual travel. A head turn alone cannot start
  // a sprint or unfold the whole flying pose.
  float pivot=smooth(1.2f,8.0f,abs(path.yaw.v))*path.cam;
  float groundSpeed=min(1850.f,V{path.spring.x.v,path.spring.y.v}.len());
  if(dragging)groundSpeed=mix(groundSpeed,min(1850.f,anchorSpeed.len()),.73f*smooth(0,.065f,latchAge));
  speed=follow(speed,groundSpeed,28.f,dt);
  float v=speed/size;
  bool cat=hovering(id),fish=id==Karp;
  float walk=smooth(.16f,1.34f,v);
  walk+=.45f*pivot*(1-walk);
  if(cat)walk=smooth(.24f,2.91f-.63f*path.plant,v)+.075f*pivot;
  if(fish)walk=smooth(.22f,2.34f,v)+.045f*pivot;
  float run=smooth(cat?2.5f:1.65f,cat?7.1f:4.48f,v)*(1-path.plant);
  sprint.to(smooth(4.3f,21.f,v)*(1-path.plant),29.f,.95f,dt);
  float launch=riseStep.step;
  if(riseStep.active())walk=max(walk,.421f*launch+.51f*riseStep.followStep()*(1-launch));
  paceBlend.to(sat(walk),cat?18.7f:24.7f+21.f*launch,.96f,dt);
  runBlend.to(run,cat?14.f:19.5f+12.f*launch,.93f,dt);
  pace=sat(paceBlend.x);fast=sat(runBlend.x);
  // At walking speeds pace matches the authored contact distance. After
  // taking off, cadence continues to rise instead of stretching the stride
  // across the screen. Keep the phase running through every crossover.
  constexpr float stride[]={.60f,.40f,.50f,.60f,2.1f,1.333f,.297f,.50f,2.0f,.329f,.359f,.367f};
  constexpr float top[]={5.96f,5.36f,5.71f,5.44f,2.20f,2.11f,5.42f,5.91f,2.09f,5.08f,5.67f,5.27f};
  constexpr float jog[]={2.24f,2.16f,2.34f,2.06f,1.f,1.f,2.43f,2.57f,.984f,.765f,2.29f,2.49f};
  float cap=top[id],step=max(1.54f*pivot,v*species.unit/stride[id]);
  // The glider uses a separate airborne clock. Its walk must still
  // accelerate right through the last footfall and into the landing.
  step/=sqrt(1+sq(step/(id==Emolga?5.08f:2.67f)));
  float running=jog[id]+(top[id]-jog[id])*(1-exp(-.093f*max(0.f,v-4.0f)));
  float hz=max(.34f+pace*.55f,mix(step,running,fast));
  // Mew's very long tail travels a full arc per beat. The flight
  // can accelerate without whipping the tip through the body.
  if(id==Mew)hz=.52f+.175f*pace+.203f*fast+.226f*sprint.x;
  if(id==Jirachi)hz=.48f+.19f*pace+.16f*fast+.247f*sprint.x;
  if(id==Emolga)hz=max(.68f,step);
  if(fish)hz=(.71f+.31f*pace+.34f*fast+.50f*sprint.x)*(1-.65f*smooth(0,1.16f,nap));
  beat.to(hz,29.f,.97f,dt);
  gait=cycle(gait+dt*clamp(beat.x,.1f,cap));
  fly=cycle(fly+dt*(.372f+pace*(.198f-.090f*path.plant)+.088f*sprint.x));
  bank.to(clamp(path.spring.y.v/760.f,-1.f,1.f),13.8f,.83f,dt);
  float straight=cos(path.yaw.a);
  sideCarry.to(sq(straight)*path.cam,15.5f,.93f,dt);
  tipCarry.to(straight*sq(straight)*path.cam,15.f,.93f,dt);
  float up=(goal.y-path.feet.y)/size;
  gazePitch.to(clamp(up,-1.f,1.f)*path.focus,18.5f,.9f,dt);
  float impulse=clamp((groundSpeed-speed)/(size*6),-1.f,1.f);
  extension.to(impulse,22.f,.81f,dt);
  float yawVelocity=clamp(path.yaw.v/11.2f,-1.12f,1.12f);
  float angle=clamp(-.67f*bank.x*turn.x-.64f*extension.x,-1.f,1.f);
  int steps=max(1,int(ceil(dt*180.f)));
  float h=dt/steps;
  int links=cat?7:id==Ember?6:id==Bulb?0:(id==Emolga||id==Snivy?4:3);
  for(int k=0;k<steps;k++){
   float bend=yawVelocity,lift=angle;
   for(int i=0;i<links;i++){
    float w=cat?48.f:(fish?51.f:43.f);
    flex[i].to(bend,w,.79f,h);
    pitchWave[i].to(lift,w-3.f,.81f,h);
    bend=flex[i].x;lift=pitchWave[i].x;
   }
   if(id==Pika||cat||id==Bulb||id==Eevee||id==Emolga){
    float stepPulse=.21f*pace*sin(tau*gait*2.f);
    earBase.to(-extension.x-.40f*fast+stepPulse,34.f,.64f,h);
    earTip.to(earBase.x,29.f,.64f,h);
    earRoll.to(-path.glance,35.f,.72f,h);
    earTipRoll.to(earRoll.x,28.f,.71f,h);
   }
  }
 }
 void advance(V p,float elapsed,bool link=false,bool precision=false,bool busy=false,bool text=false,Pin edge=Pin::Dot){
  if(!initial||cfg.theme!=id||elapsed>.32f){rebase(p,down);return;}
  V diff=p-tip;
  if(!dizzy.separated&&diff.len2()>sq(max(2600.f,currentSize*40))){rebase(p,down);return;}
  float dt=clamp(elapsed,.00015f,.115f);tip=p;
  currentSize=follow(currentSize,float(cfg.size),22,dt);
  releaseTime=min(1.f,releaseTime+dt);
  time+=dt;if(time>14400)time-=14400;
  previousAge+=dt;clickAge+=dt;kickTime=min(4.f,kickTime+dt);lastReverse+=dt;
  hoverAge+=dt;sinceGlance+=dt;bounceAge+=dt;
  if(down)held+=dt;if(rightDown)rightAge+=dt;if(middleDown)midAge+=dt;
  bool still=diff.len2()<1e-5f&&!down&&!rightDown&&!middleDown;
  if(still)idle+=dt;
  if(down){
   dragging=dragging||(p-pressedAt).len2()>sq(dragSlop);
   if(!holding&&(dragging||held>=holdThreshold)){
    holding=true;previousAge=10;latchAge=0;
    if(!wheel.active()&&!dizzy.separated){
     // Enter from the displayed pose. A second grab must not also
     // interpolate through the previous release's trajectory.
     releaseTime=1;
     if(id==Rowlet)owl.begin(rig.pose,view,path,anchor,tip-diff,currentSize,fast);
     approach.startAt(id,anchor,tip,anchorSpeed,currentSize,spacing.x,dragging);
    }
    if(anim.type==Act::Press||anim.type==Act::Happy||anim.type==Act::Drop){
     rig.cut(.095f);anim={};
    }
   }
  }
  if(holding)latchAge=min(.25f,latchAge+dt);
  approach.advance(holding&&!wheel.active(),dragging,dt);
  isBusy=busy;
  letter.advance(busy||waiting.visible()?Pin::Dot:text?Pin::Beam:edge,dt);
  waiting.advance(busy,letter.u<=0,dt);
  if(waiting.busy){
   if(nap>0||anim.type==Act::Glance)wake();
   // The waiting gesture has its own gaze, ear and foot timing. Do not
   // freeze the normal idle gesture midway through an ear twitch.
   idle=0;sinceGlance=0;
  }
  // Opacity affects only the painted companion, never its pose, scale,
  // follow clock or the click point. Ignore inline link noise while a
  // text contour is active so it cannot restart the arrival bounce.
  opacity=reading.advance(cfg.autoFade,text,precision||resizePin(edge),dragging,dt,diff.len()/dt);
  link=link&&!busy&&!waiting.visible()&&letter.requested==Pin::Dot&&letter.u==0;
  linkAge=link==previousLink?0:linkAge+min(dt,.033f);
  if(linkAge>=(link?.035f:.055f)){
   if(link)hoverAge=0;
   previousLink=link;linkAge=0;
  }
  linkAmount=follow(linkAmount,previousLink?1.f:0.f,24,dt);
  if(!(vineAction()&&attack.active()&&wheel.turning()))anim.age+=dt;
  if(anim.age>=anim.duration)anim.type=Act::None;
  steer(diff,dt);
  // A long coast can outlast the idle timer. Leave the recovery clear
  // of an unrelated look-around clip while the pet gets back on its feet.
  if(dizzy.separated)sinceGlance=min(sinceGlance,2.5f);
  life.tick(id,idle,dt,path.coast);
  response.advance(dt);
  float wave=smooth(0,.030f,clickAge)*(1-smooth(.103f,.25f,clickAge));
  tap.to(wave,85.f,.83f,dt);
  recoil.to(.177f*at(clickAge,.240f,.056f),57.f,.99f,dt);
  float pop=hoverAge<.30f?sq(sin(hoverAge/.30f*pi)):0.f;
  hoverLift.to(pop*(down?0:smooth(.14f,.31f,clickAge)),41.f,.95f,dt);
  if(idle>10.5f){
   // Keep a bounded clock without stopping halfway through a breath.
   if(id==Jirachi){nap+=dt;if(nap>=8.58f)nap-=3.6f;}
   else nap=min(6.f,nap+dt);
  }else if(nap>0)wake();
  bool breathing=false;
  if(id==Ember){
   bool ready=cfg.effects&&still&&!text&&!precision&&!busy&&!waiting.visible()&&!wheel.active()
      &&edge==Pin::Dot&&!dizzy.separated&&anim.type==Act::None&&nap==0&&aim.y<0
      &&!path.movingHome&&path.attention<.02f&&pace<.08f&&letter.u==0;
   breath.tick(tip,idle,dt,ready,turn.x);
   breathing=breath.active()||(ready&&!breath.offered&&idle<=6.4f&&breath.cooldown<=0);
   if(breath.active())sinceGlance=0;
  }
  // A change between text, resize and arrow is not a physical input.
  // It may fade the ornament below, never interrupt a floating pose.
  bool quiet=still&&!wheel.active()&&!dizzy.separated&&!waiting.visible()&&!isBusy&&
    anim.type==Act::None&&
    (nap<=0||gestures.perched())&&hang<.01f&&!path.movingHome&&pace<.10f&&!breath.active();
  gestures.tick(id,idle,dt,quiet,false,path.movingHome,nap);
  if(!breathing&&gestures.allowGlance(id)&&idle>3.7f&&sinceGlance>5.7f&&anim.type==Act::None&&nap<=0&&idle<6.9f){
   begin(Act::Glance,id==Karp?1.44f:2.1f);sinceGlance=0;
  }
  float hold=holding?(approach.active?approach.close():1.f):0.f;
  press=follow(press,hold,24,dt);haul=follow(haul,dragging?1.f:0.f,dragging?14.f:16.f,dt);
  wheel.advance(dt,id);
  if(id==Snivy)attack.tick(dt,holding||dizzy.separated||anim.type==Act::Jump,wheel.turning());
  // Give the profile of the curled body its own angular inertia. The
  // underlying heading keeps tracking the pointer even while tucked.
  // Renewing a roll mid-recovery must not whip the camera back around.
  if(id==Pika||id==Mew||id==Ember){
   float weight=smooth(0,.72f,wheel.fold());
   int n=max(1,int(ceil(dt*240)));
   for(int i=1;i<=n;i++){
    float yaw=path.yaw.a-path.yaw.v*(dt*(n-i)/n);
    auto& r=rollFacing;
    float side=wheel.bearing*1.286f;
    float home=Heading::distance(r.a,0,r.v);
    float goal=Heading::distance(r.a,side-yaw,r.v);
    r.drive(r.a+mix(home,goal,weight),39.f,15.8f,dt/n,r.v,0.f);
   }
  }
  bool watching=waiting.busy&&!down&&!rightDown&&!middleDown&&anim.type==Act::None&&!dizzy.active()&&!wheel.active();
  busyBlend.to(watching?1.f:0.f,watching?16.f:24.f,.98f,dt);
  float uncurl=1-.38f*edgeOpening*(1-smooth(.14f,.29f,releaseTime));
  hang=follow(hang,hold,holding?30.f:18.f*uncurl,dt);
  if(id==Bulb||id==Snivy)whip.to(hold,down?34.f:27.f*uncurl,.982f,dt);
  // The stationary turtle braces behind the dot. Only a drag closes
  // the distance to its outstretched arms, as in the original push.
  if(id==Turtle)gripWeight.to(dragging?1.f:0.f,27.f,.96f,dt);
  else gripWeight.to(hold,holding?43.f:(id==Bulb||id==Snivy?22.f:27.f)*uncurl,.96f,dt);
  if(stepsOnGround(id))carrying.tick(anchorSpeed,currentSize,dt,dragging&&!dizzy.separated&&(id!=Pika||approach.active));
  for(auto& spark:sparks)spark.age+=dt;
  while(!sparks.empty()&&(sparks.front().age>.38f||(sparks.front().p-tip).len2()>sq(245)))sparks.pop_front();
  compose(dt);
 }
 bool activeDetail()const{
  return gestures.needsFullRate()||(id==Snivy&&attack.active())||breath.needsFullRate()||reading.changing()||linkAge>0||dizzy.separated||isBusy||waiting.visible()||busyBlend.x>.005f||(nap<.2f&&life.active());
 }
 float drawSize()const{return currentSize;}
 float reach()const{return tap.x+.055f*press;}
 // Find the visible palm (or mouth) in the live pose, before rasterising.
 // The outward direction and the contact point vary continuously, including
 // both front/back crossings. Only this relative offset has inertia.
 void placeGrip(float dt){
  if(gripWeight.x<.001f&&!approach.active){gripping=false;return;}
  // A new press can arrive while the previous grip is still relaxing.
  // Do not transfer any residual closing weight onto the new target.
  float contactWeight=ease(sat(gripWeight.x))*(1-wheel.fold())*smooth(0,.094f,latchAge);
  auto& m=model(id);Mat bones[maxBones];
  m.skin(rig.pose,bones,view.headYaw,view.tailYaw,view.tailLift,view.detail);
  Projection projection(view,id);
  V axis{sin(view.yaw),cos(view.yaw)};
  float unit=themes[id].unit,size=drawSize();
  if(id==Bulb||id==Snivy){
   // Move the whole pet by the projected centre of its two closed tips.
   // Heading, pitch and gripWeight have their own springs. Filtering
   // the projected point again makes the grip slide during fast turns.
   Vec hand=id==Bulb?bones[Vine::bulb].point(Vine::palm()):bones[Vine::collar].point(Vine::clasp());
   V delta=projection.apply(hand,view)*(size/unit);
   // Predict only the whole body's short-lived translation. Adding
   // velocity cancels the spring's steady-state error on a straight
   // drag, while the acceleration term softens a sudden reversal.
   constexpr float predict=2*.94f/bulbFollow;
   V flex{holdLagX.x+predict*holdLagX.v,holdLagY.x+predict*holdLagY.v};
   flex=flex/sqrt(1+flex.len2()/sq(.102f*size));
   anchor=approach.stepTo(anchor,dizzy.target-delta+flex,contactWeight);
   return;
  }
  if(id==Ember){
   // Centre between the low, cupped fingertips. Project the floor,
   // including foreshortening, instead of driving the chest to the dot.
   Vec grip=mix(Vec{0,-.217f,.004f},Vec{0,-.281f,.171f},sat(brace.x));
   Vec l=bones[22].point({.266003f,.329422f,-.018258f});
   Vec r=bones[33].point({-.266003f,.329422f,-.018258f});
   Vec fingers=(l+r)*.5f+Vec{0,-.009f,-.010f};
   grip=mix(grip,fingers,smooth(.68f,.98f,hang)*(1-sat(brace.x)));
   V contact=projection.apply(grip,view)*(size/unit);
   V lag{holdLagX.x,holdLagY.x};
   lag=lag/sqrt(1+lag.len2()/sq(size*.083f));
   anchor=approach.stepTo(anchor,dizzy.target-contact+lag*.53f,contactWeight);
   return;
  }
  if(optional(id)){
   // These contact points are on the skinned beak / nose or halfway
   // between the palms. Project once after the final head turn; a
   // second spring on this point would lag behind a changing heading.
   Vec contact;
   switch(id){
    case Piplup:contact=bones[13].point({0,.2188f,.147f});break;
    case Eevee:contact=bones[16].point({0,.191f,.171f});break;
    case Rowlet:contact=bones[18].point({0,.198f,.132f});break;
    case Jirachi:contact=(bones[41].point({.101f,.099f,-.002f})+
                          bones[47].point({-.101f,.099f,-.002f}))*.5f;break;
    case Emolga:contact=(bones[14].point({14.348f,11.935f,.867f})+
                         bones[23].point({-14.348f,11.935f,.867f}))*.5f;break;
   }
   V projected=projection.apply(contact,view)/unit;
   float away=smooth(-.18f,.98f,-axis.y);
   float ahead=projected.dot(axis);
   // Look at the crown as well as the eyes. In a rear three-quarter
   // view the projected mouth can be several pixels inside the head.
   // Keep the marker just at the silhouette along its own contact ray.
   float outline=-1.f;
   float behind=smooth(-.12f,.40f,-axis.y);
   // Judge the width of the muzzle on the original mesh. Magnifying
   // Eevee must not sharpen the transition from cheek to ear.
   float contour=id==Eevee?1.f/view.zoom:1.f;
   if(behind>0)for(int index:m.crown){
    const auto& v=m.vertices[index];Vec pos{};
    for(int j=0;j<4&&v.w[j];++j)pos+=bones[v.bone[j]].point(v.pos)*v.w[j];
    V q=projection.apply(pos,view)/unit;
    float tangent=(q-projected).dot(axis.perp());
    outline=max(outline,q.dot(axis)-sq(tangent)*(3.8f*contour));
   }
   if(id==Jirachi)outline=max(outline,.306f*sq(away));
   float margin=mix(.046f*away,outline+view.rim/size,behind);
   // A low front-on camera sees the beak first. Over the shoulder
   // the same point can disappear behind a cheek. Project the actual
   // skinned eyelids, and let a small, soft clearance take over only
   // as their silhouette approaches the hotspot.
   float clearance=-2.f;
   for(auto& eye:m.lids)for(int index:eye){
    const auto& v=m.vertices[index];Vec pos{};
    for(int j=0;j<4&&v.w[j];++j)pos+=bones[v.bone[j]].point(v.pos)*v.w[j];
    V eyePosition=projection.apply(pos,view)/unit;
    float cross=(eyePosition-projected).dot(axis.perp());
    float overlap=1-smooth(.10f,.265f,abs(cross)*contour);
    clearance=max(clearance,eyePosition.dot(axis)-.35f*(1-overlap));
   }
   float buffer=clamp(4.8f/size,.048f,.112f);
   float add=clearance+buffer-margin;
   margin+=.5f*(add+sqrt(sq(add)+.00096f));
   // Smooth only the extra clearance, never the pointer position.
   // Passing an ear temporarily changes which vertex is outermost.
   float correction=margin-ahead;
   float support=.5f*(correction+sqrt(sq(correction)+.0028f));
   if(!gripping){grabX={support};gripping=true;}
   else grabX.to(support,id==Eevee?42.f:80.f,.976f,dt);
   V latch=projected+axis*grabX.x;
   V lag{holdLagX.x+holdLagX.v*.0127f,holdLagY.x+holdLagY.v*.0127f};
   lag=lag/sqrt(1+lag.len2()/sq(size*.071f));
   float flank=smooth(.54f,.977f,abs(axis.x));
   float pad=cfg.keep?9.f:((id==Emolga||id==Jirachi)?1.4f:3.12f);
   if(!cfg.keep)pad-=flank*(id==Jirachi?.22f:.76f+size*.011f);
   V offset=latch*size+axis*pad;
   float centre=0;
   if(id==Piplup||id==Rowlet){
    // A peck is a gesture. Let the bill lead horizontally, but keep
    // the body on its footing as the neck bends and the wings bank.
    float rear=sat(-axis.y);
    float over;
    if(id==Piplup){
     // Round the bend on both sides of a profile view.
     float d=axis.y+.058f;
     float depth=.5f*(sqrt(sq(d)+sq(.275f))-d);
     over=.418f-1.045f*depth;
    }else{
     centre=size*RowletContact::torso(bones,projection,view);
     // A horizontal reversal passes through a front-facing pose.
     // Only a depth change should make this arc climb or descend.
     float vertical=smooth(.10f,1.25f,abs(path.moveVelocity.y)/size);
     owl.vertical.to(max(vertical,smooth(.12f,.52f,rear)),30.f,.99f,dt);
     float bend=sat(owl.vertical.x)*smooth(-.16f,1.38f,-axis.y);
     over=mix(owl.lift+centre/size,-.44f,bend);
    }
    float restore=max(smooth(.33f,.98f,rear),sat(brace.x));
    offset.y=mix(size*over,offset.y,restore);
    // A higher bill reads as a reach when it still leads the step.
    // Keep the original space around the eyes as we turn away.
    float lean=smooth(.42f,.985f,abs(axis.x))*smooth(-.64f,.275f,axis.y);
    float cover=id==Rowlet?.024f*size*smooth(.08f,.67f,rear):0.f;
    offset.x-=axis.x*(lean*(id==Rowlet?2.15f+size*.176f:1.4f+size*.021f)-cover);
   }
   V goal=dizzy.target-offset+lag*.41f;
   anchor=approach.stepTo(anchor,goal,contactWeight);
   if(id==Rowlet&&approach.active){
    // The wing stroke already moves the root inside the clip. A
    // second vertical launch from that velocity sends the owl up
    // again as it folds its wings. Land once along the footstep.
    anchor.y=mix(owl.entry-centre,goal.y,approach.progress());
   }
   return;
  }
  V average{};float total=0;
  for(int index:m.grips){
   const auto& vert=m.vertices[index];Vec v{};
   for(int k=0;k<4&&vert.w[k];++k)v+=bones[vert.bone[k]].point(vert.pos)*vert.w[k];
   V a=projection.apply(v,view)/unit;
   float weight=exp(clamp(14.f*(a.x*axis.x+.66f*a.y*axis.y),-12.f,12.f));
   average+=a*weight;total+=weight;
  }
  V palm=average/max(.00001f,total);
  float w=sq(axis.x);
  float pad=cfg.keep?10.f:(id==Turtle?min(5.8f,.143f*size):4.25f);
  V grip{mix(.33f*axis.x,palm.x,smooth(.0f,.79f,w)*.84f),
         mix(.245f*axis.y+.045f,palm.y,.27f+.53f*w)};
  // Keep the marker ahead even when a short arm crosses the chest.
  // Tangential motion still comes from the animated fingertips.
  float depth=grip.dot(axis);
  // With a lowered head the cheek projects farther than the paw.
  // Ease the contact towards the muzzle in a side view.
  constexpr float reach[]={.521f,.495f,.568f,.238f,.238f,.238f,.362f,.526f,.284f,.341f,.379f,.343f};
  float minimum=mix(id==Pika?.312f:.238f,reach[id],smooth(.005f,id==Pika?.51f:.72f,w));
  float lead=.5f*(depth+minimum+sqrt(sq(depth-minimum)+.0013f));
  float offset=grip.dot(axis.perp());
  offset/=sqrt(sqrt(1+sq(sq(offset/.116f))));
  // Pikachu's eyes project in front of its short arms when turning
  // towards us. Keep the hotspot just beyond the cheek silhouette.
  if(id==Pika)lead+=.015f+.031f*smooth(.05f,.86f,axis.y);
  grip=axis*lead+axis.perp()*offset;
  // Squirtle leans into the dot with the original open-arm push.
  // Leave both shoulders and the neck entirely to the authored clip.
  if(id==Turtle)grip.y=mix(grip.y,.081f+.157f*axis.y,smooth(.308f,.764f,w)*.875f);
  V lag{holdLagX.x,holdLagY.x};
  if(id==Turtle){
   // The original push leaves a little room ahead of the snout.
   lag=lag/sqrt(sqrt(1+sq(lag.len2()/sq(size*.34f))));
  }else{
   // Keep the last bit of spring travel on reversals without
   // allowing the ball to outrun the paws on a sustained stroke.
   constexpr float predict=2*.94f/148.f;
   lag+=V{holdLagX.v,holdLagY.v}*predict;
   lag=lag/sqrt(1+lag.len2()/sq(.13f*size));
  }
  V destination=-(grip*size+axis*pad);
  if(!gripping){
   grabX={destination.x};grabY={destination.y};gripping=true;
  }
  int n=max(1,int(ceil(dt*200)));
  for(int i=0;i<n;++i){
   V gap=destination-V{grabX.x,grabY.x};
   float k=1.f/sqrt(1+sq(gap.len()/(size*.32f)));
   constexpr float rate=43.f;
   grabX.to(grabX.x+gap.x*k,rate,.95f,dt/n);
   grabY.to(grabY.x+gap.y*k,rate,.95f,dt/n);
  }
  V target=dizzy.target+lag+V{grabX.x,grabY.x};
  if(id==Turtle)anchor=approach.stepTo(anchor,mix(anchor,target,contactWeight),1.f);
  else anchor=approach.stepTo(anchor,target,contactWeight);
 }
 bool vineAction()const{
  return id==Snivy&&(anim.type==Act::Press||anim.type==Act::Happy||anim.type==Act::Look);
 }
 void compose(float dt){
  const auto& m=model(id);const auto& t=themes[id];
  auto& pose=rig.pose;
  bool fish=id==Karp,cat=id==Mew;
  int base=0;
  float roll=wheel.fold();
  float size=drawSize(),f=anim.phase(),swing=sin(pi*f);
  float weight=smooth(0,.155f,f)*(1-smooth(.74f,1.f,f));
  float walking=pace*(1-feet.walking())*(1-approach.weight*(1-smooth(.78f,1.f,approach.phase)));
  float run=fast*walking,poke=reach();
  // Closing the pointer gap is not a cue to take off.
  if(id==Rowlet&&holding)run=min(fast,owl.flight)*walking;
  float ground=0,tilt=0,elongate=0,look=0,stepNear=0;
  float slap=0;
  float hScale=1-smooth(0,.8f,nap);
  if(fish){
   // The source has distinct land and swimming skeleton tracks. Every
   // gesture stays on the land loop, including drag, sleep and wake.
   m.sample(pose,0,gait);
   ground+=size*.047f;
   tilt=.031f*sin(3*tau*gait)*turn.x;
  }else{
  m.sample(pose,base,cycle((time+.1f)/max(1.f,m.clip(base).duration)));
  gestures.prepare(m,pose);
  // The locomotion cycle is continuous across walk/run transitions.
  if(hovering(id))HoverFlight::sample(m,pose,gait,walking,fast);
  else m.sample(pose,base+30,gait,walking);
  // Match the contacting foot when moving from walk into run.
  constexpr float offset[]={-.378f,.018f,.028f,.063f,0.f,0.f,.02f,-.083f,.09f,.062f,.142f,.031f};
  if(id==Emolga){
   float free=(1-hang)*(1-roll)*(1-dizzy.hold)*(1-weight)*(1-smooth(0,.3f,nap));
   glide.tick(dt,size,speed/size,path.activity,path.stillAge,gestures.glide(),
              free*(1-feet.walking()),EmolgaFlight::footPhase(gait,beat.x));
   glide.steadyTail(pose,walking,beat.x);
   EmolgaFlight::sample(m,pose,glide.phase,sat(glide.spread.x),sat(glide.stream.x));
  }else if(!hovering(id))m.sample(pose,id==Rowlet?20100:base+100,cycle(gait+offset[id]),run);
  if(optional(id)){
   float phase=tau*gait,surge=sat(sprint.x),banked=bank.x*turn.x;
   switch(id){
    case Piplup:{
     // Waddle, run, then slide belly-first at high speed.
     float glide=smooth(.48f,.97f,surge)*run;
     m.sample(pose,10100,cycle(fly*2),glide);
     tilt+=walking*(.073f-.045f*fast)*sin(phase)+.136f*banked*glide;
     ground+=size*(.016f*glide-.017f*walking*sq(sin(phase)));
     break;
    }
    case Eevee:
     ground-=size*.034f*run*sq(sin(phase*.5f+.7f));
     tilt+=.054f*banked*run+.027f*sin(phase)*walking;break;
    case Jirachi:
     ground+=size*((.039f-.022f*pace)*sin(fly*tau)-.065f-.083f*pace-.018f*extension.x);
     tilt+=.209f*banked+(.063f-.029f*pace)*cos(fly*tau)+.057f*turn.x*extension.x;
     look-=.049f*pace;break;
    case Emolga:
     ground-=size*(glide.lift(bank.x)+.018f*glide.running()*sq(sin(phase)));
     // Settle into the last planted foot just before takeoff.
     ground+=size*.022f*glide.running()*smooth(.015f,.104f,glide.runUp);
     tilt+=sat(glide.spread.x)*(.255f*banked+.128f*path.lean);look-=.071f*sat(glide.height.x);break;
    case Snivy:
     tilt+=.059f*walking*sin(phase)+.091f*run*banked;
     ground+=size*.012f*run;break;
    case Rowlet:
     // Wings lead on takeoff; the feet settle while the last flap closes.
     ground-=size*(run*(.107f+.057f*surge+.039f*sin(phase+.35f)));
     tilt+=.236f*run*banked+.044f*walking*sin(phase);
     look-=.065f*run;
     break;
   }
  }
  if(id==Turtle){ground-=size*.018f*walking*(sqrt(.0625f+sq(sin(gait*tau)))-.22f);tilt+=.032f*walking*sin(tau*gait);}
  if(id==Bulb)tilt+=.023f*sin(2*tau*gait)*run;
  if(id==Ember)ground-=size*.021f*run*sq(sin(tau*gait));
  if(cat){
   float wave=sin(fly*tau),banked=bank.x*turn.x;
   float flying=.92f-.54f*pace;
   ground+=size*((.014f+.030f*flying)*wave-.041f-.08f*pace-.022f*extension.x);
   tilt+=.33f*banked+.052f*cos(fly*tau)+.075f*extension.x*turn.x;
   look-=.065f*pace;
  }
  if(!hovering(id)){
   float surge=sat(sprint.x)*run;
   // Once airborne, height and banking come from the glide. Do not
   // also apply a ground stride running on a different phase.
   if(id==Emolga)surge*=1-sat(glide.height.x);
   ground-=size*.010f*surge*sq(sin(tau*gait));
   tilt+=turn.x*.081f*surge;
   powerStride(id,pose,surge);
  }
  }
  // Species use different source actions, including different contact windows.
  // Initial down and release are separate, so a one-frame click is still visible.
  float travelHeight=ground,travelTilt=tilt,travelStretch=elongate;
  if(fish){
   // Keep the underlying land loop in phase through every flop.
   float tailLift=.039f;
   switch(anim.type){
    case Act::Press:
     slap=1.23f*at(f,.30f,.18f)-.71f*at(f,.60f,.14f);
     ground-=size*.015f*at(f,.33f,.17f);
     break;
    case Act::Happy:slap=sin(2*tau*f)*1.31f*swing;break;
    case Act::Look:{
     // Plant the tail, spring clear of the ground and unfold on the way
     // down. The spine changes direction before the body touches down.
     float coil=at(f,.098f,.072f),land=at(f,.762f,.065f);
     float u=sat((f-.105f)/.635f),arc=4*u*(1-u);
     slap=-.72f*coil+1.24f*at(f,.31f,.131f)-.79f*at(f,.60f,.128f)+.71f*land-.25f*at(f,.881f,.068f);
     tilt+=turn.x*(arc*(.31f-.45f*u)+.083f*land);
     elongate-=.074f*coil+.135f*land;
     // The tail is in the air, so its stroke cannot lift the body again.
     tailLift=0;
     ground-=size*(.302f*arc+.038f*at(f,.856f,.069f));
     break;
    }
    case Act::Jump:slap=1.31f*sin(tau*f)*swing;ground-=.086f*size*swing;break;
    case Act::Drop:slap=-.86f*swing*dropPower;elongate-=.084f*swing*dropPower;break;
    case Act::Dizzy:slap=.97f*sin(tau*3*f)*swing;tilt+=.13f*slap;break;
    case Act::Wake:slap=sin(tau*f)*swing*.88f;break;
    case Act::Glance:slap=.48f*sin(2*tau*f)*swing;break;
    default:break;
   }
   slap+=.51f*sin(time*24.f)*hang;
   ground-=size*(tailLift*slap+.021f*hang);
   tilt+=.114f*slap*turn.x;
   elongate+=.066f*slap;
  }else{
  // The whips have independent clocks and a planted stance.
  if(cat&&(anim.type==Act::Press||anim.type==Act::Happy)){
   float kick=0;
   for(int i=0;i<(anim.type==Act::Happy?2:1);++i){
    float u=(kickTime-(i?secondKick:0.f))/.253f;
    float k=smooth(.033f,.369f,u)*(1-smooth(.47f,.985f,u));
    const auto& q=forms(id).kick[i];
    for(int j=20;j<35;j++)pose[j]=mix(pose[j],q[j],k);
    kick+=k;
   }
   ground-=size*.021f*kick;
   tilt-=.065f*turn.x*kick;
  }else switch(vineAction()?Act::None:anim.type){
   case Act::Press:{
    const int trigger[]={460,461,410,400,450,0,400,410,461,410,461,400};
    const float beginAt[]={.09f,.04f,.17f,.265f,.25f,0,.14f,.183f,.128f,.118f,.18f,.15f};
    const float hitAt[]={.68f,.55f,.39f,.44f,.535f,0,.477f,.284f,.493f,.37f,.42f,.46f};
    float hit=smooth(0,.266f,f);
    float a=mix(beginAt[id],hitAt[id],hit)+smooth(.27f,1.f,f)*.24f;
    float power=smooth(0,.21f,f)*(1-smooth(.4f,.965f,f));
    if(id==Pika){
     float release=smooth(.29f,.57f,f);
     m.sample(pose,460,a,power);
     m.sample(pose,462,smooth(.36f,.99f,f)*.71f,power*release);
    }else if(id==Rowlet||id==Piplup){
     auto& peck=forms(id).grasp[0];
     for(int j=0;j<m.nb;j++)pose[j]=mix(pose[j],peck[j],power*(id==Rowlet?.82f:.72f));
    }else{
     m.sample(pose,trigger[id],a,power);
     if(id==Jirachi){tilt+=turn.x*.128f*power;ground+=size*.056f*power;}
    }
    break;
   }
   case Act::Happy:{
    if(optional(id)){
     // The first and returning contacts use one continuous curve. Do
     // not restart the clip when interrupted by a second tap.
     float skip=sq(sin(pi*sat((f-.032f)/.44f)))+.78f*sq(sin(pi*sat((f-.46f)/.527f)));
     int key=id==Piplup?450:id==Rowlet?410:550;
     m.sample(pose,key,f,weight);
     ground-=size*skip*(id==Emolga?.038f:.092f);
     tilt+=turn.x*(.121f*sin(tau*f)*weight);
     break;
    }
    m.sample(pose,id==Bulb?410:550,f,weight);
    ground-=size*.08f*swing;
    tilt+=.095f*sin(tau*f)*turn.x;
    break;
   }
   case Act::Look:{
    int action[]={340,560,320,560,560,0,550,400,410,560,560,511};
    m.sample(pose,action[id],f,weight);
    stepNear+=.078f*swing;
    tilt-=.096f*swing*turn.x;
    break;
   }
   case Act::Dizzy:
    m.sample(pose,511,cycle(f*1.44f),weight*(cat?.58f:1.f));
    tilt+=sin(f*4.5f*pi)*.205f*swing;
    ground+=size*.041f*weight;break;
   case Act::Drop:
    if(id!=Ember){
     m.sample(pose,cat?462:id==Emolga?320:155,f,weight*dropPower);
     // On opening at a screen edge, unfold the wide streamers along
     // with the arms. A late whip would push the whole star sideways.
     if(id==Jirachi&&edgeOpening>0)IdleGestures::relaxStreamers(pose,.62f*edgeOpening*weight*dropPower);
     elongate-=.098f*at(f,.315f,.19f)*dropPower;
     ground+=size*.045f*at(f,.315f,.18f)*dropPower;
    }
    break;
   case Act::Jump:{
    if(hovering(id))m.sample(pose,30,cycle(gait+.22f*f),weight*.76f);
    else if(id==Emolga||id==Rowlet)
     m.sample(pose,id==Emolga?100:20100,cycle(gait+.54f*f),weight);

    else{
     m.sample(pose,150,smooth(.0f,.26f,f),weight);
     m.sample(pose,151,smooth(.16f,.71f,f),weight*smooth(.14f,.30f,f));
     m.sample(pose,155,smooth(.59f,1.f,f),weight*smooth(.53f,.75f,f));
    }
    float j=sat((f-.078f)/.74f);
    float lift=sq(sin(pi*j));
    ground-=size*(cat?.43f:.32f)*lift*(1.39f-.39f*lift);
    tilt+=.12f*sin(tau*f);
    break;
   }
   case Act::Glance:
    m.sample(pose,base+10,f,weight);break;
   case Act::Wake:
    if(optional(id)){
     // Follow the eyes and ears through the provided waking track.
     // On a sudden departure the first strides replace the yawn.
     float blend=(1-smooth(.65f,.995f,f))*(1-.87f*smooth(.14f,.86f,pace));
     m.sample(pose,282,mix(.009f,1.f,f),blend);
     if(id==Jirachi)IdleGestures::relaxStreamers(pose,.708f*blend);
    }else m.sample(pose,base+282,mix(.18f,1.f,f),min(1.f,1.15f-f)*(1-.82f*pace));
    break;
   default:break;
  }
  if(hang>.001f){
   // Retain the same held pose when the pointer starts moving.
   // Only the grip point, facing and slight inertial lean change.
   if(id==Ember){
    auto& q=forms(Ember).grasp;
    float close=smooth(.50f,.965f,hang);
    for(int j=0;j<m.nb;j++){
     Joint grip=mix(q[0][j],q[1][j],close);
     pose[j]=mix(pose[j],mix(grip,q[2][j],close*sat(brace.x)),hang);
    }
   }else if(optional(id)){
    const auto& q=forms(id).grasp;
    float close=smooth(.38f,.94f,hang);
    for(int j=0;j<m.nb;j++)
     pose[j]=mix(pose[j],mix(q[0][j],q[1][j],close),hang);
   }else m.sample(pose,461,cycle(time*.97f),hang);
   ground=mix(ground,id==Ember?0.f:size*(cat?-.071f:-.043f),hang);
   tilt+=hang*clamp(.16f*trail.x/(size*.9f),-.21f,.21f);
  }
  if(nap>0&&!gestures.perched()){
   float sleepBlend=smooth(0,id==Jirachi?.648f:.315f,nap);
   if(id==Jirachi&&nap<1.38f){
    // Retain the yawn and nod. The authored yawn also whips both
    // streamers down and back up. Let them settle directly into the
    // breathing loop with a little more delay on each free link.
    Joint ribbon[12];
    for(int j=0;j<12;j++)ribbon[j]=pose[50+j];
    m.sample(pose,280,nap/1.38f,sleepBlend);
    Pose rest;m.sample(rest,281,1+(nap-1.38f)/3.6f);
    IdleGestures::relaxStreamers(rest);
    for(int j=0;j<12;j++){
     float lag=.052f*(j%6);
     pose[50+j]=mix(ribbon[j],rest[50+j],smooth(.026f+lag,1.21f+.54f*lag,nap));
    }
   }else if(nap<1.38f)m.sample(pose,base+280,sat(nap/1.38f),sleepBlend);
   else{
    m.sample(pose,base+281,cycle((nap-1.38f)/3.6f),sleepBlend);
    if(id==Jirachi)IdleGestures::relaxStreamers(pose);
   }
   if(hovering(id))ground+=size*.137f*sleepBlend;
   stepNear-=.025f*sleepBlend;
  }
  if(!fish&&nap<=0&&hang<.1f&&anim.type==Act::None){
   float eye=cycle((time+.541f*id)/4.12f);
   float blink=max(gestures.blink(id),smooth(.0f,.014f,eye)*(1-smooth(.019f,.037f,eye)));
   if(blink>.001f)m.sample(pose,281,.35f,blink,2);
  }
  }
  dizzy.pose(m,pose,id);
  flop.to(slap,56.f,.9f,dt);
  // Resolve the additive parts of an interrupted action independently.
  // They keep their velocity when another click arrives before landing.
  actionHeight.to((ground-travelHeight)/size,54.f,.91f,dt);
  actionRoll.to(tilt-travelTilt,57.f,.95f,dt);
  actionStretch.to(elongate-travelStretch,58.f,.93f,dt);
  actionNear.to(stepNear,56.f,.96f,dt);
  ground=travelHeight+size*actionHeight.x;tilt=travelTilt+actionRoll.x;
  elongate=travelStretch+actionStretch.x;stepNear=actionNear.x;
  rig.resolve(dt,m.nb,anim.type!=Act::None||hang>.005f||nap>.001f,sprint.x);
  float pressPower=(poke-recoil.x)*(id==Snivy?.15f:1.f);
  const float reachByType[]={.143f,.125f,.104f,.143f,.139f,.115f,.113f,.144f,.137f,.14f,.133f,.096f};
  stepNear+=pressPower*reachByType[id]+hang*(id==Ember?0.f:id==Turtle||id==Bulb?.028f:.093f)+.028f*linkAmount*(1-.78f*path.cam);
  tilt+=pressPower*turn.x*-aim.y*(cat?.174f:.158f);
  elongate+=(-.088f*poke+.151f*recoil.x)*(id==Snivy?.27f:1.f);
  tilt+=turn.x*.037f*run;
  ground-=.054f*size*hoverLift.x*(1-.78f*path.cam);
  float moving=mix(path.cam, .69f+.21f*path.cam,haul);
  float idlePitch=cat?.093f:id==Bulb?.166f:.158f;
  const float high[]={.32f,.339f,.42f,.342f,.358f,.46f,.329f,.412f,.338f,.354f,.381f,.306f};
  view=View{};
  view.yaw=path.yaw.a-6*rad*linkAmount*turn.x*(1-moving)+rollFacing.a;
  float straight=cos(path.yaw.a),back=smooth(.0f,1.f,-straight);
  float pitch=high[id]-.051f*sq(turn.x)+back*(cat?.161f:.116f);
  view.pitch=mix(idlePitch,pitch,moving)+look;
  if(id==Bulb||id==Snivy){
   // Look over the seed when facing away to keep the closed tips
   // visible beyond the snout. Both vines turn with the entire body.
   float overhead=mix(smooth(-.12f,.985f,-straight),sq(.5f-.5f*straight),.1f);
   float planted=ease(sat(gripWeight.x));
   float nx=min(tip.x-screen.left,screen.right-tip.x)/size;
   float ny=min(tip.y-screen.top,screen.bottom-tip.y)/size;
   V edge{signf(tip.x-middle(screen).x),signf(tip.y-middle(screen).y)};
   float cornerZone=(1-smooth(.07f,1.21f,nx))*(1-smooth(.07f,1.21f,ny));
   float goal=edge.x*(edge.y>0?46.f:137.25f)*rad;
   float diff=wrap(goal-view.yaw);
   cornerZone*=1-smooth(.26f,1.14f,abs(diff));
   brace.to(cornerZone,31.f,.99f,dt);
   corner.to(diff*cornerZone,33.f,.99f,dt);
   view.yaw+=planted*corner.x;
   float edgePitch=edge.y>0?.656f:1.239f;
   view.pitch=mix(view.pitch,mix(.407f+(id==Snivy?.932f:.695f)*overhead,edgePitch,brace.x),planted);
   tilt+=planted*brace.x*(edge.y>0?.059f:-.039f)*edge.x;
  }
  if(id==Ember){
   // A view down the forearms leaves room for the hind feet at an
   // upper/lower display boundary. Blend this extra lean in over travel.
   float nx=(min(tip.x-screen.left,screen.right-tip.x)-2)/size;
   float ny=(min(tip.y-screen.top,screen.bottom-tip.y)-2)/size;
   V edge{signf(tip.x-middle(screen).x),signf(tip.y-middle(screen).y)};
   float reach=(1-smooth(.02f,1.27f,ny))*smooth(.10f,.61f,straight*edge.y);
   float border=reach*(1-smooth(.02f,.87f,nx))*smooth(-.12f,.44f,edge.x*turn.x);
   float toEdge=wrap(Pursuit::face(edge)-view.yaw);
   float lateral=(1-smooth(.04f,1.34f,nx))*smooth(.04f,.69f,turn.x*edge.x);
   brace.to(max(reach,lateral),34,.99f,dt);
   edgeTilt.to(reach,37,.99f,dt);corner.to(toEdge*border,43,.97f,dt);
   view.yaw+=hang*corner.x;
   // Start raising the camera before the shoulder passes the marker.
   // The chest remains low throughout a turn, even when seen from behind.
   shoulderView.to(smooth(-.39f,.99f,-straight),36.f,.98f,dt);
   float pitch=mix(.228f+.061f*sq(straight)+shoulderView.x*1.189f,1.49f,edgeTilt.x);
   // The over-the-shoulder view follows the hand spring. Its velocity
   // is continuous at mouse-up, even at a near-vertical viewing angle.
   view.pitch=mix(view.pitch,pitch,sat(gripWeight.x));
  }
  if(optional(id)&&id!=Snivy){
   // Rise to an over-shoulder view on an upward drag. Retain a low
   // face-on view, with no left/right branch to snap across the front.
   float overhead=smooth(.02f,.98f,-straight);
   float facePitch=id==Jirachi?.28f:id==Emolga?.235f:.29f;
   shoulderView.to(overhead,34.f,.99f,dt);
   // Lean into the last paw-length of a corner. The ears fold back
   // before they can hit the monitor. Only a hand already facing out
   // can steer the camera, so passing through the middle never flips it.
   struct Reach {float upper,lower,yawUp,yawDown,rollUp,rollDown,side;};
   static constexpr Reach poseAtEdge[]={
    {1.26f, .84f,  .13f,-.17f,   0,-.32f, .65f}, // flippers
    {1.43f, .72f,  0,    0,   -.11f,-.30f,.32f}, // ears
    { .51f, .19f,  .19f, .20f, .43f, .30f, .66f}, // tags
    {1.37f, .79f,  .03f,-.14f,   0,-.28f,.25f}, // membrane
    {},                                         // vines turn separately
    {1.28f, .71f,  0,    .10f,   0, .09f,.31f} // wings
   };
   auto& edge=poseAtEdge[id-Count];
   float nx=(min(tip.x-screen.left,screen.right-tip.x)-3)/size;
   float ny=(min(tip.y-screen.top,screen.bottom-tip.y)-3)/size;
   V dir{signf(tip.x-middle(screen).x),signf(tip.y-middle(screen).y)};
   float nearX=1-smooth(.02f,1.33f,nx),nearY=1-smooth(.02f,1.33f,ny);
   float yawDelta=wrap(Pursuit::face(dir)-view.yaw);
   float reach=nearX*nearY*(1-smooth(.23f,1.19f,abs(yawDelta)));
   bool top=dir.y<0;
   float along=nearX*smooth(.38f,.93f,sin(view.yaw)*dir.x);
   float baseline=facePitch+.95f*shoulderView.x;
   float goal=mix(baseline,edge.side,along);
   goal=mix(goal,top?edge.upper:edge.lower,reach);
   edgeTilt.to(goal-baseline,38,.985f,dt);
   corner.to(reach*(yawDelta+dir.x*(top?edge.yawUp:edge.yawDown)),38,.985f,dt);
   // At a side wall the owl can no longer step closer. Tip the beak
   // forward above the same footing. Corners have their own approach.
   float bill=id==Rowlet?.29f*along*(1-nearY):0.f;
   edgeBank.to(dir.x*(bill+reach*(top?edge.rollUp:edge.rollDown)),38,.985f,dt);
   brace.to(reach,44,.98f,dt);
   float g=sat(gripWeight.x);
   tilt+=g*edgeBank.x;
   view.yaw+=g*corner.x;
   view.pitch=mix(view.pitch,clamp(baseline+edgeTilt.x,.17f,1.52f),g);
  }
  view.roll=tilt+path.lean*straight*(cat?.198f:.098f)*(1-hang);
  view.headYaw=path.glance*(cat?.35f:fish?.067f:.326f)*(1-.55f*hang);
  // Keep depth readable while allowing the outer end to follow behind.
  float carry=sideCarry.x;
  if(id==Pika)carry=-.67f*carry;
  else carry*=cat?.414f:id==Ember?.43f:.105f;
  view.tailYaw=carry;
  view.tailLift=id==Pika?.222f*tipCarry.x:0;
  freeBlend.to((1-hang)*(1-.65f*weight)*(1-smooth(0,.2f,nap)),47,.98f,dt);
  float freeMotion=sat(freeBlend.x)*(1-dizzy.hold);
  auto& a=view.detail;
  a.headPitch=freeMotion*((cat?.156f:fish?.052f:.139f)*gazePitch.x-.081f*extension.x);
  if(cat)a.headPitch+=.062f*poke;
  a.headRoll=freeMotion*(cat?-.085f:-.048f)*path.lean;
  a.hips=freeMotion*(id==Karp?-.13f:-.064f)*path.sweep;
  a.earTilt=freeMotion*earRoll.x*(id==Pika?.145f:.051f);
  a.earEnd=freeMotion*earTipRoll.x*.113f;
  a.earPitch=freeMotion*earBase.x*(id==Pika?.18f:.07f);
  if(id==Eevee||id==Emolga)a.earPitch-=.91f*sat(brace.x)*sat(gripWeight.x);
  a.earBend=freeMotion*earTip.x*.14f;
  constexpr float yawScale[]={.125f,.154f,0,.153f,.217f,.208f,0,.212f,.134f,.159f,.192f,.124f};
  constexpr float bendScale[]={.084f,.094f,0,.076f,.134f,.078f,0,.12f,.107f,.142f,.104f,.06f};
  for(int i=0;i<7;i++){
   float amount=freeMotion*(1-.049f*i);
   a.curl[i]=-amount*yawScale[id]*flex[i].x;
   a.lift[i]=amount*bendScale[id]*pitchWave[i].x;
  }
  view.stretch=elongate-.020f*extension.x*(1-hang);
  view.rim=cfg.outline?clamp(1.08f+.0135f*size,1.45f,2.65f):0;
  view.vines=(id==Bulb&&anim.type==Act::Happy)?.74f*smooth(.023f,.254f,f)*(1-smooth(.394f,.692f,f)):0.f;
  view.closed=fish&&(nap>1.17f||anim.type==Act::Dizzy);
  view.fire=time;
  if(id==Emolga){
   float eye=cycle((time+.541f*id)/4.12f);
   float blink=max(gestures.blink(id),smooth(.0f,.014f,eye)*(1-smooth(.019f,.037f,eye)));
   view.eyeClosure=max(smooth(.32f,1.04f,nap),max(blink,dizzy.down));
   view.smile=(anim.type==Act::Happy||anim.type==Act::Press)?weight:0;
  }
  if((id==Pika||id==Emolga)&&cfg.effects){
   view.charge=smooth(.33f,.93f,hang)*(1-roll);
   view.chargeAge=held;
  }
  if(id==Bulb||id==Snivy){
   view.snare=smooth(.039f,.96f,whip.x)*(1-roll);
  }
  if(id==Snivy)attack.apply(view,(1-roll)*(1-dizzy.hold));
  float sideStep=path.plant*(1-hang);
  a.step=sideStep;
  if(stepsOnGround(id)){
   float power=freeMotion*(1-roll);
   feet.apply(a,power);
   view.roll+=feet.sway.x*.038f*power;
   a.headRoll-=feet.sway.x*.031f*power;
   // Weight already rises on an uphill step. Use a smaller vertical
   // bounce there so lifting the rear paw doesn't double the climb.
   float slope=smooth(.036f,.27f,abs(path.arrivalLift-path.departureLift));
   float uphill=feet.walking()*slope*(1-ease(path.gripFloor));
   ground-=size*mix(.012f,.007f,uphill)*feet.bob.x*power;
  }
  float closeStep=approach.step(a,id,view.yaw)*(1-roll);
  if(stepsOnGround(id)){
   float launch=approach.active?approach.motion*(1-smooth(.68f,1.f,approach.phase)):0;
   // Pika finishes the approach on clip 461. Once latched, keep its
   // hind paws tucked even when the cursor accelerates or turns.
   float gaitWeight=mix(launch*(.58f-.31f*run),id==Pika?0.f:1.f,hang);
   float planted=carrying.apply(a,id,view.yaw,view.pitch,gaitWeight*(1-roll));
   ground-=size*.016f*planted;
  }
  if(fish){
   fishView(view,pace);
   a.slap=flop.x;
   view.pitch+=.038f*flop.x;
  }
  life.apply(view,id,freeMotion*(1-roll)*(1-.65f*path.plant));
  if(fish)a.fin+=.59f*smooth(.09f,.26f,-actionHeight.x)*(1-roll)*(1-dizzy.hold);
  if(id==Ember)breath.apply(view,freeMotion*(1-roll));
  if(optional(id)){
   float alert=1-smooth(0,.42f,nap);
   if(gestures.perched())alert=1-gestures.doze*(1-smooth(0,.94f,gestures.fade));
   float alive=(1-roll)*(1-dizzy.hold)*alert;
   float free=freeMotion*(1-roll),tipWave=time*4.9f;
   float t=cycle(time/6.16f)*6.16f;
   switch(id){
    case Piplup:{
     float flick=free*(at(t,2.62f,.27f)-at(t,2.89f,.22f));
     a.elbow[0].y-=.233f*max(0.f,flick);
     a.elbow[1].y+=.233f*max(0.f,-flick);
     a.headRoll+=.085f*free*sin(tipWave*.64f);break;}
    case Eevee:
     view.tailYaw+=alive*(.189f+.103f*hang+.182f*poke)*sin(6.1f*time+sin(2.1f*time));
     a.lift[1]+=.103f*alive*sin(6.1f*time-.37f);
     a.earPitch-=.247f*run*free;break;
    case Jirachi:
     view.headYaw+=free*(.113f-.076f*pace)*sin(tipWave*.43f);
     {
      float flow=(1-roll)*(1-dizzy.hold)*(1-smooth(0,1.28f,nap));
      if(anim.type==Act::Wake)flow*=smooth(0,.46f,f);
      for(int j=0;j<6;j++)a.lift[j]+=flow*.034f*sin(2.61f*time-.384f*j);
     }
     view.roll+=alive*.046f*hang*cos(6.4f*time);break;
    case Emolga:{
     glide.pose(a,(1-hang)*(1-roll)*(1-dizzy.hold));
     glide.jog(a,gait,beat.x,walking*free);
     float airborne=sat(glide.height.x)*(1-hang)*(1-roll)*(1-dizzy.hold);
     a.earPitch-=.241f*run*free;
     if(airborne>.005f){
      // The shadow stays on the ground as the glider rises.
      view.shadow=.49f*airborne;view.span=.255f-.045f*airborne;
      view.shade={0,.363f+glide.lift(bank.x)};
     }
     view.tailYaw+=alive*.187f*sin(tipWave);break;}
    case Snivy:
     for(int j=0;j<4;j++)a.curl[j]+=alive*.092f*sin(tipWave*.77f-.55f*j);
     a.headRoll+=free*.08f*sin(.42f*tipWave);break;
    case Rowlet:
     view.headYaw+=free*(.285f*path.glance+.439f*(at(t,2.63f,.30f)-at(t,3.55f,.33f)));
     a.headRoll+=free*(.21f*at(t,2.76f,.32f)-.147f*at(t,3.62f,.33f));break;
   }
  }
  response.apply(view,id,(1-roll)*(1-dizzy.hold)*(1-hang));
  float heldCharge=view.charge;
  float idleStrength=gestures.perched()?(1-hang)*(1-dizzy.hold):freeMotion;
  ground-=size*gestures.apply(view,id,cfg.effects,idleStrength*(1-roll));
  if(id==Eevee)riseStep.pose(a,pace);
  if(id==Piplup)a.flipperRoom=(1-hang)*(1-roll)*(1-dizzy.hold);
  float decorate=1-smooth(.02f,.98f,letter.u);
  view.play.weight*=decorate;
  view.charge=mix(heldCharge,view.charge,decorate);
  waiting.look(view,id,sat(busyBlend.x)*(1-.86f*pace)*(1-roll)*freeMotion,size,ground);
  if(id==Jirachi&&cfg.effects)view.crownLight=wheel.crown();
  if(roll>.00001f||wheel.active()){
   float angle=wheel.angle();
   rollPose(id,pose,view,roll,angle,wheel.bearing);
   if(!stepsOnGround(id))a.step*=1-roll;
   float bounce=sq(sin(angle*.5f));
   constexpr float groundLevel[]={.069f,.062f,-.041f,.034f,-.042f,.043f,.064f,.047f,-.024f,.028f,.047f,.008f};
   float toe=fish?.069f:id==Turtle?.021f:.016f;
   ground=mix(ground,size*(groundLevel[id]-toe*bounce),roll);
   stepNear*=1-roll;
  }
  // Enlarge only the companion, including its projected grip and floor
  // contact. Keep the marker, slider, chase distances and gallery fixed.
  if(id==Eevee||id==Jirachi||id==Emolga||id==Snivy)view.zoom*=1.10f;
  V target=footprint(size,stepNear,hang);
  if(fish||hovering(id))target.y+=ground;
  else target.y+=ground*hScale;
  anchor=dizzy.target+target;
  dizzy.apply(view,anchor,size,id,pose,dt);
  if(holding)placeGrip(dt);else gripping=false;
  anchor.y-=.017f*size*closeStep;
  constexpr float letGo=.182f;
  if(releaseTime<letGo){
   float u=releaseTime/letGo;
   V carry=releaseAt+releaseSpeed*(releaseTime/sqrt(1+sq(releaseTime/brakeTime)));
   // Carry a short arc of the wrist trajectory through the instant
   // of release. Dampen acceleration before the landing can overshoot.
   carry+=releaseAccel*(.5f*sq(releaseTime)*exp(-releaseTime/.018f));
   anchor=mix(carry,anchor,u*u*u*(10+u*(6*u-15)));
  }
  float padX=size*(fish?.60f:.55f)+2,padY=size*(nap>.9f?.56f:.545f)+2;
  if(id==Ember||id==Bulb||optional(id)){
   // When the paws or vines reach a display edge, let the live
   // contour position the whole pet instead of the walking margin.
   float release=smooth(.06f,.92f,gripWeight.x)*(1-roll);
   // The contour already fits at the grip. Restore the normal walking
   // margin with the return steps, not on the frame the wrists open.
   if(path.gripFloor>0){
    float remaining=path.movingHome?1-smooth(.17f,.95f,path.progress()):sat(path.attention);
    release=max(release,ease(path.gripFloor)*remaining);
   }
   padX*=1-release;padY*=1-release;
  }
  if(width(screen)>2*padX)anchor.x=clamp(anchor.x,screen.left+padX,screen.right-padX);
  if(fish){
   // Measure the unlifted support plane before screen clamping. At a
   // monitor edge a clipped hop must not push the shadow down instead.
   fishFloor=anchor.y-actionHeight.x*size*(1-roll)*(1-dizzy.hold)*(1-hang);
   if(height(screen)>2*padY)fishFloor=clamp(fishFloor,screen.top+padY,screen.bottom-padY);
  }
  if(height(screen)>2*padY)anchor.y=clamp(anchor.y,screen.top+padY,screen.bottom-padY);
  if(id==Snivy&&attack.active())attack.aim(view,anchor,size);
  if(dt>0){
   if(hasSpeed){
    V next=(anchor-priorAnchor)/dt;
    V accel=(next-anchorSpeed)*(2.f/max(.004f,sampleTime+dt));
    anchorAccel=accel/sqrt(1+accel.len2()/sq(270.f*size));
    anchorSpeed=next;
   }
   priorAnchor=anchor;hasSpeed=true;sampleTime=dt;
  }
 }
 R bounds(bool includeMarks=true)const{
  // Hands, vines and cheek effects are attached to the model. The only
  // graphics centred on the *current* hotspot are the pointer shapes.
  // A second, grip-sized envelope at the pointer used to snap off on
  // release while the character was already moving away.
  R r=around(anchor,drawSize()*1.32f+18);include(r,tip,14);
  if(includeMarks&&cfg.effects)for(auto& s:sparks)if(s.visibility>0)include(r,s.p,32);
  return r;
 }
 void paintContact(Paint& g)const;
 void paint(Paint& g,bool hardware=false,int slot=0);
};
}
