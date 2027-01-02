#pragma once
#include "render.hpp"
#include "forms.hpp"
#include "spring.hpp"
namespace trail {
// Both source loops translate the root and turn the tips through very
// large angles. The pursuit already supplies vertical motion and banking.
// Carry a single phase across the speed range, leaving a softer secondary
// wave on the tags and streamers, independent of the hardware marker.
struct HoverFlight {
 static void sample(const Rig& m,Pose& pose,float phase,float flight,float fast){
  if(flight<=.0001f)return;
  const bool cat=m.id==Mew;
  const auto& ref=forms(m.id).quiet;
  const int offset=cat?0:2;
  Pose glide;
  m.sample(glide,30,phase);
  m.sample(glide,100,cycle(phase+(cat?0.f:.09f)),fast);
  for(int j=0;j<m.nb;j++){
   float settle=j==2?.72f:j<=5?.46f:j>=50&&j<=61?.57f:j>=7&&j<=25?.33f:0.f;
   if(cat)settle=j==2?.43f:j<=6?.22f:j==26?.14f:j>=35?.11f:0.f;
   if(settle>0)glide[j]=mix(glide[j],mix(ref[offset][j],ref[offset+1][j],fast),settle);
   pose[j]=mix(pose[j],glide[j],flight);
  }
 }
};
// One flight loop for a flying start, a passing turn and a hover. Clip
// 100 includes a large side-to-side translation. Keep the membrane,
// foot tuck and banking, but trim root travel around the live support.
struct EmolgaFlight {
 Damped height,spread,stream,stride;
 float phase=.213f,continuity=0,runUp=0,brake=0;
 bool airborne=false;
 static void sample(const Rig& m,Pose& pose,float phase,float open,float fast=0){
  if(open<=.0001f)return;
  Pose soar;m.sample(soar,100,cycle(phase));
  // The source root is in centimetres, relative to a translated parent.
  // Dampen the sideways sway in a fast, straight glide.
  auto& root=soar[2].pos;
  root.x*=mix(.28f,.14f,fast);root.y=mix(32.f,root.y,mix(.38f,.22f,fast));
  for(int j=0;j<m.nb;++j)pose[j]=mix(pose[j],soar[j],open);
 }
 // A measured run on the ground, then push off. The threshold follows
 // pointer speed more closely than model size. A lagging support point
 // catching up with a stationary mouse cannot start another launch.
 static float footPhase(float gait,float rate){return cycle(gait-.020f*rate);}
 void tick(float dt,float size,float velocity,float activity,float still,float idle,float allow,float foot){
  // In 50 px units the two thresholds are 380 and 278 px/s.
  constexpr float takeoff=7.60f,landing=5.56f;
  float scale=size/(50.f+.26f*(size-50.f));
  float cursor=activity*scale,feet=velocity*scale;
  bool stopped=still>.026f||allow<.46f;
  if(idle>.45f)continuity=.32f;
  else continuity=max(0.f,continuity-dt);
  if(airborne){
   // Lower landing speed and a brief grace period at a reversal. The
   // cursor can be travelling fast while the feet change direction.
   brake=cursor<landing?brake+dt:0.f;
   if(stopped||brake>.061f){airborne=false;runUp=brake=0;}
  }else{
   bool push=!stopped&&cursor>takeoff&&feet>2.85f;
   constexpr float lastStep=.168f;
   runUp=clamp(runUp+dt*(push?1.f:-2.f),0.f,lastStep);
   // Let either hind paw land and start to drive backwards. Bound the
   // wait even on a display that skips the ideal contact sample.
   bool planted=cycle(foot*2-.07f)<.42f;
   bool launch=push&&runUp>=.103f&&(planted||runUp>=lastStep);
   // A glider interrupted in mid-air can carry straight on.
   bool drifting=continuity>0&&height.x>.57f&&cursor>landing;
   if(!stopped&&(launch||drifting))airborne=true;
  }
  float travel=airborne?1.f:0.f;
  float handoff=smooth(0,.19f,continuity)*smooth(1.5f,landing,cursor);
  float demand=sat(max(idle,max(handoff,travel))*allow);
  // Decelerate before folding the membrane. Keep the authored hover
  // separate from the speed-dependent pitch and the running stride.
  float speed=mix(feet,cursor,.77f);
  float level=.57f*smooth(7.f,15.f,speed)+.43f*smooth(12.f,24.f,speed);
  stream.to(level*travel*allow,level>stream.x?15.f:17.f,.99f,dt);
  height.to(demand,demand>height.x?(airborne?14.2f:16.5f):12.8f,.965f,dt);
  float catchAir=smooth(.0f,.87f,sat(height.x));
  spread.to(max(demand,catchAir),airborne?22.f:27.f,.975f,dt);
  stride.to(smooth(1.22f,7.3f,feet)*allow,30.f,.964f,dt);
  phase=cycle(phase+dt*(.412f+.37f*sat(stream.x)+.093f*travel));
 }
 float running()const{
  return sat(stride.x)*(1-smooth(0,.93f,spread.x));
 }
 // The fan is parented to the pelvis. Attenuate its inherited swing
 // in the hips' local space, leaving steering and the feet untouched.
 void steadyTail(Pose& pose,float walking,float rate)const{
  float w=.77f*walking*smooth(1.35f,4.25f,rate);
  if(w<.0001f)return;
  auto& mid=forms(Emolga).midStride;
  auto q=pose[29].rot;
  Quat undo={-q.x,-q.y,-q.z,q.w};
  pose[42].rot=mix(pose[42].rot,undo*mid[29].rot*mid[42].rot,w);
  for(int j=43;j<=48;j++)pose[j].rot=mix(pose[j].rot,mid[j].rot,w*.81f);
 }
 // Broaden the existing alternating paw contacts without resetting the
 // walk loop. Follow the same filtered key as the leg and counter-swing
 // the forepaws. The final step rolls the weight onto the toes.
 void jog(Articulation& a,float gait,float rate,float weight)const{
  float run=running()*weight;
  if(run<.0001f)return;
  float angle=tau*footPhase(gait,rate);
  float lean=.196f*run;
  a.glidePitch+=lean;
  a.headPitch-=.69f*lean;
  a.lift[0]-=.48f*lean;
  for(int j=0;j<2;++j){
   float step=(j?-1.f:1.f)*sin(angle);
   float up=sq(max(0.f,-step));
   // Compensate the forward paw for the downward arc of the hips.
   a.toe[j]+=Vec{0,.055f*step,.028f*up+.016f*max(0.f,-step)}*run;
   a.flex[j]-=.149f*step*run;
   a.arm[j].x-=.225f*step*run;
  }
 }
 float lift(float bank)const{
  float air=sat(height.x),fast=sat(stream.x);
  return air*(.419f+.121f*fast-.024f*bank+(.018f-.01f*fast)*sin(tau*phase*2.f));
 }
 // Local pitch on the pelvis puts the shoulders in front of the hips.
 // The head stays level and the tail trails behind, even on a turn.
 void pose(Articulation& a,float free)const{
  float air=sat(height.x)*sat(spread.x)*free,flat=sat(stream.x)*air;
  float flare=air*clamp(-height.v*.25f,-1.f,1.f);
  float pitch=.524f*flat-.097f*flare;
  a.glidePitch=pitch;
  a.neck-=.13f*pitch;
  a.headPitch-=.81f*pitch+.035f*air;
  a.lift[0]-=.196f*air+1.31f*pitch+.24f*max(.0f,flare);
  a.lift[1]-=.108f*air+.504f*pitch;
  a.lift[2]-=.217f*pitch;
  a.earPitch-=.19f*flat;
 }
};
// A sitting Eevee notices the real hotspot first. Its ground target
// follows only once the forelegs have taken the weight. There is no
// queue of mouse reports to replay, even on an immediate reversal.
struct SeatedStart {
 static constexpr float seconds=.248f;
 // Integrate a smooth speed pulse, ending at the real mouse speed.
 // Easing *position* over the shorter stand-up time doubled the first
 // running stride on quick flicks, especially on the smallest model.
 static constexpr float catchTime=.426f;
 static float advance(float t){
  constexpr float start=.101f,ramp=.117f,brake=.135f;
  constexpr float peak=(catchTime-.5f*brake)/(catchTime-start-.5f*(ramp+brake));
  auto integral=[](float x,float span){
   float u=sat(x/span);
   return span*u*u*u*(1-.5f*u)+max(0.f,x-span);
  };
  if(t<=start)return 0;
  if(t>=catchTime)return 1;
  return (peak*integral(t-start,ramp)-(peak-1)*integral(t-catchTime+brake,brake))/t;
 }
 V start{},prior{};
 float elapsed=1,depth=0,step=0,look=0,travel=0;
 int fore=2;bool pursuing=false;
 bool active()const{return elapsed<catchTime;}
 V guide(V goal,V& delta,float size,float dt,float seat,float facing,V feet,bool interrupt){
  // A new press can take over the pose but must not dump the whole
  // remaining distance into the pursuit spring as one mouse report.
  if(interrupt&&!active())return goal;
  if(!active()&&seat>.018f&&delta.len2()>.000001f){
   start=prior=goal-delta;depth=seat;elapsed=0;travel=look=0;pursuing=false;
   fore=delta.x*cos(facing)-delta.y*sin(facing)>0?2:3;
  }
  if(!active())return goal;
  elapsed=min(catchTime,elapsed+dt);
  float t=elapsed/seconds;
  float reach=smooth(.079f,.52f,(goal-start).len()/size);
  travel=follow(travel,reach,42.f,dt);
  float u=advance(elapsed/sqrt(depth));
  V guided=u>=1?goal:mix(start,goal,u);
  // A one-pixel nudge is enough to wake up. Do not turn that one
  // report into a sustained stroke that collapses the parking offset.
  if((goal-start).len()>max(1.5f,.058f*size))pursuing=true;
  delta=pursuing?guided-prior:V{};prior=guided;
  // Anticipate the first step, without trotting for sensor noise.
  step=depth*travel*smooth(.227f,.623f,t)*(1-smooth(.701f,1,t));
  V ray=goal-feet;
  float cross=cos(facing)*ray.x-sin(facing)*ray.y;
  float turn=clamp(cross/max(size*.29f,ray.len()),-1.f,1.f);
  look=follow(look,turn*reach,26.f,dt);
  return guided;
 }
 // One forepaw unloads as the hips rise. It reaches into the first
 // frame of the walking clip while the other pad supports the chest.
 float followStep()const{
  return depth*travel*smooth(.165f,.243f,elapsed)*(1-smooth(.284f,catchTime,elapsed));
 }
 void pose(Articulation& a,float pace)const{
  if(!active())return;
  float t=elapsed/seconds;
  float push=step*smooth(.32f,.66f,t);
  a.neckYaw+=.272f*look*(1-smooth(.652f,1.33f,t));
  a.toe[fore]+=Vec{fore==2?.012f:-.012f,-.036f,.051f}*push;
  a.flex[fore]-=.173f*push;
  a.earPitch-=.092f*step;
  // When the mouse crosses the chest, the next step is mostly a
  // pivot. Complete the opposing diagonal before yielding to the run.
  float other=followStep()*smooth(.194f,.277f,elapsed)*(1-smooth(.32f,.91f,pace));
  a.toe[5-fore]+=Vec{fore==2?-.013f:.013f,-.038f,.056f}*other;
  a.flex[5-fore]-=.176f*other;
  a.toe[fore-2]+=Vec{0,-.019f,.044f}*other;
 }
};
// One clock for a whole gesture. Stopping again rotates the order of
// short, long and signature movements. No queue survives an interruption.
struct IdleGestures {
 enum Kind { Notice, Play, Relax, Glance, Curious };
 Kind kind=Notice;
 int visit=0,next=0;
 float last=0,age=4,duration=1,fade=0,side=1;
 bool cancelling=false,parking=false,soaring=false,sitting=false;
 // Keep the choices across a cursor rebase, a portrait restart,
 // or a detour to another species. A short pause never takes a turn.
 unsigned classicNext=0;
 bool wishing=false,keepSeat=false;
 float doze=0;
 void restart(){
  auto order=classicNext;*this=IdleGestures{};classicNext=order;
 }
 static bool pairedPlay(int id){return id==Eevee||id==Jirachi;}
 bool nextVariant(int id){
  unsigned bit=1u<<(id-Eevee);
  classicNext^=bit;
  return (classicNext&bit)!=0;
 }
 bool perched()const{return keepSeat&&active();}
 // Preview and desktop use the same hand and tag animation.
 float previewWeight(int id,float normal)const{
  return (id==Eevee&&sitting)||(id==Jirachi&&wishing)?1.f:normal;
 }
 // Spend the extra time in the head bow, keeping the original entry,
 // release, shooting star speed and return. Both joins are C1 smooth.
 static constexpr float prayerLength=3.18f,prayerHold=1.23f;
 float phase()const{
  if(wishing){
   float hold=smooth(.47f,1.281f+prayerHold,age);
   return sat((age-prayerHold*hold)/prayerLength);
  }
  if(!sitting)return sat(age/duration);
  // Preserve the original entry speed. Only the relaxed middle beat
  // stretches out. The looping portrait needs an exit of its own.
  if(age<1.06f)return age/3.52f;
  float t=.30113636f+.372f*smooth(1.06f,5.17f,age);
  if(!keepSeat)t+=(1-.67313636f)*smooth(5.17f,duration,age);
  return t;
 }
 float seated()const{
  if(!sitting||!active())return 0;
  float out=keepSeat?smooth(.012f,.904f,fade):smooth(duration-.89f,duration-.09f,age);
  if(!keepSeat)out=1-(1-out)*(1-ease(fade));
  return smooth(.11f,.897f,age)*(1-out);
 }
 // These strips have negligible thickness. Keep the broad side
 // visible as the source clip folds them away from the camera.
 static void relaxStreamers(Pose& pose,float mixIn=.708f){
  const auto& calm=forms(Jirachi).quiet[1];
  for(int j=50;j<=61;j++)pose[j]=mix(pose[j],calm[j],mixIn);
 }
 // Pose the same rig in the live cursor and in both previews. Do it
 // before the stride, eyelids, clicks and wheel so they can take over.
 void prepare(const Rig& m,Pose& q,bool portrait=false)const{
  if(active()&&kind==Glance&&pairedPlay(m.id)){
   float t=phase();
   m.sample(q,portrait?560:10,t,(1-ease(fade))*(portrait?.67f:1.f)*smooth(0,.16f,t)*(1-smooth(.74f,.99f,t)));
  }
  if(m.id==Jirachi)relaxStreamers(q,.56f);
  if(!active())return;
  if(m.id==Eevee&&sitting){
   float depth=seated();
   float tail=(1-ease(fade))*smooth(.022f,.787f,age);
   if(!keepSeat)tail*=1-smooth(duration-1.07f,duration,age);
   if(depth+tail>.00001f)forms(Eevee).sit(q,depth,tail,m.nb);
   // Stay on the same supports as the eyes close, no prone wake clip.
   if(doze>0)m.sample(q,281,.35f,doze*(1-smooth(.01f,.46f,fade)),2);
  }else if(m.id==Jirachi&&wishing){
   float t=phase();
   float close=(1-ease(fade))*smooth(.026f,.226f,t)*(1-smooth(.40f,.594f,t));
   if(close>.00001f){
    const auto& wish=forms(Jirachi).quiet.front();
    for(int i:{39,40,41,45,46,47})q[i]=mix(q[i],wish[i],close);
   }
  }
 }
 float glide()const{
  if(!soaring||!active())return 0.f;
  float t=age/duration;
  return (1-ease(fade))*smooth(.054f,.232f,t)*(1-smooth(.677f,.895f,t));
 }
 // Use the live flight rig in the portrait as well. The preview leaves
 // extra space above the ears and pins its shadow to the stage.
 float glidePreview(const Rig& m,Pose& q,float weight=1)const{
  float open=glide()*weight;
  if(open<.0001f)return 0;
  float phase=.194f+.484f*age;
  EmolgaFlight::sample(m,q,phase,open);
  return open*(.199f+.016f*sin(2*tau*phase));
 }
 bool active()const{return (keepSeat||age<duration)&&fade<1;}
 bool needsFullRate()const{
  // Slow breathing and looking around stay at the normal idle cadence.
  // Reserve the full display clock for contacts, quick bursts and exits.
  if(!active())return false;
  if(sitting)return cancelling||age<1.25f||(!keepSeat&&age>duration-1.13f);
  return cancelling||soaring||(kind==Play&&age>.17f*duration&&age<.89f*duration);
 }
 static constexpr float period=10.55f;
 static Kind choice(int n,int slot){
  constexpr Kind pattern[][3]={{Notice,Play,Relax},{Curious,Glance,Relax},
    {Play,Curious,Notice},{Notice,Relax,Play},{Relax,Play,Curious},{Notice,Glance,Curious}};
  return pattern[n%6][slot];
 }
 Kind pick(int id,int slot)const{
  if(!pairedPlay(id))return choice(visit,slot);
  // Both variants get the same reliable middle slot. Keep the earlier
  // ear, paw, reach, stretch and look-around clips on either side.
  constexpr Kind sequence[][3]={{Notice,Play,Relax},{Curious,Play,Glance},
    {Relax,Play,Curious},{Notice,Play,Curious},{Glance,Play,Relax},{Curious,Play,Notice}};
  return sequence[visit%6][slot];
 }
 bool allowGlance(int id)const{return id==Ember||pick(id,1)==Glance;}
 void tick(int id,float idle,float dt,bool free,bool portrait=false,bool walkingHome=false,float nap=0){
  if(active()){
   if(!cancelling||!sitting)age+=dt;
   if(!free)cancelling=true;
   if(cancelling)fade=min(1.f,fade+dt/(sitting?SeatedStart::seconds:.145f));
   else if(keepSeat)doze=smooth(.06f,1.37f,nap);
  }
  if(idle<last){
   if(last>1.02f)visit=(visit+1)%30;
   last=0;next=0;parking=false;
   if(active())cancelling=true;
  }
  // Lead the first gesture off the same beat after a walk. A wider
  // resting distance may need another step, but should never change
  // the phase of a flying companion's bob once it has landed.
  if(next==0&&walkingHome)parking=true;
  const float start[]={parking?2.01f:.79f,3.45f,7.55f};
  while(next<3){
   int j=next;
   float cue=start[j]+(parking&&j==0?.013f:.048f)*((visit*7+id*3+2*j)%6);
   if(idle<cue)break;
   // The return walk can finish after the first cue. Let the character
   // settle, then start from the opening pose. Never jump into the
   // middle of a missed gesture or queue one for the next pause.
   float grace=portrait?.13f:j==0?1.43f:1.10f;
   if(id==Jirachi&&wishing&&j==2)grace=max(grace,.86f);
   if(idle-cue>grace){++next;continue;}
   if(!free||active())break;
   ++next;
   // Leave space for the dragon's existing fire breath on the desktop.
   if(id==Ember&&j==1&&!portrait)continue;
   kind=pick(id,j);
   if(kind==Glance&&!pairedPlay(id))continue;
   if(id==Ember&&!portrait&&kind==Play)kind=Curious;
   side=(visit+j+id)%2?-1.f:1.f;
   duration=(kind==Notice?1.63f:kind==Play?2.46f:2.07f)+.031f*((visit+id+j)%4);
   // Alternate the original stretch with a longer in-place glide.
   // On subsequent stops the glide can come first or follow a spark.
   soaring=id==Emolga&&kind==Relax&&nextVariant(id);
   if(soaring)duration=2.61f;
   sitting=wishing=keepSeat=false;doze=0;
   if(kind==Play&&pairedPlay(id)){
    bool fresh=nextVariant(id);
    sitting=id==Eevee&&fresh;
    wishing=id==Jirachi&&fresh;
    if(wishing)duration=prayerLength+prayerHold;
    if(sitting){
     keepSeat=!portrait;duration=6.52f;
     // No late gesture can make a seated companion stand up.
     next=3;
    }
   }
   age=idle-cue<dt?max(0.f,idle-cue):0;fade=0;cancelling=false;
  }
  last=idle;
 }
 // The lids close on the second paw stroke, a bubble popping, or
 // the end of a stretch. Only the eyelid track is sampled.
 float blink(int id)const{
  if(!active()||id==Karp)return 0;
  float beat=0,span=.056f;
  if(id==Jirachi&&wishing){
   float t=phase();
   // The last part of the sleep morph buries the eyelashes under
   // the face. Stop at the narrow closed arc for this longer blink.
   return .82f*(1-ease(fade))*smooth(.117f,.166f,t)*(1-smooth(.392f,.451f,t));
  }
  if(sitting){beat=.961f/duration;span=.093f;}
  else if(kind==Curious&&(id==Pika||id==Eevee||id==Rowlet||id==Emolga)){
   beat=.515f;span=.085f;
  }else if(kind==Play&&(id==Turtle||id==Piplup))beat=id==Turtle?.811f:.682f;
  else if(kind==Relax&&(id==Mew||id==Jirachi||id==Ember||id==Pika)){
   beat=.428f;span=.107f;
  }else if(kind==Notice&&(id==Bulb||id==Emolga))beat=.535f;
  else return 0;
  float x=age-beat*duration;
  return (1-ease(fade))*smooth(-span,0,x)*(1-smooth(.025f,span+.051f,x));
 }
 // Return the lift as a fraction of the pet size. Only floating rigs and
 // the little fish's tail slap leave the support plane.
 float apply(View& v,int id,bool effects,float weight=1)const{
  if(id==Piplup)v.detail.flipperRoom=1;
  if(!active()||weight<=.0001f)return 0;
  float t=phase();
  float w=weight*(1-ease(fade))*smooth(0,.085f,t)*(1-smooth(.835f,1.f,t));
  if(w<.0001f)return 0;
  const float s=side;
  int lead=s>0?0:1;
  auto& d=v.detail;
  auto pulse=[&](float centre,float radius){return w*at(t,centre,radius);};
  auto arc=[&](float a,float b,float c,float e){
   return w*smooth(a,b,t)*(1-smooth(c,e,t));
  };
  auto wave=[&](float cycles,float delay=0.f){
   return sin(tau*(cycles*t-delay));
  };
  auto wings=[&](float reach,float open,float elbow,float offset=0.f){
   for(int j=0;j<2;j++){
    float sign=j?-1.f:1.f;
    d.arm[j]+=Vec{-reach,-sign*open,sign*offset};
    d.elbow[j]+=Vec{-.28f*reach,-sign*elbow,0};
   }
  };
  auto paw=[&](int leg,float up,float forward){
   d.toe[leg]+=Vec{.13f*up*(leg%2?-1.f:1.f),-forward,up};
   d.flex[leg]-=up*3;
  };
  auto wag=[&](int links,float swing,float pace,float tilt){
   for(int j=0;j<links;j++){
    float a=t-.033f*j;
    float beat=sin(tau*(a*pace-.06f));
    d.curl[j]+=s*swing*beat/(1+.32f*j);
    d.lift[j]+=tilt*(.62f+.38f*cos(tau*a*pace))/(1+.35f*j);
   }
  };
  float settle=arc(.012f,.257f,.60f,.941f);
  float draw=pulse(.175f,.103f),hit=pulse(.367f,.089f),echo=pulse(.548f,.085f);
  float peek=arc(.14f,.35f,.49f,.745f);
  float relax=pulse(.744f,.132f),rise=arc(.08f,.375f,.53f,.863f);
  float lift=0;
  if(effects&&kind==Play&&(!sitting||age<2.f))v.play={w,t,s,wishing};
  if(sitting&&id==Eevee){
   // The haunches take the weight. The ear tips and the end of the
   // tail finish moving after contact, then lead the return to standing.
   float down=seated(),sit=weight*down;
   float land=pulse(.264f,.082f),look=arc(.323f,.49f,.556f,.703f);
   // A held pose must not contain the beginning of the portrait's
   // standing-up lean. Start that beat at zero on real mouse input.
   float forward=keepSeat?0.f:pulse(.742f,.114f)*smooth(5.17f,5.48f,age);
   if(cancelling)forward+=w*smooth(0,.263f,fade)*(1-smooth(.27f,.73f,fade));
   float tip=pulse(.557f,.071f);
   float sleepy=sit*doze*(1-smooth(.002f,.72f,fade));
   float breath=sin(2.017f*age-.97f);
   float rest=sit*smooth(1.95f,3.75f,age);
   d.headPitch+=rest*.026f*breath+sleepy*(.349f-.047f*breath);
   d.headRoll+=sleepy*.088f*s;
   d.earPitch+=.132f*sleepy-.091f*forward;
   d.earBend+=.205f*sleepy+.036f*rest*sin(2.017f*age-1.52f);
   d.flick[1-lead]+=.097f*rest*at(fmod(age,6.04f),4.51f,.15f);
   d.breathe+=.024f*rest*breath;
   v.tailYaw*=1-.79f*down;
   v.tailLift*=1-.8f*down;
   v.roll*=1-.95f*down;
   for(int j=0;j<2;j++){
    d.toe[2+j]=d.toe[2+j]*(1-down);
    d.flex[2+j]*=1-down;
   }
   for(int j=0;j<3;j++){
    d.curl[j]*=1-.8f*down;d.lift[j]*=1-.87f*down;
   }
   d.lift[1]+=.063f*land+.037f*forward;
   d.curl[1]+=.108f*sit*wave(1.77f,.38f);
   d.curl[2]+=.162f*sit*wave(1.77f,.495f)+.041f*rest*sin(age*2.207f);
   d.breathe+=.021f*sit*wave(2.32f);
   d.headPitch+=.161f*land-.074f*look+.207f*forward-.065f*pulse(.938f,.052f);
   d.headRoll+=s*(.155f*look-.042f*forward);
   // Carry the seated gaze at the neck. The normal follow turn
   // also twists the rib cage, which would slide both planted pads.
   d.neckYaw+=down*v.headYaw+s*.17f*look;
   v.headYaw*=1-down;
   d.earPitch+=.153f*land-.106f*look-.12f*forward;
   d.earBend+=.166f*pulse(.303f,.071f)-.081f*pulse(.817f,.066f);
   d.flick[lead]+=.247f*tip-.091f*pulse(.624f,.054f);
   d.after[lead]+=.18f*pulse(.589f,.054f);
   v.contact=sit;v.floorZ=-themes[id].center;
   v.shadow=.405f*sit;v.span=.282f;v.shade={.016f,.353f};
   return 0;
  }
  if(kind==Notice){
   switch(id){
    case Pika:{ // Listen, turn one ear, then touch the same cheek.
     d.flick[lead]+=.39f*draw-.13f*hit;
     d.after[lead]+=.18f*pulse(.235f,.089f);
     v.headYaw+=s*.258f*settle;d.headRoll+=s*.153f*peek;
     d.arm[lead]+=Vec{-1.19f*peek,-.063f*peek,-s*.14f*peek};
     d.elbow[lead].x-=.55f*peek+.19f*(hit+echo);
     v.tailYaw-=s*.25f*relax;break;
    }
    case Turtle: // Raise a paw, two short waves and a nod.
     d.arm[lead]+=Vec{-1.49f*settle,-s*.354f*settle,.17f*s*peek};
     d.elbow[lead].y+=s*.49f*peek*wave(3.5f);
     d.headRoll-=s*.19f*peek;d.headPitch+=.157f*relax;
     d.lift[0]+=.28f*hit;break;
    case Bulb: // Nose low, two sniffs. Keep all but one forefoot planted.
     d.breathe+=.078f*rise;d.headPitch+=.242f*rise+.087f*(hit+echo);
     v.headYaw+=s*(.21f*settle-.18f*relax);
     d.flick[1-lead]+=.36f*echo;paw(lead+2,.053f*hit,.024f*peek);break;
    case Ember: // A look towards the tail and a little question mark.
     v.headYaw+=s*.75f*settle;d.headRoll-=s*.195f*peek;
     d.neck-=.12f*rise;d.arm[lead].x-=.44f*hit;
     v.tailYaw-=s*.61f*rise;wag(5,.104f*relax,2,.135f*rise);break;
    case Mew: // A sideways bob, with the feet and tail trailing.
     d.headRoll+=s*(.39f*rise-.083f*relax);v.roll-=s*.141f*peek;
     wings(.31f*rise,.45f*settle,.16f*peek);
     wag(7,.12f*settle,1.24f,.162f*rise);lift=.068f*rise-.015f*relax;break;
    case Karp:
     d.slap+=.48f*hit-.33f*echo+.10f*relax;d.fin+=.65f*settle*wave(3.2f);
     v.tailYaw+=.227f*(draw-echo);lift=.023f*hit;break;
    case Piplup: // Offer the outer edge of the flipper, then a proud step.
     // The shoulder pivot is deep inside the collar. Lead with the
     // head, leave the shoulder low, and lift from the outer hinge.
     d.breathe-=.087f*settle;d.headPitch-=.145f*rise-.071f*relax;
     d.headRoll-=s*.155f*settle;
     d.arm[lead].z-=s*.197f*settle;
     d.elbow[lead].y-=s*(1.10f*rise+.19f*hit+.16f*echo);
     d.elbow[lead].z-=s*.22f*peek;
     paw(lead,.064f*relax,.032f*relax);break;
    case Eevee: // Follow a sound from ear to ear, nose working.
     d.flick[lead]+=.43f*draw;d.flick[1-lead]+=.29f*hit;
     v.headYaw+=s*(.5f*settle-.171f*relax);
     d.headRoll+=s*.252f*peek;d.headPitch+=.084f*(hit+echo);
     wag(3,.275f*rise,2.16f,.11f*peek);break;
    case Jirachi: // A half bow. The streamers arrive a beat later.
     d.headPitch+=.275f*rise;d.earTilt+=s*.149f*peek;
     wings(.62f*rise,.19f*settle,.13f*echo);
     wag(6,.134f*settle,.97f,.153f*relax);lift=-.068f*rise+.032f*relax;break;
    case Emolga: // Peek from behind one lifted wing.
     d.flick[lead]+=.32f*(draw+echo);
     d.arm[lead]+=Vec{-1.29f*rise,-s*.30f*peek,-s*.29f*rise};
     d.elbow[lead].x-=.69f*peek;d.headRoll-=s*.21f*peek;
     v.headYaw+=s*.19f*relax;v.smile=max(v.smile,peek);break;
    case Snivy: // A slightly aloof chin tilt and a sharp tail flick.
     d.headPitch-=.24f*rise;v.headYaw+=s*(.39f*peek-.055f*relax);
     d.chest-=.087f*settle;wag(4,.192f*peek,1.84f,.116f*relax);
     d.arm[lead].x-=.355f*hit;break;
    case Rowlet: // Look to one side and cock the head.
     v.headYaw+=s*(1.065f*settle-.158f*relax);
     d.headRoll+=s*(.447f*peek-.078f*relax);
     d.headPitch-=.112f*hit;paw(lead,.035f*draw,.013f*draw);break;
   }
  }else if(kind==Play){
   switch(id){
    case Pika:case Emolga:{
     const bool mouse=id==Pika;
     // Gather the arms, release a double spark, then shake the ears.
     float spark=pulse(.353f,.076f)+.75f*pulse(.566f,.069f);
     d.breathe+=.108f*draw-.081f*spark;
     d.earPitch+=.193f*draw-.265f*spark;
     d.earBend+=.183f*(pulse(.407f,.071f)+pulse(.624f,.069f));
     d.headPitch+=.145f*draw-.161f*spark;
     d.headRoll+=s*.14f*relax;
     if(mouse){
      wings(.934f*rise-.28f*spark,.125f*spark,.109f*rise,-.16f*rise);
      v.tailLift+=.23f*spark;wag(3,.124f*relax,2,.116f*peek);
     }else{
      wings(.152f*peek,.78f*rise+.226f*spark,.214f*settle);
      v.tailYaw+=s*(.33f*peek-.223f*relax);v.smile=max(v.smile,peek);
     }
     if(effects){
      v.charge=max(v.charge,arc(.206f,.314f,.601f,.699f));
      v.chargeAge=age-.093f*duration-.275f;
     }
     break;
    }
    case Turtle:case Piplup:case Karp:{
     // Blow, watch the bubbles float up, then blink at the last pop.
     float blow=pulse(.299f,.082f)+.69f*pulse(.455f,.083f);
     if(id==Karp){
      d.slap+=.324f*blow-.229f*relax;d.fin+=.73f*rise*wave(4.1f);
      d.headPitch-=.095f*blow;lift=.018f*blow;break;
     }
     d.headPitch+=.131f*draw-.144f*blow-.321f*arc(.42f,.651f,.745f,.95f);
     v.headYaw-=s*.211f*relax;d.headRoll+=s*.163f*relax;
     if(id==Piplup){
      d.breathe-=.101f*blow;
      wings(.045f*rise,.057f*rise,.296f*rise+.251f*blow+.134f*relax);
     }else{
      d.arm[lead].x-=.79f*relax;d.arm[1-lead].x-=.29f*peek;
      wag(2,.113f*rise,1.64f,.251f*relax);
     }
     break;
    }
    case Bulb:case Snivy:case Rowlet:{
     // A little gust gathers, then gaze and appendages trail the leaves.
     float track=arc(.21f,.372f,.732f,.899f);
     float watch=s*track*wave(1.24f,.31f);
     if(id==Bulb){
      d.headPitch+=.154f*draw-.19f*hit+.093f*relax;
      d.breathe+=.078f*draw-.062f*hit;
      d.bud+=Vec{.11f*draw-.153f*echo,.096f*watch,.261f*watch};
      d.headRoll+=.167f*watch;v.headYaw+=.341f*watch;
      d.flick[lead]+=.33f*echo;d.flick[1-lead]+=.317f*hit;
      paw(lead+2,.041f*relax,.025f*relax);
     }else if(id==Snivy){
      d.chest+=.128f*(draw-hit);v.headYaw+=.334f*watch;
      d.headPitch-=.187f*hit;d.headRoll+=.094f*watch;
      v.tailYaw+=s*(.52f*draw-.53f*hit+.185f*echo);
      wag(4,.119f*track,1.31f,.094f*rise);wings(.34f*peek,.32f*rise,.075f*rise);
     }else{
      float beat=rise*(.78f+.215f*wave(3.18f,.14f));
      wings(.03f*peek,.26f*beat,1.03f*beat);
      v.headYaw+=.842f*watch;d.headRoll-=.211f*watch;
      d.headPitch+=.21f*draw-.13f*hit;
     }
     break;
    }
    case Jirachi:{
     if(!wishing){
      // The original two-arm flourish and three orbiting glints.
      wings(.87f*rise,-.17f*peek,-.21f*peek,-.93f*rise);
      d.headPitch+=.211f*peek-.19f*relax;v.roll+=s*.13f*peek;
      d.earTilt+=.113f*relax;wag(6,.147f*rise,1.13f,.17f*relax);
      lift=-.047f*draw+.078f*arc(.24f,.57f,.67f,.933f);break;
     }
     // Bow into the palms, open on the flash and follow the single
     // falling star. The two long streamers trail the upward beat.
     float bow=arc(.018f,.216f,.354f,.515f);
     float open=arc(.431f,.591f,.623f,.837f);
     float watch=arc(.436f,.604f,.771f,.97f);
     // Let the crown face the viewer while the two suspended strips
     // unfurl. The chin leads out of the bow to watch the star depart.
     float gather=arc(.018f,.218f,.37f,.603f);
     v.yaw-=.87f*sin(v.yaw)*gather;
     v.headYaw*=1-.79f*gather;
     d.tagSpread=gather;
     wings(.28f*open,.916f*open,.246f*open,.11f*open);
     d.headPitch+=.219f*bow-.274f*open+.182f*pulse(.794f,.131f);
     d.headRoll-=.134f*watch;v.headYaw-=.40f*watch;
     v.roll+=.055f*bow-.099f*watch;
     // Allow the blue wish tag to hang forward as the head dips.
     d.earPitch-=.077f*bow+.128f*open;
     d.earTilt+=.119f*watch;
     wag(6,.091f*settle,1.24f,.178f*open);
     lift=-.038f*bow+.077f*arc(.352f,.54f,.61f,.905f);
     v.play.lift=lift;
     break;
    }
    case Mew:
     v.roll+=s*.21f*rise*wave(1.20f);d.headRoll-=s*.21f*peek;
     v.headYaw+=s*.442f*rise*wave(1.13f);
     wings(.41f*draw,.76f*rise,.26f*peek);
     wag(7,.232f*rise,.994f,.245f*rise);lift=.096f*rise-.034f*relax;break;
    case Eevee: // A play bow and alternating paws. The rear feet stay put.
     d.breathe+=.157f*rise;d.chest+=.153f*rise;d.headPitch-=.119f*rise;
     paw(lead+2,.092f*hit,.083f*hit);paw(3-lead,.096f*echo,.081f*echo);
     d.earPitch-=.162f*rise;d.earBend+=.119f*relax;
     wag(3,.37f*settle,3.24f,.172f*rise);d.headRoll+=s*.165f*relax;break;
    case Ember:
     d.breathe+=.115f*rise;d.headPitch-=.234f*rise;
     d.jaw+=.41f*rise;wag(5,.172f*rise,1.27f,.085f*rise);break;
   }
  }else if(kind==Curious){
   // A second stop calls up a quieter bit of behaviour. The head
   // notices something first, then a paw, flipper or ear follows.
   float check=arc(.258f,.438f,.545f,.791f);
   float tap=pulse(.486f,.069f),answer=pulse(.655f,.059f);
   switch(id){
    case Pika: // Head down, rub the nose with the back of one paw.
     d.headPitch+=.231f*settle;d.headRoll-=s*.211f*check;
     d.arm[lead]+=Vec{-1.41f*check,.13f*s*peek,-s*.25f*check};
     d.elbow[lead]+=Vec{-.527f*check,.247f*s*check*wave(4.1f),0};
     d.earTilt+=s*.18f*rise;d.flick[1-lead]+=.34f*answer;v.tailYaw+=s*.19f*relax;break;
    case Turtle: // Peek into the shell and tiptoe once.
     v.headYaw-=s*.685f*settle;d.headPitch+=.184f*rise;
     d.arm[lead].y-=s*.55f*peek;d.arm[1-lead].x-=.48f*peek;
     paw(lead,.048f*answer,.019f*answer);
     v.tailYaw+=s*.485f*check;d.lift[0]+=.34f*tap;break;
    case Bulb: // Shake a bead of dew off the bud, ears a beat later.
     d.bud+=Vec{.104f*rise,s*.185f*check*wave(3.55f),s*.226f*check};
     d.breathe+=.055f*draw-.054f*tap;
     v.headYaw-=s*.33f*settle;d.headRoll+=s*.18f*check;
     d.flick[lead]+=.29f*tap;d.flick[1-lead]+=.411f*answer;break;
    case Ember: // Inspect the claws and flex the opposite hand.
     v.headYaw+=s*.37f*peek;d.headPitch+=.294f*rise;d.neck+=.104f*check;
     d.arm[lead].x-=1.012f*settle;d.elbow[lead].x-=.493f*check;
     d.arm[1-lead].x-=.291f*(tap+answer);d.jaw+=.092f*tap;
     wag(5,.091f*rise,1.1f,.105f*relax);break;
    case Mew: // Tilt weightlessly to peek under a hand.
     d.arm[lead].x-=1.172f*settle;d.elbow[lead].x-=.472f*check;
     v.roll+=s*.241f*rise;d.headRoll-=s*.45f*check;
     d.headPitch+=.27f*peek;v.headYaw-=s*.31f*relax;
     wag(7,.205f*settle,1.14f,-.13f*check);lift=.048f*draw-.043f*check;break;
    case Karp: // One impatient fin tap followed by two little ripples.
     d.fin+=.59f*draw-.45f*hit+.31f*answer;
     d.slap+=.22f*tap+.135f*relax;
     v.tailYaw+=s*(.352f*peek-.216f*relax);lift=.012f*tap;break;
    case Piplup: // Waddle without leaving the footprint.
     d.headRoll+=s*.21f*(draw-tap);v.headYaw-=s*.258f*check;
     paw(lead,.058f*draw,.028f*draw);paw(1-lead,.05f*tap,.018f*tap);
     d.elbow[lead].y-=s*.42f*peek;d.elbow[1-lead].y+=s*.415f*answer;
     d.breathe-=.087f*relax;break;
    case Eevee: // Rub the muzzle against a raised paw, flick the ear.
     d.breathe+=.135f*rise;d.chest+=.095f*settle;
     d.headPitch+=.236f*rise+.086f*(tap+answer);
     d.headRoll+=s*.292f*check;v.headYaw+=s*.227f*rise;
     paw(lead+2,.094f*check,.053f*check);
     d.earPitch+=.204f*rise;d.flick[1-lead]+=.46f*relax;
     wag(3,.128f*settle,1.41f,.164f*peek);break;
    case Jirachi: // Let a wish tag catch the breeze, then reach for it.
     d.earTilt+=s*.204f*settle;d.earBend+=.224f*draw-.126f*tap;
     v.headYaw+=s*.377f*peek;d.headRoll-=s*.18f*check;
     d.arm[lead].x-=1.14f*check;d.elbow[lead].x-=.32f*answer;
     wag(6,.146f*rise,1.25f,.141f*relax);lift=.067f*check;break;
    case Emolga: // Pat both cheeks, opening the wings a beat apart.
     wings(1.155f*rise,.12f*rise,.068f*check,-.21f*rise);
     d.elbow[lead].x-=.506f*tap;d.elbow[1-lead].x-=.52f*answer;
     d.headRoll+=s*.142f*(tap-answer);d.earBend+=.295f*relax;
     v.tailYaw-=s*.382f*settle;v.smile=max(v.smile,check);break;
    case Snivy: // Look down the nose and balance on one foot.
     d.chest+=.123f*rise;d.headPitch+=.23f*settle-.142f*relax;
     v.headYaw-=s*.287f*peek;d.headRoll+=s*.156f*check;
     paw(lead,.036f*tap,.046f*tap);d.arm[1-lead].y+=s*.49f*rise;
     v.tailYaw+=s*.407f*peek;wag(4,.143f*check,1.37f,.145f*relax);break;
    case Rowlet: // Check the leaf bow tie and fluff the breast.
     d.headPitch+=.43f*rise+.079f*(tap+answer);
     v.headYaw+=s*.273f*peek;d.headRoll-=s*.143f*check;
     wings(.351f*rise,.048f*rise,.163f*rise,-.13f*rise);
     d.breathe+=.087f*draw-.092f*relax;break;
   }
  }else if(kind==Relax){
   switch(id){
    case Pika:
     wings(.54f*rise,.78f*rise,.214f*settle);d.earPitch-=.268f*rise;
     d.earBend+=.144f*relax;d.headPitch-=.243f*rise;
     v.tailYaw+=s*.334f*peek;d.headRoll+=s*.158f*relax;break;
    case Turtle:
     // A shoulder roll, with both hands making a swimming stroke.
     d.paddle+=.43f*rise*wave(1.84f);wings(.817f*rise,.68f*rise,.155f*echo);
     d.headPitch-=.25f*rise;d.headRoll+=s*.15f*relax;break;
    case Bulb:
     d.headRoll+=s*.237f*rise*wave(1.93f);v.headYaw+=s*.32f*rise*wave(1.93f,.075f);
     d.flick[0]+=.23f*hit;d.flick[1]+=.238f*echo;
     d.breathe-=.104f*relax;break;
    case Ember:
     wings(.33f*rise,.627f*rise,.29f*settle);
     d.jaw+=.196f*peek;d.headPitch-=.274f*rise;d.chest-=.10f*rise;
     v.tailYaw+=s*.415f*relax;wag(5,.096f*peek,1.35f,.129f*rise);break;
    case Mew:
     wings(.74f*rise,1.04f*rise,.43f*peek);d.headPitch-=.24f*rise;
     d.headRoll+=s*.22f*relax;wag(7,.167f*rise,.79f,.237f*rise);lift=.045f*peek;break;
    case Karp:
     d.slap+=.723f*hit-.56f*echo+.32f*relax;d.fin+=.84f*rise;
     v.tailYaw+=.31f*rise*wave(1.9f);lift=.037f*hit;break;
    case Piplup:
     // Preen one flipper, shake out the feathers, straighten up.
     v.headYaw+=s*.571f*settle;d.headPitch+=.267f*rise+.127f*(hit+echo);
     d.arm[lead].z-=s*.23f*rise;
     d.elbow[lead].z-=s*.55f*rise;
     d.elbow[lead].y-=s*(.33f*rise+.205f*peek);
     d.headRoll+=.117f*relax*wave(4.2f);break;
    case Eevee:
     d.headPitch+=.332f*rise+.081f*(hit+echo);v.headYaw+=s*.292f*rise;
     d.earPitch+=.275f*peek;d.flick[1-lead]+=.312f*relax;
     paw(2+lead,.047f*hit,.042f*hit);v.tailYaw+=s*.306f*relax;break;
    case Jirachi:
     wings(.168f*rise,.947f*rise,.214f*echo);d.headRoll+=s*.25f*rise;
     d.earTilt-=s*.22f*relax;v.roll-=s*.149f*settle;
     wag(6,.127f*rise,1.31f,.138f*rise);lift=.072f*peek;break;
    case Emolga:
     if(soaring){
      float sail=glide()*weight;
      float spring=pulse(.085f,.076f),touch=pulse(.912f,.073f);
      d.breathe+=.14f*spring+.132f*touch;
      d.headPitch+=.137f*spring-.103f*sail+.119f*touch;
      v.roll+=s*.092f*sail*wave(1.41f,.09f);
      v.headYaw-=s*.221f*sail*wave(.89f);
      d.earPitch-=.178f*sail;
      v.tailYaw-=s*.268f*sail*wave(1.49f,.13f);
      v.smile=max(v.smile,sail*peek);
      lift=-.021f*spring-.016f*touch;
     }else{
      wings(.13f*rise,.96f*rise,.13f*rise);d.earPitch-=.23f*peek;
      v.roll+=s*.105f*rise*wave(1.21f);v.tailYaw-=s*.393f*peek;
      d.headRoll+=s*.213f*relax;
     }
     break;
    case Snivy:
     v.headYaw-=s*.91f*rise;d.headRoll+=s*.19f*peek;
     d.headPitch+=.15f*peek-.156f*relax;
     v.tailYaw+=s*.54f*rise;wag(4,.139f*rise,1.78f,.143f*rise);break;
    case Rowlet:
     // Stretch one wing, tilt down to inspect its tip, fold in.
     d.arm[lead].y-=s*.34f*rise;d.elbow[lead].y-=s*1.17f*rise;
     v.headYaw+=s*.86f*peek;d.headPitch+=.201f*peek;
     d.headRoll+=s*.281f*rise;break;
   }
  }
  return lift;
 }
};
}
