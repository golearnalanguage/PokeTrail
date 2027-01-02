#pragma once
// Timing and input are synthetic. Never move the OS cursor, change its
// ownership, or depend on the refresh rate of the build machine.
namespace flight_checks {
static void clocks(){
 int profiles=0;
 for(double hz:{59.94,60.,90.,119.88,143.98,165.,240.})for(int initial=0;initial<12;initial++){
  double period=1./hz,phase=100.;
  DesktopClock c;
  c.measure(phase,period,floor(hz),phase+.6*period);
  double due=phase+initial/12.*period,last=-1;
  for(int n=0;n<220;n++){
   double now=due+.00025*(1.+sin(n*1.691));
   double finish=now+period*(.229+.055*sin(n*.336));
   double next=c.next(due,now,finish,floor(hz),true);
   demand(next-due>.91*period&&next-due<1.09*period,"cadence pulled or doubled a frame");
   double slot=floor((finish-phase)/period);
   if(n>=24)demand(slot==last+1,"two presents on one compositor interval");
   last=slot;due=next;
  }
  double late=due+period*2.65;
  demand(DesktopClock::poseTime(due,late,due-period,hz)==late,"late frame frozen");
  demand(c.next(due,late,late+.001,hz,true)>late+.90*period,"late frame followed by burst");
  c.measure(phase,period,hz,phase+3);
  demand(c.period==0,"accepted stale cadence");
  c.measure(phase,period,hz+12,phase+.5*period);
  demand(c.period==0,"wrong display cadence");
  profiles++;
 }
 printf("Frame clock: %d display/phase combinations and stall recovery\n",profiles);
}
static void timing(int id){
 if(optional(id))library.active=readSample(id);
 else library.active.reset();
 int series=0,samples=0;float peak=0,departure=0;
 for(int hz:{60,90,120,144,165,240})for(int poll:{125,1000})for(int power:{0,56,100}){
  double step=1./hz,previous=0;
  auto p=makePet(id,56,35);
  p.cfg.power=power;p.screen=rect(-50000,-50000,100000,100000);p.reset({400,400});
  V before=p.anchor;float speed=1800;double sum=0;int n=0;
  for(int j=1;j<hz*3;j++){
   double due=j*step,now=due+.00048*(1+sin(1.93*j+.31*sin(j*.5)));
   double stamp=DesktopClock::poseTime(due,now,previous,hz);
   float x=round(float(speed*floor((now+.00019)*poll)/poll));
   V cursor{400+x,400};
   p.advance(cursor,float(stamp-previous));
   demand((p.tip-cursor).len2()<.0001f,"flight moved the hotspot");
   if(j>=hz){
    float ratio=(p.anchor.x-before.x)*hz/speed;
    float error=abs(ratio-1);
    peak=max(peak,error);
    sum+=error*error;n++;
   }
   previous=stamp;before=p.anchor;
  }
  demand(sqrt(sum/n)<.12&&peak<.29f,"uneven cruise on repeated mouse samples");
  series++;samples+=n;
 }
 printf("Follow %d: %d profiles, %d steady steps, maximum speed error %.1f%%\n",id,series,samples,100*peak);
 if(!hovering(id)&&id!=Emolga)return;
 for(int hz:{60,120,144,240})for(int gap:{0,35,MaxDistance}){
  auto pet=makePet(id,56,gap);pet.cfg.power=0;
  float dt=1.f/hz;
  for(int j=0;j<hz;j++)pet.advance({400,400},dt);
  float start=-1;
  for(int j=1;j<=hz*2;j++){
   float x=round(j*147.f*dt);pet.advance({400+x,400},dt);
   if(start<0&&pet.speed>14.7f)start=x;
  }
  demand(start>=0&&start<40,"waited for full spacing before takeoff");
  departure=max(departure,start);
  V stop=pet.tip;
  for(int j=0;j<hz*4;j++)pet.advance(stop,dt);
  auto rest=Pursuit::home(id,{1,-1})*56+Pursuit::restingRay(id,{1,-1})*float(gap);
  // The idle bow and breathing float are relative to the parking
  // point. Measure the support directly, then bound the visible drift.
  demand((pet.path.offset()*56-rest).len()<.12f,"flight changed the parking distance");
  float altitude=id==Jirachi?.065f:id==Mew?.041f:0.f;
  demand((pet.anchor-stop-rest-V{0,-altitude*56}).len()<.12f*56,"left the hover envelope");
 }
 printf("Flight %d: onset by %.0f px\n",id,departure);
}
// Measure travel after pointer motion stops, before the walk
// home. Comparing the moving distance alone would mask a fixed offset.
static void chaseRoom(){
 int count=0;float low=1e6f,high=0;
 for(int id:{Pika,Mew,Emolga})for(int hz:{60,144,240})for(int poll:{125,1000}){
  auto run=[&](float size,int gap,float power,int speed){
   Pursuit p;V start{400,400},side{1,-1},prev=start;
   p.reset(id,side,start,size,float(gap));
   V home=p.offset()*size;
   float stop=0,travel=0;
   for(int j=1;j<=hz*5;j++){
    // End on an exact report boundary, even at 125 Hz on 240 Hz.
    int report=min(j,hz)*poll/hz;
    V cursor=start+V{round(speed*float(report)/poll),0};
    p.update(id,side,cursor,cursor-prev,size,1.f/hz,power,false,0,0,{},0,0,float(gap));
    if(j==hz)stop=p.feet.x;
    if(j==hz+int(.45f*hz))travel=p.feet.x-stop;
    if(gap&&j>hz&&j<hz*1.6f)demand(p.feet.x<cursor.x,"ran past stopped marker");
    prev=cursor;
   }
   demand((p.offset()*size-home).len()<.12f,"follow inertia moved the resting point");
   count++;
   return travel;
  };
  for(int speed:{660,2100}){
   float prior=0,base=0;
   for(int gap:{0,7,18,35,MaxDistance}){
    float slow=run(50,gap,0,speed);
    float mid=run(50,gap,.56f,speed),fast=run(50,gap,1,speed);
    demand(slow>mid&&mid>fast,"speed control lost its order");
    if(!gap)base=slow;
    else demand(slow>prior+3.f,"extra gap only changed parking");
    prior=slow;
   }
   float gain=prior-base;
   low=min(gain,low);high=max(gain,high);
   demand(gain>.59f*MaxDistance,"not enough catch-up travel at maximum gap");
  }
  // A small character and a fast flick are the hardest case to brake.
  run(32,MaxDistance,0,9500);
 }
 printf("Chase spacing: %d strokes, added catch-up %.2f..%.2f px\n",count,low,high);
}
static void wave(){
 library.active=readSample(Jirachi);
 auto& m=model(Jirachi);
 float top=0,travel=0;
 for(int hz:{60,144,240}){
  const float dt=1.f/hz;
  auto p=makePet(Jirachi,56,35);p.cfg.power=0;
  p.screen=rect(-100000,-100000,200000,200000);
  V before[2]{};
  for(int j=0;j<4*hz;j++){
   p.advance({400+1160.f*(j*dt),400},dt);
   if(j<hz)continue;
   auto& v=p.view;Mat b[maxBones];m.skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   Projection camera(v,Jirachi);Vec end[2]{};int count[2]{};
   for(auto& u:m.vertices)if(u.bone[0]==55||u.bone[0]==61){
    int side=u.bone[0]==61;end[side]+=contact_checks::skinned(u,b);count[side]++;
   }
   for(int k=0;k<2;k++){
    demand(count[k]>0,"flight streamer missing");
    V tip=camera.apply(end[k]*(1.f/count[k]),v)*(56/themes[Jirachi].unit);
    if(j>hz){
     float shift=(tip-before[k]).len();travel+=shift;top=max(top,shift*hz);
    }
    before[k]=tip;
   }
  }
 }
 demand(top<80&&travel>120,"whipping or frozen streamers in flight");
 printf("Jirachi streamers: local peak %.1f px/s, cumulative travel %.1f px\n",top,travel);
}
// Check the live pose at the user's 50 px setting. Compare the actual
// model extents before the constant-width outline is added.
static void dimensions(){
 int pairs=0;
 for(int id=0;id<Total;id++){
  library.active=optional(id)?readSample(id):nullptr;
  auto p=makePet(id,50,17);
  for(int j=0;j<25;j++)p.advance(p.tip,1.f/60);
  float gain=id==Eevee||id==Jirachi||id==Emolga||id==Snivy?1.1f:1.f;
  auto v=p.view;
  Body a,b;a.render(id,p.rig.pose,v,50);
  v.zoom=id==Karp?1.13f:1.f;
  b.render(id,p.rig.pose,v,50);
  float rim=2.f*(v.rim+1.4f);
  demand(abs(width(a.outlineBox)-rim-(width(b.outlineBox)-rim)*gain)<.01f&&
         abs(height(a.outlineBox)-rim-(height(b.outlineBox)-rim)*gain)<.01f,
         "wrong companion magnification");
  demand(p.drawSize()==50&&p.cfg.distance==17,"magnification changed user settings");
  pairs++;
 }
 printf("Cursor proportions: %d paired rasters at 50 px\n",pairs);
}
// Pitch in the rig's sagittal plane. Camera roll or moving the whole
// sprite upward must not pass for levelling out at speed.
static void airspeed(){
 library.active=readSample(Emolga);
 auto& m=model(Emolga);
 vector<int> trunk;
 for(int j=0;j<int(m.vertices.size());++j){
  int joint=m.vertices[j].bone[0];
  if(joint==5||joint==29)trunk.push_back(j);
 }
 auto tilt=[&](const Pet& pet){
  const auto& v=pet.view;Mat bones[maxBones];Vec sum[2]{};int n[2]{};
  m.skin(pet.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  for(int i:trunk){
   auto& u=m.vertices[i];int group=u.bone[0]==29;
   sum[group]+=contact_checks::skinned(u,bones);++n[group];
  }
  demand(n[0]&&n[1],"missing Emolga neck or hip");
  Vec back=sum[0]*(1.f/n[0])-sum[1]*(1.f/n[1]);
  return atan2(back.z,-back.y)/rad;
 };
 int trials=0;float largest=0,low=1,maxDip=0;
 for(int hz:{30,60,144,240})for(int gap:{0,17,MaxDistance})for(int power:{0,100})for(int sign:{-1,1}){
  auto p=makePet(Emolga,50,gap);
  p.cfg.power=power;float dt=1.f/hz,dx=0;
  V origin=p.tip;
  auto push=[&](float speed){
   float prior=p.glide.height.x;dx+=speed*dt;
   V at=origin+V{round(sign*dx),0};
   p.advance(at,dt);
   demand((p.tip-at).len2()<.0001f,"gliding moved the marker");
   demand(abs(p.glide.height.x-prior)<8.f*dt,"altitude stepped");
  };
  float prev=100;
  for(float speed:{72.f,240.f,340.f,420.f,660.f,1210.f}){
   float angle=0,n=0;
   for(int j=0;j<hz;j++){
    push(speed);
    if(j*dt>.75f){angle+=tilt(p);n++;}
   }
   angle/=n;
   if(speed<=340)demand(angle>65&&p.glide.height.x<.02f&&p.glide.spread.x<.02f,"took off during the run-up");
   else demand(p.glide.height.x>.97f&&p.glide.lift(p.bank.x)>.38f,"low or incomplete takeoff");
   demand(angle<prev-3,"no additional pitch at higher speed");
   prev=angle;
  }
  largest=max(largest,abs(prev));
  demand(abs(prev)<7.f,"body not parallel at high speed");
  float start=p.glide.lift(p.bank.x);
  for(int j=0;j<hz;j++){
   push(-1210);
   low=min(low,p.glide.height.x);
   maxDip=max(maxDip,start-p.glide.lift(p.bank.x));
  }
  for(int j=0;j<hz;j++)push(0);
  demand(p.glide.height.x<.01f&&p.glide.spread.x<.02f&&abs(p.view.detail.glidePitch)<.01f,
         "did not fold and land");
  trials++;
 }
 demand(low>.90f&&maxDip<.115f,"landed on a fast reversal");
 printf("Air speed: %d ramps, fastest angle %.1f deg, maximum turn dip %.2f px\n",trials,largest,maxDip*50);
}
// A short flick and a fast run are different inputs. Sample both the real
// stride and the trigger on displays faster than a 125 Hz mouse.
static void runway(){
 library.active=readSample(Emolga);
 auto& m=model(Emolga);
 vector<int> paw;
 for(int i=0;i<int(m.vertices.size());++i){
  int b=m.vertices[i].bone[0];
  if(b==33||b==39)paw.push_back(i);
 }
 auto step=[&](const Pet& p){
  Mat b[maxBones];const auto& v=p.view;
  m.skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  float y[2]{};int n[2]{};
  for(int i:paw){
   auto& a=m.vertices[i];int k=a.bone[0]==39;
   y[k]+=contact_checks::skinned(a,b).y;n[k]++;
  }
  demand(n[0]&&n[1],"missing paws");
  return abs(y[0]/n[0]-y[1]/n[1])/themes[Emolga].unit;
 };
 int count=0;
 float shortest=2,latest=0,minGain=2;
 for(int hz:{30,60,144,240})for(int poll:{125,1000})for(int power:{0,100})for(int gap:{0,MaxDistance}){
  auto p=makePet(Emolga,50,gap);p.cfg.power=power;
  V origin=p.tip;
  float dt=1.f/hz,at=0;int ticks=0;
  auto move=[&](float speed){
   float now=float(++ticks)/hz;
   float elapsed=now-floor(now*poll+.0001f)/poll;
   at+=speed*dt;
   p.advance(origin+V{-round(at-elapsed*speed),0},dt);
  };
  for(int j=0;j<hz/2;j++)move(0);
  for(int j=0;j<hz;++j){
   move(j<hz*.078f?1150.f:0.f);
   demand(p.glide.height.x<.01f&&!p.glide.airborne,"brief flick started a flight");
  }
  float cadence=0,spread=0,walk=0;
  for(float speed:{86.f,212.f,335.f}){
   float sum=0,amplitude=0,n=0;
   for(int j=0;j<hz;++j){
    move(speed);
    demand(p.glide.height.x<.01f&&!p.glide.airborne,"premature flight");
    if(j*dt>.49f){sum+=p.beat.x;amplitude=max(amplitude,step(p));n++;}
   }
   demand(sum/n>cadence+.23f&&amplitude>spread+.004f,"feet stopped accelerating");
   cadence=sum/n;spread=amplitude;
   if(speed==86)walk=spread;
  }
  minGain=min(minGain,spread/walk);
  float first=-1;
  for(int j=0;j<hz;++j){
   move(650);
   if(p.glide.height.x>.04f&&first<0)first=(j+1)*dt;
  }
  demand(first>.09f&&first<.34f&&p.glide.height.x>.98f,"no measured run-up or late takeoff");
  shortest=min(shortest,first);latest=max(latest,first);
  for(int j=0;j<hz;++j){
   move(355.f+50.f*sin(tau*j*4.f/hz));
   demand(p.glide.height.x>.95f,"flutter at launch speed");
  }
  for(int j=0;j<hz;++j)move(158);
  demand(p.glide.height.x<.01f&&p.beat.x>2.5f,"failed to land into a jog");
  count++;
 }
 demand(minGain>1.23f,"running paws barely opened");
 printf("Run-up: %d speed ramps, minimum stride gain %.1f%%, onset %.3f to %.3f s\n",count,(minGain-1)*100,shortest,latest);
}
static void run(){
 dimensions();airspeed();runway();clocks();chaseRoom();
 for(int id=0;id<Total;id++)timing(id);
 wave();
 library.active.reset();
}
}
