#pragma once
#include "spring.hpp"
namespace trail {
// A turn has momentum even when the target crosses the antipode. Limit the
// torque smoothly rather than stopping and restarting at a new angle.
struct Heading{
 float a=0,v=0,filtered=0;
 static float distance(float from,float to,float bias){
  float d=wrap(to-from);
  if(abs(d)>pi-.205f&&d*bias<0)d-=signf(d)*tau;
  return d;
 }
 void drive(float target,float w,float limit,float dt,float bias,float orbit){
  float d=distance(a,target,abs(v)>1.05f?v:bias);
  {
   float gain=1-exp(-dt*85.f);
   // Filter the direction of the torque, including when the target
   // passes behind us. Preserve angular speed across the wrap boundary.
   filtered+=wrap(d-filtered)*gain;
   filtered=wrap(filtered);
   d=distance(0,filtered,abs(v)>1.05f?v:bias);
  }
  float reach=1.82f*limit/w;
  float r=d/max(.1f,reach);
  float torque=d/sqrt(sqrt(1+sq(r*r)));
  Damped step{a,v};
  step.to(a+torque,w,.91f,dt);
  // Torque is finite even if the marker crosses the nose in a single
  // sample. A smooth saturation avoids a discontinuity at the limit.
  float dv=step.v-v,maxDelta=dt*(231.f+8.35f*limit);
  float next=v+dv/sqrt(sqrt(1+sq(sq(dv/maxDelta))));
  // Redirect a fast swipe through the turn, without a one-frame whip
  // when the target has crossed the back of the head.
  float start=15.2f+14.f*orbit;
  if(abs(next)>start){
   float u=abs(next)-start;
   next=signf(next)*(start+u/sqrt(1+sq(u/3.15f)));
  }
  float amount=(next+v)*(.5f*dt);
  filtered=wrap(filtered-amount);a=wrap(a+amount);v=next;
 }
};
struct Pursuit {
 Heading yaw;
 // A native cursor translates the entire image on every input report,
 // even between our frames. Integrate the support relative to that moving
 // origin. Applying the ordinary world-space spring unmodified would pull
 // the feet back by a whole mouse stride on the next cursor upload.
 bool carried=false;
 void ride(V start,V mouse,V step,float h,float size,float space,V speedBefore){
  V before=start+step;
  V delta=feet-before;
  float speed=moveVelocity.len()/size;
  float run=smooth(.8f,4.6f,speed)*smooth(.015f,.125f,stride);
  V tangent=(moveVelocity+step*(.20f/h)).unit();
  V lead=tangent*(size*.31f+space*.255f);
  lead.y+=(space*.39f+size*.082f)*abs(tangent.x);
  V towards=(mouse-lead-before)*(1-exp(-h*15.f));
  V local=mix(delta,towards,run);
  // Use a soft velocity limit in logical units per second. A pet arriving
  // with more than a body length of lag can ease into its first turn.
  float approach=smooth(.98f,1.9f,(mouse-lead-before).len()/size);
  float limit=h*((3.8f-1.60f*run+1.35f*approach)*size+.45f*space);
  local*=limit/sqrt(limit*limit+local.len2());
  // Hand the updated footing and measured gait back to the same walking
  // planner. There is no residual display offset to discard at the edge.
  feet=before+local;
  V travel=(feet-start)/h;
  float gain=1-exp(-h*(36.f+96.f*smooth(.008f,.040f,stillAge)));
  spring.x.v=mix(speedBefore.x,travel.x,gain);
  spring.y.v=mix(speedBefore.y,travel.y,gain);
  spring.x.x=spring.y.x=0;lag={};guide=feet;
 }
 Chase spring;
 Damped engagement,nod,bank,followThrough,camera,height,restSide,restLift,rotor,tug,turnForce;
 float plantedAfterGrip=0,gripFloor=0,plantLift=0;
 V releasePoint{};
 // Stop, observe, then transfer weight around the front support. The
 // turn is interruptible; it never owns or filters the pointer itself.
 static constexpr float pause=.685f;
 V origin,stance,landing;
 float departureLift=0,arrivalLift=0;
 float elevation()const{return restLift.x-height.x+.086f*(1-cam);}
 static float stepDelay(float tightness){
  return .825f*(1.73f/mix(19.f,57.f,tightness))-.010f;
 }
 float stepLift(float u)const{return mix(departureLift,arrivalLift,walkTime(u,.135f));}
 int parkSteps=2;
 float attention=0,parkTime=0,parkDuration=1,fromYaw=0,arc=0,stepAmount=0,plant=0;
 bool movingHome=false;
 static V fore(float a,int id){
  constexpr float reach[]={.252f,.271f,.260f,.232f,.293f,.315f,.24f,.281f,.235f,.236f,.262f,.223f};
  return {sin(a)*reach[id],cos(a)*reach[id]*.58f};
 }
 void stepAside(int id,V mouse,V dest,float size,float lift){
  movingHome=true;origin=mouse;stance=(guide-mouse)/size;parkTime=0;
  fromYaw=yaw.a;arc=Heading::distance(fromYaw,restYaw,-sin(fromYaw));
  // The extra height of the upper corner is part of the return walk.
  // Count it in the stride length even if we stopped on the correct side.
  departureLift=elevation();arrivalLift=lift+.086f;
  V ascent{0,(arrivalLift-departureLift)*(1-ease(gripFloor))};
  V walkDelta=(dest-guide)/size-ascent;
  float distance=walkDelta.len();
  stepAmount=sat(max(distance*1.18f,abs(arc)/2.25f));
  landing=(dest-mouse)/size;
  parkDuration=.445f+.352f*stepAmount+(onFourFeet(id)?.032f:0)*stepAmount+.045f*sat((abs(arc)-1.75f)/pi);
  // A wide diagonal return needs more footfalls, especially for small
  // pets. Extend the walk without stretching either leg past its reach.
  float extra=clamp(distance-1.08f,0.f,2.35f);
  parkDuration+=.405f*extra;
  // A small flyer returning on the same side may climb almost
  // vertically. Leave room for its own upstroke on top of that path.
  if(hovering(id))parkDuration=max(parkDuration,min(1.75f,.76f*abs(walkDelta.y)));
  // Allow time to step uphill even at zero extra spacing. At larger
  // spacing the longer stride above already pays for part of the rise.
  if(stepsOnGround(id))parkDuration+=.174f*smooth(.055f,.305f,abs(ascent.y))/(1+.41f*extra);
  parkSteps=2+int((onFourFeet(id)?4.6f:3.5f)*stepAmount+extra*3.08f);
  if(gripFloor>.99f){
   int climb=min(2,int(1.68f*abs(landing.y-stance.y)));
   parkSteps+=climb;parkDuration+=.072f*climb;
  }
 }
 // Integrate a cosine acceleration ramp into a constant walking speed.
 // Keeping this space curve separate from time lets both the stance foot
 // and the body sample the same trajectory at their own contact times.
 static float walkTime(float u,float b=.225f){
  bool rampOut=u>.5f;
  float x=sat(rampOut?1-u:u);
  float s=(x<b?.5f*(x-b/pi*sin(pi*x/b)):x-b*.5f)/(1-b);
  return rampOut?1-s:s;
 }
 float angleAt(float u)const{return fromYaw+arc*walkTime(u);}
 V plan(int id,float u)const{
  float t=walkTime(u);
  V line=mix(stance,landing,t);
  V bow=mix(fore(fromYaw,id),fore(fromYaw+arc,id),t)-fore(fromYaw+arc*t,id);
  return line+V{bow.x*.62f,bow.y*.135f};
 }
 float progress()const{return sat(parkTime/parkDuration);}
 V guide,feet,shift,lag,worldVelocity,evidence,priorRay,moveVelocity;
 float restYaw=0,steps=0,cam=0,glance=0,sweep=0,lean=0,angular=0,travelling=0,sustained=0;
 float stillAge=1,stride=0,coast=0,energy=0,softReturn=1,activity=0,focus=0;
 bool chasing=false,marching=false;
 static float face(V v){return atan2(v.x,v.y);}
 static float rise(int id){
  constexpr float value[]={.283f,.276f,.225f,.282f,.181f,.306f,.276f,.255f,.218f,.26f,.247f,.25f};
  return value[id];
 }
 // Project the resting body above the marker without shifting the ground
 // used to steer, measure speed, plant the feet or line up a held cursor.
 static float parkingLift(int id,V side){
  constexpr float lift[]={.220f,.228f,.242f,.228f,.250f,.174f,.211f,.216f,.222f,.224f,.221f,.224f};
  return side.y<0?lift[id]:0.f;
 }
 static V home(int id,V side){
  constexpr float x[]={.50f,.535f,.577f,.508f,.50f,.576f,.5f,.571f,.571f,.51f,.574f,.515f};
  return {x[id]*side.x,side.y<0?-(rise(id)+.086f+parkingLift(id,side)):.485f};
 }
 // The distance slider measures the extra length of the resting ray,
 // not its X component. Include Mew's neutral hover, not its idle bob.
 static V restingRay(int id,V side){
  V d=home(id,side);
  if(hovering(id))d.y-=.041f;
  return d.unit();
 }
 static float idleFacing(int id,V side){
  return -(themes[id].standYaw+(id==Karp?6.f:id==Mew?-6.f:0))*rad*side.x;
 }
 V offset()const{return shift;}
 void reset(int id,V side,V p,float size,float space=0){
  restYaw=yaw.a=idleFacing(id,side);
  shift=home(id,side);
  restSide.x=side.y>0?.485f+rise(id)+.086f:0.f;
  restLift.x=parkingLift(id,side);
  V ray=restingRay(id,side);
  guide=feet=p+V{shift.x,restSide.x}*size+ray*space;
  shift+=ray*(space/size);
 }
 // Hand a released grip back to locomotion at its visible footing.
 // Let the arms settle before the normal walking planner takes over.
 void release(int id,V body,V mouse,float size,V side){
  // Use the resting projection for the entire walk back. Otherwise
  // camera settling alone pulls the body upwards without a footstep.
  plantLift=rise(id)+.086f+parkingLift(id,side);
  guide=feet=body+V{0,plantLift*size};
  shift=(body-mouse)/size;
  lag={};spring={};worldVelocity={};movingHome=false;attention=1;
  stillAge=pause-.216f;plantedAfterGrip=.216f;gripFloor=1;releasePoint=mouse;
 }
 // Integrate in physical seconds. No pattern recognition, saved mouse
 // paths or separate arc/straight modes. The character has a world-space
 // footing. The pointer can move within reach without moving that footing.
 void update(int id,V side,V p,V dp,float size,float dt,float tightness,bool drag,float sleepy=0,float faceRest=0,V center={},float searching=0,float carryTurn=0,float space=0){
  // Mouse-up reports can arrive one sample before the motion stops.
  // Keep small settling corrections out of the braking and turning logic.
  if(!drag&&plantedAfterGrip>0&&(p-releasePoint).len()<max(4.f,size*.14f))dp={};
  // Growing spacing can flip the parking side near the top edge.
  // Change the ground origin and its projection together, including
  // both planned footprints. Never feed this rebase into the spring.
  bool resume=(id==Piplup||id==Rowlet)&&!movingHome&&(drag||dp.len2()>.0001f);
  if(gripFloor==1&&(resume||(!drag&&dp.len2()<.0001f))){
   // Resuming a stroke uses the chase camera, not the higher parking
   // projection. Carry the planted position across in the same frame.
   float next=rise(id)+(resume?elevation():.086f+parkingLift(id,side));
   float dy=next-plantLift;plantLift=next;
   guide.y+=dy*size;feet.y+=dy*size;
   if(movingHome){stance.y+=dy;landing.y+=dy;arrivalLift+=dy;}
  }
  const V initial=feet;
  int parts=max(1,int(ceil(dt*240.f)));
  const float h=dt/parts;
  V step=dp/float(parts);
  const float distance=dp.len();
  if(distance>.0001f){
   stillAge=0;
   if(movingHome&&(p-origin).len()>.043f*size)movingHome=false;
  }
  if(drag)movingHome=false;
  if(drag||distance>.01f)plantedAfterGrip=0;
  if(gripFloor>0&&(drag||distance>.01f||gripFloor<1||(!movingHome&&plantedAfterGrip<=0&&attention<.01f)))
   gripFloor=max(0.f,gripFloor-dt*5.25f);
  restYaw=idleFacing(id,side);
  // Apply spacing to the support point, never to the live hotspot.
  // The same reach is used for a moving stroke and the final side-step.
  const float extra=space/size;
  V rest=home(id,side),parking=restingRay(id,side);
  float relative=distance/(size*dt);
  V motion=dp/dt;
  if(relative>42)motion*=42/relative;
  for(int i=1;i<=parts;i++){
   V mouse=p-step*float(parts-i),last=guide;
   moveVelocity=mix(moveVelocity,motion,1-exp(-h*22));
   activity=follow(activity,min(30.f,moveVelocity.len()/size),20,h);
   if(distance<=.0001f)stillAge=min(5.f,stillAge+h);
   evidence=evidence*exp(-h*(3.1f+9.f*softReturn))+step;
   float span=evidence.len()/size;
   float deliberate=smooth(.025f,.083f,span);
   float lengthRate=deliberate*max(0.f,moveVelocity.len()/size-.046f);
   stride=min(.56f,(stride+h*lengthRate)*exp(-h*(.18f+22.f*smooth(.058f,.215f,stillAge))));
   float force=max(smooth(.060f,.45f,span),smooth(.065f,.425f,stride));
   // Fast intentional strokes should engage the eyes before the feet.
   // Velocity alone is insufficient, e.g. a single high-DPI report.
   float onset=smooth(.058f,.213f,span)*smooth(.98f,2.65f,activity);
   force+=(1-force)*onset*.84f;
   // Continuous weight on the same bearing and attraction. Small sensor
   // noise cannot start a run. Sustained slow movement can.
   if(distance>.0001f)coast=follow(coast,smooth(.5f,5.1f,steps),12.f,h);
   float linger=mix(.091f,.016f,coast);
   float release=smooth(linger,linger+.208f,stillAge);
   energy=max(force,energy*exp(-h*(.28f+14.f*release)));
   softReturn=follow(softReturn,release,release>softReturn?36.f:95.f,h);
   engagement.to(energy*(1-release),45.f,.96f,h);
   focus=sat(engagement.x);
   // Ignore isolated sub-pixel corrections. A sustained stroke keeps
   // its bearing while the legs wind down and the ears come to rest.
   attention=max(attention,smooth(.13f,.94f,focus));
   restSide.to(side.y>0?.485f+rise(id)+.086f:0.f,19.f,.96f,h);
   plantedAfterGrip=max(0.f,plantedAfterGrip-h);
   // Losing speed should not raise a stationary pet. Retain its approach
   // height through the braking pair and the look back at the pointer.
   // If interrupted mid-walk the next chase starts at that exact height.
   // Ignore duplicate reports on a fast display and rounded integer
   // coordinates on a slow stroke. Attention survives such pauses.
   float braking=!drag&&attention>.014f?smooth(.020f,.055f,stillAge):0;
   if(plantedAfterGrip<=0&&!movingHome){
    float seek=drag?0:parkingLift(id,side)*(1-max(focus,attention));
    restLift.to(mix(seek,restLift.x,braking),mix(11.f,44.f,braking),1.f,h);
   }
   // Move the actual support point for the extra diagonal distance.
   // Both the gait and the banking springs now see the whole journey.
   V destination=mouse+V{rest.x,restSide.x}*size+parking*space;
   if(!movingHome&&!drag&&stillAge>=pause&&attention>.014f)
    stepAside(id,mouse,destination,size,parkingLift(id,side));
   if(movingHome){
    // A released grip can still be restoring the final few pixels of
    // spacing as the first paw lifts. Update the landing, not the root.
    landing=mix(landing,(destination-mouse)/size,1-exp(-h*19.f));
    parkTime+=h;
    attention*=1.f-smooth(.35f,.99f,progress())*(1-exp(-h*11.f));
   }
   float plantGoal=movingHome?stepAmount*smooth(.0f,.148f,progress())*(1-smooth(.895f,1.053f,parkTime/parkDuration)):0;
   plant=follow(plant,plantGoal,28.f,h);
   float observe=movingHome?0.f:attention;
   // A soft reach constraint carries the contact point along a stroke.
   // Its direction is the actual ray to the pointer, even on a reversal.
   // A flyer can start gliding while the marker is still inside its
   // reach. Let a small part of the hand's travel carry the support,
   // then ease into pursuit on the far side. A tight orbit still turns
   // about the same centre; presses and dizzy recovery have their own path.
   if((hovering(id)||id==Emolga)&&!drag&&!movingHome&&!carried&&plantedAfterGrip<=0&&
      sleepy==0&&searching==0&&distance>.0001f){
    float drift=smooth(.03f,.235f,span)*smooth(.11f,.83f,activity);
    // A small arc around the face asks for a turn, not a translation.
    // Follow the part of the travel sustained along the same heading.
    float aligned=smooth(.951f,.999f,evidence.unit().dot(moveVelocity.unit()));
    drift*=aligned+(1-aligned)*smooth(.59f,1.52f,span);
    float along=(mouse-guide).dot(moveVelocity.unit())/size;
    float room=smooth(.0f,.52f,extra);
    float launch=.19f+.047f*room;
    float steady=.012f+.306f*room;
    float advance=mix(launch,steady,smooth(-.08f,.49f+extra,along));
    drift*=mix(smooth(1.14f,2.16f,activity),1.f,room);
    guide+=step*(advance*drift);
   }
   // From a far upper-right perch the marker may travel several
   // body lengths before the lead tightens. Let the owl step down
   // onto a straight walking line as it goes, not all at once when
   // the user starts dragging. No vertical correction on small orbits.
   if(id==Rowlet&&space>0&&!drag&&!movingHome&&plantedAfterGrip<=0&&
      searching<=0&&sleepy<=0&&!carried){
    float align=smooth(.25f,.95f,extra)*smooth(.98f,.999f,abs(evidence.unit().x));
    float walk=smooth(.126f,.40f,span)*focus*(1-smooth(2.15f,4.8f,activity));
    float advance=abs(step.x)/size;
    guide.y+=(mouse.y-guide.y)*(1-exp(-.76f*align*walk*advance));
   }
   V pull=mouse-guide;
   float gap=pull.len(),norm=gap/size;
   float vertical=gap>.01f?smooth(.30f,.91f,-pull.y/gap):0;
   // The slack in the lead is smallest when walking straight and slowly.
   // A lateral gesture chiefly turns the head rather than dragging the feet.
   float traction=smooth(.68f,.999f,pull.unit().dot(moveVelocity.unit()));
   float effort=smooth(.16f,.76f,activity)*(1-smooth(1.22f,2.83f,activity));
   float ahead=smooth(.83f,.975f,evidence.unit().dot(moveVelocity.unit()));
   tug.to(traction*effort*ahead*focus*smooth(.104f,.26f,span),20.f,.98f,h);
   float range=.50f+extra-.268f*sat(tug.x)*(1-.89f*vertical);
   if(searching>.001f&&!movingHome){
    range+=searching*max(0.f,(mouse-center).len()/size+.14f-range);
    guide+=(center-guide)*(1-exp(-h*searching*23.6f));
   }
   // Even within comfortable reach, allow a little weight transfer so
   // that a gentle nudge never leaves the character planted indefinitely.
   float carry=plantedAfterGrip>0?0.f:.54f*focus*smooth(.07f,.34f,activity);
   guide+=pull*(min(1.f,.365f/max(.01f,norm))*carry*h);
   // Keep the parking pose stable even when resting above an edge.
   range+=softReturn*max(.0f,(destination-mouse).len()/size-extra-.482f);
   if(plantedAfterGrip<=0&&gap>range*size){
    float excess=gap-range*size;
    float softness=1-exp(-h*(24+155*smooth(0,.248f,excess/size)));
    guide+=pull*((excess/gap)*softness);
   }
   if(movingHome){
    guide=mouse+plan(id,progress())*size;
    if(parkTime>parkDuration+.20f){movingHome=false;attention=0;}
   }else if(!drag){
    // Let momentum close the last few pixels, leaving the character on
    // its incoming side. Micro corrections settle through a weak spring.
    float close=smooth(.036f,.178f,stillAge)*observe*(1-smooth(.19f,.31f,stillAge));
    float margin=mix(.391f,.493f,vertical)+extra;
    if(norm>margin)guide+=pull*((norm-margin)/norm*(1-exp(-h*close*12.f)));
    guide+=(destination-guide)*(1-exp(-h*17.5f*softReturn*(1-observe)));
   }
   V start=feet,speedBefore{spring.x.v,spring.y.v};
   // Keep the planted walk on its authored timing. During a grip,
   // the same spacing that retracts the resting ray eases the lag out.
   lag=spring.sample(guide-last,h,tightness,size,movingHome?0.f:space);
   feet=guide+lag;
   bool riding=carried&&!drag&&!movingHome&&sleepy<=0&&stillAge<.040f;
   if(riding)ride(start,mouse,step,h,size,space,speedBefore);
   float speed=V{spring.x.v,spring.y.v}.len()/size;
   steps=follow(steps,min(speed,32.f),23.f,h);
   travelling=follow(travelling,smooth(.20f,1.60f,steps),15.f,h);
   // On a 165/240 Hz display the same mouse sample can appear twice.
   // Extrapolate only the gaze for those few milliseconds of report age.
   // The live hotspot, support positions and hit testing stay untouched.
   float held=min(stillAge,.006f)*(1-smooth(.007f,.036f,stillAge));
   V ray=(mouse-feet+moveVelocity*(1.08f*held*smooth(1.1f,4.75f,activity)))/size;
   float length=ray.len();
   // Near the centre let the gaze pass through the front, avoiding
   // the undefined bearing of a zero-length ray.
   // Look ahead while the pointer approaches the face. Keep the true
   // gaze on the marker for crosswise travel and on the far side of a turn.
   V direction=moveVelocity.unit();
   float closing=smooth(.05f,.82f,-direction.dot(ray.unit()));
   float advance=smooth(.58f,3.9f,activity)*closing*(1-smooth(.41f,1.31f,length));
   float proximity=1-smooth(.028f,.198f,length);
   float anticipation=proximity+(1-proximity)*advance;
   V forward=moveVelocity*(.071f/size);
   V looking=ray+forward*(anticipation/sqrt(1+sq(forward.len()/.52f)));
   float front=smooth(-.85f,-.29f,direction.y);
   looking.y+=(.06f+.148f*front)*anticipation+.142f*advance*(1-smooth(.21f,.58f,length))+.142f*(1-focus)*(1-observe);
   if(riding){
    // Turn into a sustained sweep even when the moving support is
    // still passing underneath us. Preserve the regular close gaze.
    float running=smooth(1.4f,4.8f,activity)*smooth(.5f,2.8f,moveVelocity.len()/size);
    looking=mix(looking,direction*max(.44f,looking.len()),.76f*running);
   }
   float goal=face(looking);
   // Estimate angular motion from the measured ray only. Differentiating
   // a predicted gaze here would feed anticipation into itself.
   float delta=priorRay.len2()>.00001f?wrap(face(ray)-face(priorRay)):0;
   float omega=clamp(delta/h,-32.f,32.f)*smooth(.060f,.204f,length);
   priorRay=ray;
   angular=follow(angular,omega,19,h);
   sustained=follow(sustained,angular,19.f,h);
   // Use the current input tangent for the torque budget. The slower
   // velocity estimate deliberately lags on a tight turn.
   V tangent=distance>.0001f?motion.unit():direction;
   float tangential=1-smooth(.31f,.91f,abs(tangent.dot(ray.unit())));
   float continuous=smooth(6.8f,12.1f,abs(sustained));
   float turning=smooth(5.8f,18.f,.45f*abs(sustained)+.55f*abs(angular))*smooth(.160f,.430f,length);
   turning*=.24f+.76f*max(tangential,continuous);
   rotor.to(turning,25.f,1.f,h);
   float rapid=sat(rotor.x);
   float pref=abs(sin(yaw.a))>.15f?-sin(yaw.a):side.x*signf(cos(yaw.a));
   float intent=max(focus*(1-.77f*softReturn),observe);
   // Preserve the same gaze through a small pause without pushing the
   // character back to its resting angle when the hand slows to a walk.
   float lead=mix(.065f,.041f,rapid)*smooth(.052f,.191f,length)*(1-.78f*advance);
   goal+=lead*angular*smooth(.15f,1.1f,activity);
   if(drag&&(id==Piplup||id==Rowlet)){
    // A straight stroke across the feet changes the bearing by almost
    // pi in one report. Steer via the front, so a left/right reversal
    // doesn't become a reach over the shoulder. Leave curved turns free.
    float across=smooth(.39f,.91f,-sin(yaw.a)*sin(goal))*smooth(.72f,.97f,abs(tangent.x));
    goal=mix(goal,.84f*sin(goal),across);
   }
   float toRest=Heading::distance(yaw.a,restYaw,pref);
   float toGoal=Heading::distance(yaw.a,goal,abs(yaw.v)>1.f?yaw.v:pref);
   float target=yaw.a+mix(toRest,toGoal,intent);
   if(plantedAfterGrip>0)target=yaw.a;
   if(movingHome){
    target=angleAt((parkTime+.038f)/parkDuration);
   }
   if(abs(carryTurn)>.0001f){
    float w=abs(carryTurn);
    target=yaw.a+mix(Heading::distance(yaw.a,target,pref),signf(carryTurn)*.895f,w);
    continuous=max(continuous,w);rapid=max(rapid,w);
   }
   if(sleepy>.00001f){
    float bearing=Heading::distance(yaw.a,faceRest,pref);
    target=yaw.a+mix(Heading::distance(yaw.a,target,pref),bearing,sleepy);
    rapid*=1-sleepy;
   }
   constexpr float pace[]={12.9f,12.4f,11.9f,12.6f,12.2f,12.0f,12.5f,13.2f,12.6f,12.85f,12.68f,12.42f};
   float drive=smooth(.71f,2.31f,abs(wrap(target-yaw.a)));
   turnForce.to(drive*max(travelling,focus),32.f,.90f,h);
   float urge=sat(turnForce.x)*(1-rapid);
   float limit=pace[id]+rapid*17.9f+urge*5.8f;
   if(id==Bulb&&drag){
    // Turning about the extended tips gives a long lever arm.
    // Cushion sharp reversals while leaving continuous orbits alone.
    float back=smooth(-.24f,.23f,-cos(yaw.a));
    limit=mix(limit,7.23f,back*(1-smooth(.21f,.74f,rapid)));
   }
   yaw.drive(target,mix(18.9f,26.8f,intent)+rapid*24.8f+urge*2.8f,
             limit,h,pref,
             continuous*max(smooth(.56f,.91f,rapid),smooth(13.45f,15.1f,abs(sustained))));
   float angularVelocity=clamp(yaw.v/11.4f,-1.20f,1.20f);
   float error=clamp(wrap(target-yaw.a),-.99f,.99f);
   nod.to(.62f*angularVelocity+.50f*error,40.f,.91f,h);
   glance=nod.x;
   followThrough.to(angularVelocity,16.f,.75f,h);sweep=followThrough.x;
   bank.to(angularVelocity,21.f,.82f,h);lean=bank.x;
   float regard=movingHome?attention*(1-ease(progress())):observe;
   if(plantedAfterGrip>0)continue;
   float tracking=movingHome?1-smooth(.32f,.90f,progress()):1.f;
   camera.to(max(focus,max(regard,travelling*.76f*tracking)),18.f,.94f,h);
   cam=sat(camera.x);
   if(movingHome){
    // Zoom and the close-range correction used to finish separately
    // from the walk. Project both on the same footing as the steps.
    float phase=(parkTime-stepDelay(tightness))/parkDuration;
    float prev=restLift.x;
    height.to(0,13.f,1.f,h);
    restLift.x=stepLift(phase)+height.x-.086f*(1-cam);
    restLift.v=(restLift.x-prev)/h;
   }else{
    float low=max(0.f,rise(id)+(hovering(id)?.084f:0)-.58f*length);
    height.to(mix(low*max(focus,regard*.81f),height.x,braking),mix(13.f,44.f,braking),1.f,h);
   }
  }
  worldVelocity=(feet-initial)/dt;
  chasing=focus>.13f;
  marching=!chasing&&steps>.23f;
  float lift=rise(id)+elevation();
  shift=(feet-p)/size-V{0,mix(lift,plantLift,ease(gripFloor))};
 }
};
}
