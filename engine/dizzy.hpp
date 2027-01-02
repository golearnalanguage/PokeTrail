#pragma once
#include "pursuit.hpp"
#include "render.hpp"
#include "forms.hpp"
namespace trail {
// Measure the pointer in screen space. A chasing pet can be outside the
// loop on the first lap, so its moving feet must never define the centre.
// All samples are local, in logical pixels. No change to the live hotspot.
struct Winding {
 struct Point {V p;float dt=0,yaw=0;};
 struct Arc {V center;float radius=0,laps=0,yaw=0,age=0;};
 // The local fit follows a drifting wrist. Count turns separately so a
 // long gesture never requires retaining or repeatedly fitting every lap.
 static constexpr float horizon=1.12f;
 // One draw on the first convincing revolution. Never roll the dice
 // again while the hand is crossing a particular threshold.
 uint32_t dice=0x51f15eu;
 int target=0;
 int draw(){
  if(!dice)dice=0x51f15eu;
  dice^=dice<<13;dice^=dice>>17;dice^=dice<<5;
  return 3+int(dice%3);
 }
 static constexpr int capacity=168;
 array<Point,capacity> points{};
 int next=0,count=0;
 float quiet=0,elapsed=0,turn=0;
 Arc arc;
 V firstRay{},firstCenter{};
 float completed=0,runTime=0,backtrack=0,missing=0;
 V previousRay{};
 void forget(){completed=runTime=backtrack=missing=0;previousRay={};target=0;}
 void clear(){next=count=0;quiet=elapsed=turn=0;arc={};forget();}
 void seed(V p){points[0]={p,0,0};count=next=1;}
 bool track(float dt){
  // Accumulate the phase of successive *rays*, not the lengths of
  // overlapping fits. A centre drifting under the hand cannot add turns.
  if(abs(arc.laps)<(completed==0?.94f:.72f)||abs(arc.laps)<arc.age*.94f){
   if(completed!=0&&(missing+=dt)>.135f)forget();
   return false;
  }
  V ray=back(0).p-arc.center;
  if(completed==0){
   if(!target)target=draw();
   firstCenter=arc.center;
   completed=round(arc.laps)+atan2(ray.perp().dot(firstRay),ray.dot(firstRay))/tau;
   runTime=arc.age;
  }else{
   // A local fit can momentarily span two laps when an ellipse is
   // shallow. Keep the phase reference near the most recent revolution
   // instead of letting that extra half-turn displace its centre.
   float period=runTime/abs(completed);
   V lo=back(0).p,hi=lo;float span=0;
   for(int j=1;j<count&&span+.5f*back(j-1).dt<period*.936f;j++){
    span+=back(j-1).dt;V p=back(j).p;
    lo.x=min(lo.x,p.x);lo.y=min(lo.y,p.y);hi.x=max(hi.x,p.x);hi.y=max(hi.y,p.y);
   }
   V middle=(lo+hi)*.5f;
   float drift=(middle-firstCenter).len()/max(1.f,arc.radius);
   ray=back(0).p-mix(firstCenter,middle,smooth(.16f,.38f,drift));
   float delta=atan2(ray.perp().dot(previousRay),ray.dot(previousRay))/tau;
   float direction=signf(completed);
   if(arc.laps*direction<0||abs(delta)>.48f){forget();return false;}
   backtrack=max(0.f,backtrack-delta*direction);
   if(backtrack>.135f){clear();return false;}
   completed+=delta;runTime+=dt+missing;
  }
  previousRay=ray;missing=0;
  // Permit variations in speed within a lap, but not a succession of
  // unrelated slow arcs. The epsilon covers sub-pixel sampling noise.
  if(runTime>.86f*abs(completed)+.115f){forget();return false;}
  return target>0&&abs(completed)>=float(target)-.0002f;
 }
 const Point& back(int n)const{return points[(next-1-n+capacity)%capacity];}
 bool add(V p,float dt,float motion,float speed,float size){
  quiet=motion>.0001f?0:quiet+dt;
  if(quiet>.163f||motion>max(360.f,5.f*size)){clear();return false;}
  elapsed+=dt;turn+=speed*dt;
  if(motion<=.0001f)return false;
  if(count&&elapsed<.008f&&(!target||abs(completed)<float(target)-.3f))return false;
  points[next]={p,elapsed,turn};
  count=min(count+1,capacity);next=(next+1)%capacity;
  elapsed=turn=0;arc={};
  float age=0,yaw=0,length=0,check=.155f;
  V lo=p,hi=p;
  float limit=max(224.f,3.45f*size);
  // Examine overlapping suffixes. A long straight stroke before the
  // gesture should neither count towards it nor hide a tight second lap.
  for(int n=1;n<count;n++){
   auto& b=back(n-1);V a=back(n).p;
   age+=b.dt;yaw+=b.yaw;
   if(age>horizon)break;
   lo.x=min(lo.x,a.x);lo.y=min(lo.y,a.y);hi.x=max(hi.x,a.x);hi.y=max(hi.y,a.y);
   length+=(a-b.p).len();
   if(n<5||(age<check&&n!=count-1))continue;
   V axes=(hi-lo)*.5f,center=lo+axes;
   float large=max(axes.x,axes.y),small=min(axes.x,axes.y);
   if(large>limit)break;
   if(large<10.f||small<max(6.4f,.318f*large)||length<.675f*pi*(axes.x+axes.y))continue;
   if(n+1<count&&age+back(n).dt<=horizon)check=age+.042f;
   // Use the handedness of a complete orbit, not the speed of a few
   // samples near the nose. Normalize the two axes for elliptical loops.
   V prev{};float angle=0,travel=0,radius=0,area=0;
   int innerCount=0;float inside=2;
   // A stroke through the centre can create half a turn in a single
   // report. Limit its angular contribution relative to this window.
   float maxRate=4.6f*tau/age;
   for(int j=n;j>=0;j--){
    V offset=back(j).p-center;
    V ray{offset.x/axes.x,offset.y/axes.y};
    radius=max(radius,offset.len2());
    inside=min(inside,ray.len2());
    if(ray.len2()<.058f)innerCount++;
    if(j!=n){
     float cross=ray.perp().dot(prev);
     float da=atan2(cross,prev.dot(ray));
     float span=.061f+maxRate*back(j).dt;
     area+=cross;angle+=clamp(da,-span,span);travel+=abs(da);
    }
    prev=ray;
   }
   float laps=abs(angle)/tau;
   if(laps<.70f||laps<=abs(arc.laps)||inside<.026f||innerCount>n/10||abs(angle)<.81f*travel||abs(area)<.48f*abs(angle))continue;
   arc={center,sqrt(radius),angle/tau,yaw,age};firstRay=a-center;
   if(laps>=(completed==0?1.01f:.918f))break;
  }
  return track(back(0).dt);
 }
};
// Estimate the short-lived support point for a very fast, sustained turn.
// The fit uses only recent pointer samples, never corrects the hotspot, and
// is rejected on straight strokes, reversals, tiny tremors and slow arcs.
struct RapidTurn{
 struct Point{V p;float dt;};
 array<Point,44> q{};
 int first=0,count=0;float duration=0,delay=0;
 Damped interest;
 V center{};
 float score(V dot,V feet,float size,float dt){
  delay+=dt;
  if(delay<.0061f)return -1;
  while(count&&(duration+delay>.269f||count==int(q.size()))){
   duration-=q[first].dt;first=(first+1)%q.size();count--;
  }
  q[(first+count)%q.size()]={dot,delay};duration+=delay;delay=0;count++;
  if(count<5||duration<.099f)return 0;
  V v[44],mean{};
  for(int i=0;i<count;i++){
   v[i]=(q[(first+i)%q.size()].p-dot)/size;mean+=v[i];
  }
  mean=mean/float(count);
  float xx=0,xy=0,yy=0;V rhs{};
  for(int i=0;i<count;i++){
   V d=v[i]-mean;
   xx+=d.x*d.x;xy+=d.x*d.y;yy+=d.y*d.y;
   rhs+=d*(.5f*d.len2());
  }
  float det=xx*yy-xy*xy;
  if(det<.047f*sq(xx+yy)||xx+yy<.009f*count)return 0;
  V offset{(yy*rhs.x-xy*rhs.y)/det,(xx*rhs.y-xy*rhs.x)/det};
  V mid=mean+offset;
  float r2=(xx+yy)/count+offset.len2();
  if(r2<sq(.21f)||r2>sq(1.43f))return 0;
  V aiming=dot+mid*size;
  if((aiming-feet).len2()>sq(1.24f*size))return 0;
  float area=0,all=0,spread=0;
  V last{};
  for(int i=0;i<count;i++){
   V d=v[i]-mid;
   float da=last.perp().dot(d);
   area+=da;all+=abs(da);spread+=sq(d.len2()-r2);
   last=d;
  }
  float span=abs(area)/r2,speed=span/max(.02f,duration-q[first].dt);
  float error=sqrt(spread/count)/r2;
  float weight=smooth(2.02f,3.22f,span)*smooth(11.58f,14.64f,speed)*
               smooth(.74f,.94f,abs(area)/max(1.e-5f,all))*(1-smooth(.21f,.42f,error));
  if(weight>.0001f){
   if(interest.x<.001f)center=aiming;
   else center=mix(center,aiming,1-exp(-dt*26.f));
  }
  return weight;
 }
 float goal=0;Damped assist;
 void sample(V dot,V feet,float size,float dt,bool off){
  if(off){
   count=first=0;delay=duration=goal=0;
  }else{
   float x=score(dot,feet,size,dt);
   if(x>=0)goal=x;
  }
  interest.to(goal,goal>interest.x?51.f:62.f,.96f,dt);
  float radius=(dot-center).len()/size;
  float error=(feet-center).len()/size;
  // A normal pet-sized turn already has a natural support. Correct it
  // only if the stroke is tight, wide or substantially off-centre.
  float needed=max(smooth(.065f,.19f,error),smooth(.045f,.163f,abs(radius-.49f)));
  assist.to(needed,37.f,.98f,dt);
 }
 float amount(V dot,float size)const{
  return sat(assist.x)*sat(interest.x)*(1-smooth(1.42f,1.75f,(center-dot).len()/size));
 }
};
struct Dizzy {
 RapidTurn search;
 Winding turns;
 Damped alignment;
 V spot,center,guide;
 float age=10,side=1,exit=1,heading=0,down=0,lock=0,hold=0,lights=0;
 float leadTime=0,carry=0,support=0,radius=0;
 float startAngle=0,startRate=0,coast=0,travel=0;
 int laps=0;
 float angle=0,rate=0,imbalance=0;
 static constexpr float touch=.494f,stop=.624f;
 // Integrate one nonnegative angular velocity all the way THROUGH
 // contact. The first term retains the measured wrist speed and the
 // second carries the body. Their integrals are 1/5 and 11/20.
 void momentum(){
  float t=sat((age+leadTime)/coast),u=1-t;
  float speed=(travel/coast-.2f*startRate)/.55f;
  float a=(1-sq(sq(u))*u)*.2f;
  angle=age>=stop?travel:coast*(startRate*a+speed*(t-a-.25f*sq(sq(t))));
  rate=age>=stop?0.f:max(0.f,startRate*sq(sq(u))+speed*(1-sq(sq(u))-t*t*t));
 }
 void coastHeading(Heading& yaw)const{
  if(!active()||exit>0||interrupted||age>stop+.12f)return;
  yaw.a=wrap(startAngle+side*angle);
  yaw.v=side*rate;
  yaw.filtered=0;
 }
 vector<Vec> contactPoints;
 Damped contactY;
 bool hasContact=false;
 bool interrupted=false;
 static constexpr float duration=2.08f;
 bool active()const{return age<duration&&exit<1.f;}
 void interrupt(){turns.clear();if(active())interrupted=true;}
 void advance(const Pursuit& p,V dot,V diff,float size,float dt,bool busy,int id){
  age=min(10.f,age+dt*(active()?1-ease(exit):1.f));
  search.sample(dot,p.feet,size,dt,busy||p.stillAge>.037f);
  if(!active()){
   if(age<duration+.78f||busy)turns.clear();
   else{
    if(!turns.count&&diff.len2()>.0001f&&diff.len()<.85f*size)turns.seed(dot-diff);
    if(turns.add(dot,dt,diff.len(),p.yaw.v,size)){
     const auto& a=turns.arc;
     laps=turns.target;
     constexpr float turnOver[]={.054f,.636f,.15f,.102f,.195f,.817f,.096f,.228f,-.07f,.142f,.126f,.341f};
     side=signf(a.laps);heading=-side*(.19f+turnOver[id]);
     // Choose a forward landing bearing for this rig. No last-frame
     // turn back towards the camera when the feet lose their grip.
     startAngle=p.yaw.a;
     startRate=clamp(side*p.yaw.v,0.f,32.f);
     travel=wrap((heading-startAngle)*side);
     float extra=1.82f+.34f*smooth(9,22,startRate);
     travel+=float(ceil(extra-travel/tau))*tau;
     coast=clamp(1.39f*travel/(.55f*startRate+6.05f),1.41f,2.24f);
     leadTime=coast-stop;
     age=dt-leadTime;exit=0;interrupted=false;
     spot=a.center;radius=a.radius;turns.clear();hasContact=false;
    }
   }
  }
  // Start shifting the weight towards the support point only after
  // a convincing, fast first lap. Preserve the usual close-range gaze.
  float aim=0;
  if(active()){
   // A pointer move must never drag a fallen body across the desktop.
   // Only a deliberate button / wheel action may shorten the recovery.
   if(exit>0||busy||interrupted)exit=sat(exit+dt*6.9f);
   guide=spot;aim=(1-ease(exit))*(1-smooth(1.48f,1.98f,age));
  }else if(turns.arc.age>0&&turns.quiet<.046f){
   const auto& a=turns.arc;
   float laps=abs(a.laps);
   aim=smooth(.71f,1.02f,laps)*smooth(1.11f,1.34f,laps/a.age);
   aim*=max(smooth(.15f,.38f,(a.center-p.feet).len()/size),smooth(.57f,.83f,a.radius/size));
   if(aim>.0001f)guide=alignment.x<.001f?a.center:mix(guide,a.center,1-exp(-dt*27.f));
  }
  alignment.to(aim,aim>alignment.x?29.f:33.f,.968f,dt);
  float weight=sat(alignment.x);
  float local=search.amount(dot,size)*(1-weight);
  support=local+weight;center=mix(search.center,guide,weight/max(.00001f,support));
  if(!active()){down=hold=lock=lights=carry=imbalance=rate=0;return;}
  float fade=1-ease(exit);
  momentum();
  float elapsed=age+leadTime;
  carry=side*fade*smooth(0,.082f,elapsed)*(1-smooth(-.03f,.41f,age));
  imbalance=fade*smooth(0,.26f,elapsed)*(.46f+.54f*smooth(.12f,.76f,elapsed/coast))*(1-smooth(.145f,touch,age));
  float fall=smooth(.048f,.484f,age);
  float up=smooth(1.53f,1.998f,age);
  hold=fade*smooth(-.165f,.266f,age)*(1-smooth(1.533f,2.072f,age));
  down=fade*fall*(1-up);
  lock=fade*smooth(-.19f,.42f,age)*(1-smooth(1.539f,1.97f,age));
  lights=fade*smooth(.085f,.37f,elapsed)*(1-smooth(1.465f,1.81f,age));
 }
 // The contact marker is always live. Freeze only the locomotion
 // target during the tumble, then resume with an eased, distance-aware
 // run to the current pointer. Never replay the intervening mouse path.
 V target{},from{};
 float recovery=0,runTime=0;
 bool separated=false;
 V track(V dot,V diff,float size,float dt){
  if(active()){
   if(!separated)target=dot;
   from=target;separated=true;recovery=runTime=0;
   return {};
  }
  if(!separated){target=dot;return diff;}
  if(runTime<=0){
   float distance=(dot-from).len()/size;
   runTime=clamp(.17f+distance*.033f,.17f,1.24f);
   if(interrupted)runTime=min(runTime,.48f);
  }
  V prior=target;
  recovery+=dt;
  float u=sat(recovery/runTime);
  if(u>=1){separated=false;target=dot;}
  else target=mix(from,dot,Pursuit::walkTime(u));
  return target-prior;
 }
 void pose(const Rig& m,Pose& q,int id)const{
  if(!active()||hold<.00001f)return;
  if(id==Karp){
   m.sample(q,0,.24f,down);return;
  }
  // A brief search for balance, then the knees buckle. Let the head
  // and soft extremities follow the torso, reversing the timing on rise.
  m.sample(q,511,.105f+.5f*smooth(-.18f,1.89f,age),hold*(1-down)*.51f);
  const auto& rest=forms(id).rest[side>0];
  for(int i=0;i<m.nb;i++){
   int tag=m.bones[i].tag;
   bool late=tag==4||tag==5||tag==12;
   bool neck=tag==1||tag==10;
   float delay=late?.115f:neck?.05f:0;
   float flop=smooth(.034f+delay,.425f+delay,age);
   float push=smooth(1.525f+delay*.8f,1.953f+delay*.43f,age);
   if(id==Turtle&&tag==5){
    // Sweep the tail clear before the shell tips onto its back.
    float across=smooth(.094f,.323f,age)*(1-smooth(1.803f,2.054f,age));
    q[i]=mix(q[i],rest[i],across*(1-ease(exit)));continue;
   }
   q[i]=mix(q[i],rest[i],flop*(1-push)*hold);
  }
  float lift=smooth(1.653f,1.833f,age)*(1-smooth(1.866f,2.036f,age))*(1-ease(exit));
  if(lift>.0001f){
   const auto& rise=forms(id).rise[side>0];
   for(int i=0;i<m.nb;i++)if(id!=Turtle||m.bones[i].tag!=5)q[i]=mix(q[i],rise[i],lift*.79f);
  }
  m.sample(q,281,.35f,down,2);
 }
 void apply(View& v,V& anchor,float size,int id,const Pose& q,float dt){
  if(!active())return;
  float h=hold,fade=1-ease(exit);
  // Feet try to catch the weight first. The head and ears lag the
  // torso, then follow it down as the knees give way.
  // Keep the wobble phase on the rotating body. As it slows, the
  // support orbit opens out into a last step on the falling side.
  float phase=(angle-travel)*.92f+2.21f;
  float sway=side*imbalance;
  float lean=sway*sin(phase);
  float load=at(age,.042f,.146f)*h;
  anchor+=V{.076f*lean,.039f*imbalance*cos(phase)+.023f*imbalance*sq(sin(phase))}*size;
  v.roll+=.24f*lean;
  v.pitch+=.11f*imbalance*cos(phase-.24f);
  v.headYaw-=.17f*sway;
  v.detail.headRoll+=.164f*sway*sin(phase-.83f);
  v.detail.headPitch+=.105f*imbalance*cos(phase-.78f);
  v.detail.earTilt+=.169f*sway*sin(phase-1.11f);
  v.detail.paw+=.60f*sway*sin(phase+.62f);
  v.tailYaw+=.30f*sway*sin(phase-1.01f);
  if(id<=Ember){
   // Countersteps alternate under the body. A trailing foot loses
   // contact earlier than the leading one on the final half turn.
   for(int j=0;j<(id==Bulb?4:2);j++){
    float a=angle*1.47f+(j%2)*pi+(j>=2?pi:0);
    float raise=sq(max(0.f,sin(a)))*imbalance*(1-h);
    v.detail.toe[j]+=Vec{side*.026f*cos(a),-.028f,.042f}*raise;
    v.detail.flex[j]-=.18f*raise;
   }
  }
  if(h<.00001f)return;
  float toss=smooth(-.06f,touch,age);
  float fall=toss*(.35f+.65f*toss)*fade;
  float brace=at(age,1.568f,.089f)*h;
  float stand=smooth(1.589f,1.987f,age);
  float landed=fall*(1-stand);
  float hit=at(age,.493f,.046f)*h;
  float rebound=at(age,.591f,.064f)*h;
  float settle=at(age,.69f,.065f)*h;
  auto& d=v.detail;
  v.headYaw=mix(v.headYaw,.127f*side*sin(age*17.f)*(1-.88f*down),h);
  d.headRoll+=side*(.10f*sin(17.f*age)*h*(1-.92f*down)+.072f*rebound-.09f*brace);
  d.headPitch+=.11f*load+.094f*hit-.067f*rebound+.19f*brace;
  d.step*=1-h;d.beat*=1-h;
  v.tailYaw*=1-h;v.tailLift*=1-h;
  v.roll*=1-h;
  v.stretch*=1-h;
  if(id==Karp){
   // It already lies on a flank. A last reflex flick raises one edge,
   // then weight comes to rest on the curved side of the body.
   v.closed=v.closed||down>.79f;
   v.axle={0,1,0};
   v.fall=side*(.53f*at(age,.333f,.099f)*h-.14f*hit+.09f*rebound+.067f*landed-.17f*brace);
   d.slap=mix(d.slap,.79f*sin(age*27.f)*(1-.955f*down),h);
   d.fin+=.83f*load-.43f*hit+.27f*rebound;
  }else{
   constexpr float towardBack[]={.647f,.878f,.205f,.658f,.652f,0,.64f,.156f,.9994f,.487f,.257f,.78f};
   constexpr float angle[]={1.715f,2.063f,1.385f,1.793f,1.746f,0,1.749f,1.412f,1.82f,1.657f,1.513f,1.87f};
   constexpr float height[]={.344f,.385f,.428f,.361f,.319f,0,.371f,.443f,.565f,.394f,.456f,.43f};
   float x=towardBack[id];
   v.axle={-x,side*sqrt(1-x*x),0};
   v.fall=angle[id]*landed+.103f*load+.071f*hit-
          (id==Turtle?.158f:.072f)*rebound+.023f*settle+.062f*brace;
   v.pitch=mix(v.pitch,mix(.31f,height[id],down),h);
   d.earPitch+=.127f*hit-.171f*rebound+.073f*settle;
   d.earTilt-=side*(.145f*down+.179f*hit-.065f*rebound);
   d.earBend+=.18f*rebound-.141f*settle;
   // A tiny overlap of the paws and a gradual tail settle after contact.
   float loose=at(age,.633f,.153f)*h;
   d.paw+=side*(.34f*loose+.71f*brace);
   for(int i=0;i<7;i++){
    float t=age-.498f-.022f*i;
    d.lift[i]+=.084f*sin(t*25)*at(t,.105f,.133f)*h;
    d.curl[i]+=side*.036f*sin(t*21)*at(t,.12f,.183f)*h;
   }
   // Residual motion has much less energy than the impact. Let the
   // two feet paddle in opposition on a shell, and one ear twitch.
   float after=at(age,.86f,.198f)*down;
   if(id==Turtle){
    // Lift the curled tip before the shell starts to turn over.
    // The base clears the floor first. The softer end follows a beat later.
    float sweep=at(age,.188f,.150f)*smooth(-.148f,.028f,age)*fade;
    d.curl[0]+=side*.239f*sweep;
    d.lift[0]+=.248f*sweep;
    d.lift[1]+=.144f*at(age,.209f,.123f)*h;
    float rollOver=at(age,.36f,.131f)+at(age,1.763f,.145f);
    d.curl[0]+=side*.56f*rollOver*fade;
    d.lift[0]+=.22f*rollOver*fade;
    // Keep the tip off the ground as the hind feet take the load again.
    d.lift[0]+=.087f*at(age,1.891f,.113f)*h;
    d.paddle=after*.221f*sin(25*age);
    v.fall+=.036f*after*sin(19*age);
   }else if(id==Eevee){
    // The lower ear carries weight. Let the free ear respond once,
    // with the tip following the base rather than vibrating in place.
    int upper=side>0;
    d.flick[upper]+=.093f*down*at(age,.858f,.121f);
    d.after[upper]+=.074f*down*(at(age,.909f,.131f)-.32f*at(age,1.047f,.109f));
   }else if(id==Pika||id==Bulb||id==Mew||id==Emolga){
    d.flick[side<0]+=.158f*after*sin(26*age);
    d.after[side<0]+=.138f*after*sin(26*age-1.1f);
   }else if(id==Ember)d.curl[3]+=.136f*after*sin(19*age);
   d.headPitch+=.023f*down*sin(6*age);
   v.dazed=smooth(.67f,.96f,down);
  }
  fit(v,id,q,h,landed,hit);
  float offset=v.floorZ*v.zoom*cos(v.pitch)/themes[id].unit;
  if(!hasContact){contactY={offset};hasContact=true;}
  else if(!interrupted&&exit<=0)contactY.to(offset,89.f,.89f,dt);
  v.contact*=1-smooth(0,.82f,exit);
  offset=contactY.x;
  // Maintain a consistent floor through impact. A small amount of
  // soft tissue compression absorbs the last bit of downward momentum.
  constexpr float baseline[]={.138f,.151f,.159f,.147f,.188f,.056f,.135f,.152f,.156f,.132f,.138f,.138f};
  constexpr float shift[]={.136f,.105f,.147f,.132f,.126f,.043f,.145f,.131f,.094f,.134f,.142f,.095f};
  float dx=side*(shift[id]*landed+.026f*load+.016f*hit-.014f*brace);
  float dy=baseline[id]+offset+.016f*hit-.012f*rebound+.003f*settle;
  if(hovering(id))dy-=.168f*(1-landed);
  if(id==Karp)dy-=.053f*at(age,.342f,.095f);
  anchor=mix(anchor,spot+V{dx,dy}*size,h);
 }
 void fit(View& v,int id,const Pose& q,float h,float landed,float hit){
  auto& d=v.detail;
  // Evaluate the actual skinned support points along world up. The
  // changing lowest limb sets center height. A shallow contact band
  // supplies the centre and width of the soft footprint in perspective.
  const auto& m=model(id);
  Projection camera(v,id);
  Mat bones[maxBones];m.skin(q,bones,v.headYaw,v.tailYaw,v.tailLift,d);
  float unit=themes[id].unit;
  float low=unit*10.f;
  contactPoints.clear();
  for(int j:m.support){
   const auto& a=m.vertices[j];
   Vec p{};
   for(int k=0;k<4&&a.w[k];k++)p+=bones[a.bone[k]].point(a.pos)*a.w[k];
   p=p-camera.center;
   float z=camera.up.dot(p);
   low=min(low,z);contactPoints.push_back({camera.x.dot(p),camera.back.dot(p),z});
  }
  if(id==Eevee){
   // Hinge the ear at its skull attachment, retaining both skins and
   // the dark rim. Flattening every vertex against the floor put the
   // two surfaces at the same depth and made the tip flicker.
   int lower=side<0,root=8+2*lower;
   Vec base=bones[root].point(Rig::earPivot(lower));
   float clearance=camera.up.dot(base-camera.center)-low;
   float bend=0;
   for(int i:m.contacts[lower]){
    const auto& a=m.vertices[i];
    Vec r{};
    for(int k=0;k<4&&a.w[k];++k)r+=bones[a.bone[k]].point(a.pos)*a.w[k];
    r=r-base;
    // Height under rotation about -side Y is fixed + u*cos + v*sin.
    float fixed=clearance+camera.up.y*r.y;
    float u=camera.up.x*r.x+camera.up.z*r.z;
    float v=side*(camera.up.z*r.x-camera.up.x*r.z);
    if(u+fixed>.002f||v<=.001f)continue;
    float length=sqrt(u*u+v*v);
    float stop=clamp((.002f-fixed)/length,-1.f,1.f);
    bend=max(bend,asin(stop)-atan2(u,v));
   }
   d.earSupport[lower]=-side*min(1.08f,bend)*smooth(.1f,.84f,h);
  }
  float mass=0,sx=0,sy=0,xx=0;
  for(auto p:contactPoints){
   float k=sq(max(0.f,1-(p.z-low)/(.152f*unit)));
   mass+=k;sx+=p.x*k;sy+=p.y*k;xx+=sq(p.x)*k;
  }
  mass=max(.001f,mass);sx/=mass;sy/=mass;
  float spread=sqrt(max(.0f,xx/mass-sq(sx)));
  float scale=v.zoom/unit,cp=cos(v.pitch),sp=sin(v.pitch);
  v.floorZ=low;v.contact=h;
  float offset=low*scale*cp;
  v.shade={sx*scale*.67f,-offset-sp*sy*scale*.67f+.015f*landed};
  v.span=clamp(.198f+1.68f*spread*scale+.026f*landed,.232f,.58f);
  v.shadow=h*(.46f+.42f*landed+.12f*hit);
 }
};
}
