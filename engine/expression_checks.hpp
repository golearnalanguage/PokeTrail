#pragma once
// In-process virtual input only. Test the exact Pet, rig and projection
// used by the desktop overlay. No window, user settings or OS events.
static void strikeQA(){
 library.active=readSample(Snivy);
 int cases=0,shots=0;
 for(int hz:{30,60,120,144,240})for(int gap:{0,MaxDistance}){
  for(int kind=0;kind<7;++kind){
   const float dt=1.f/hz;
   auto pet=makePet(Snivy,50,gap);
   for(int j=0;j<hz*2;j++)pet.advance(pet.tip,dt);
   auto frame=[&](float t){return int(round(t*hz));};
   bool dbl=kind>=1&&kind<=3,together=kind==4,hold=kind>=5;
   float delay=kind==1?.086f:kind==2?.201f:.386f;
   int step=max(1,frame(.049f));
   float peak[2]{},when[2]{},mismatch=0,grip=0;
   int crossings[2]{};bool seen[2]{};
   for(int j=0;j<2*hz;++j){
    if(together){
     if(j==0)pet.event(Event::Right);
     if(j==step)pet.event(Event::RightUp);
    }else{
     if(j==0||(dbl&&j==frame(delay)))pet.event(Event::Down);
     if(j==(hold?hz:step)||(dbl&&j==frame(delay)+step))pet.event(Event::Up);
    }
    auto next=pet.tip;
    if(kind==6&&j<hz)next.x+=550*dt;
    pet.advance(next,dt);
    auto& a=pet.view.strike;
    for(int k=0;k<2;k++){
     if(a[k].length>peak[k]){peak[k]=a[k].length;when[k]=j*dt;}
     if(a[k].length>.9f&&!seen[k]){seen[k]=true;++crossings[k];}
     if(a[k].length<.5f)seen[k]=false;
    }
    mismatch=max(mismatch,abs(a[0].length-a[1].length));
    grip=max(grip,pet.view.snare);
    if(a[0].length>.958f||a[1].length>.958f){
     pet.body.render(Snivy,pet.rig.pose,pet.view,50);
     for(int k=0;k<2;k++)if(a[k].length>.95f){
      demand(pet.body.tendril[k].len()>19,"visible lash did not extend");
      ++shots;
     }
    }
   }
   demand(crossings[0]==!hold&&crossings[1]==(together||dbl),"wrong number of vine contacts");
   if(hold)demand(grip>.96f&&peak[0]==0&&peak[1]==0,"tap preceded a long press");
   else demand(grip<.01f,"attack changed grip state");
   if(dbl)demand(when[1]-when[0]>.186f,"double click did not play left then right");
   if(together)demand(mismatch<.00001f,"right click was not paired");
   demand(!pet.attack.active(),"vine persisted after release");
   ++cases;
  }
 }
 printf("Snivy: %d input sequences and %d projected vine contacts\n",cases,shots);
}
static void vineOverlapQA(){
 library.active=readSample(Snivy);
 int cases=0;
 float worst=0;
 for(int hz:{30,60,120,144,240})for(int gap:{0,MaxDistance}){
  const float dt=1.f/hz;
  for(int mode=0;mode<5;mode++){
   auto p=makePet(Snivy,50,gap);
   for(int j=0;j<hz;j++)p.advance(p.tip,dt);
   // Begin an attack while the last wheel impulse is still winding down.
   // In the other direction a renewed scroll/hold has priority.
   bool spinFirst=mode<3;
   if(spinFirst){
    for(int j=0;j<max(1,hz/3);j++){
     if(j%max(1,hz/12)==0)p.event(Event::Wheel,1);
     p.advance(p.tip,dt);
    }
   }
   int count[2]{};bool extended[2]{};
   float first[2]{9,9},hold=0;
   for(int j=0;j<2*hz;++j){
    if(j==0){
     if(mode==2){p.event(Event::Right);p.event(Event::RightUp);}
     else {p.event(Event::Down);p.event(Event::Up);}
    }
    if(j==hz/10){
     if(mode==1){p.event(Event::Down);p.event(Event::Up);}
     if(mode==3)p.event(Event::Wheel,-1);
     if(mode==4)p.event(Event::Down);
    }
    if(mode==4&&j==hz)p.event(Event::Up);
    p.advance(p.tip,dt);
    hold=max(hold,p.view.snare);
    for(int k=0;k<2;k++){
     float length=p.view.strike[k].length;
     if(length>.90f&&!extended[k]){
      ++count[k];first[k]=min(first[k],j*dt);extended[k]=true;
     }
     if(length<.4f)extended[k]=false;
    }
    demand(!p.wheel.turning()||!spinFirst||p.view.strike[0].length<.05f,"whip through spinning body");
   }
   demand(!p.attack.active()&&!p.wheel.active(),"action clock left running");
   if(spinFirst){
    demand(count[0]==1&&count[1]==(mode!=0),"lost or duplicate tap after scroll");
    if(mode==1)demand(first[1]-first[0]>.18f,"post-roll order");
    if(mode==2)demand(first[1]==first[0],"post-roll pair separated");
   }else if(mode==3)demand(!count[0]&&!count[1],"old attack resurfaced after wheel");
   else demand(hold>.96f,"hold did not take over");
   ++cases;
  }
  if(gap==0){
   auto p=makePet(Snivy,50,0);
   for(int j=0;j<2*hz;++j)p.advance(p.tip,dt);
   p.event(Event::Down);p.event(Event::Up);
   float best=100;
   for(int j=0;j<hz/2;++j){
    p.advance(p.tip,dt);
    if(p.view.strike[0].length>.96f){
     p.body.render(Snivy,p.rig.pose,p.view,50);
     best=min(best,(p.anchor+p.body.tendril[0]-p.tip).len());
    }
   }
   worst=max(worst,best);
  }
 }
 printf("Snivy: %d action handoffs, worst closest approach at 50 px %.3f px\n",cases,worst);
 demand(worst<2.75f,"tip missed the target");
}
static void compactQA(){
 for(int id:{Piplup,Eevee}){
  library.active=readSample(id);
  auto& m=model(id);Pose q{};View v;
  m.sample(q,0,0);rollPose(id,q,v,1,0,-1);
  Projection cam(v,id);Mat bones[maxBones];m.skin(q,bones);
  // Support radius about the actual rotation axis, rather than a box
  // fitted separately to each angle. An eccentric tuck must fail too.
  float radius[72]{};
  for(auto& vert:m.vertices){
   Vec p{},n{};
   for(int k=0;k<4&&vert.w[k];++k)p+=bones[vert.bone[k]].point(vert.pos)*vert.w[k];
   v.rounded.fold(p,n,cam.center);
   Vec d=p-cam.center;
   for(int j=0;j<72;j++)radius[j]=max(radius[j],d.y*cos(j*tau/72)+d.z*sin(j*tau/72));
  }
  float sum=0,second=0,low=1,high=0;
  for(float r:radius){sum+=r;second+=r*r;low=min(low,r);high=max(high,r);}
  float mean=sum/72,cv=sqrt(max(0.f,second/72-mean*mean))/mean;
  printf("Roll %d: radial variation %.2f%%, ratio %.3f, diameter %.3f\n",themes[id].dex,
         100*cv,low/high,2*mean*v.zoom/themes[id].unit);
  demand(cv<.067f&&low/high>.79f&&mean*v.zoom>.292f*themes[id].unit,"lopsided or tiny ball");
  // Scroll while crossing both horizontal and vertical axes. A static
  // side view can look round, but loses the heading of the moving body.
  for(int hz:{30,60,120,144,240}){
   auto p=makePet(id,65,50);V cursor=p.tip;
   float travel=0,peak=0,last=p.view.yaw;
   for(int j=0;j<hz*5;j++){
    float t=float(j)/hz;
    cursor+=dir(1.92f*t)*(565.f/hz);
    if(t<4.f&&!(j%max(1,hz/12)))p.event(Event::Wheel,t<2?1.f:-1.f);
    p.advance(cursor,1.f/hz);
    float change=abs(wrap(p.view.yaw-last));last=p.view.yaw;
    if(t>.58f&&t<3.95f){
     demand(p.wheel.fold()>.988f,"unfurled during a wheel reversal");
     demand(abs(wrap(p.view.yaw-p.path.yaw.a))<.09f,"wheel view stopped following");
     travel+=change;
    }
    if(t>.55f)peak=max(peak,change*hz);
   }
   demand(travel>5.5f&&peak<8.f&&!p.wheel.active(),"wheel heading froze or snapped");
  }
 }
 library.active=readSample(Rowlet);
 for(int hz:{30,60,144,240}){
  auto p=makePet(Rowlet,62);
  float travel[2]{},last=p.view.yaw;
  for(int j=0;j<hz*4;j++){
   float t=float(j)/hz;
   if(j%max(1,hz/12)==0&&t<2.7f)p.event(Event::Wheel,t<1.2f?1.f:-1.f);
   p.advance(p.tip,1.f/hz);
   auto& v=p.view;
   demand(v.flip==0&&v.tumble==0&&Projection(v,Rowlet).up.z>.9999f,"Rowlet tilted the spin axis");
   if(t>.3f&&t<2.7f){
    demand(p.wheel.fold()>.98f,"Rowlet opened between wheel reports");
    travel[t>1.32f]+=wrap(v.yaw-last);
   }
   last=v.yaw;
  }
  demand(travel[0]>tau*1.65f&&travel[1]<-tau*2&&!p.wheel.active(),"wheel direction or return");
 }
 printf("Rowlet: upright through 4 rates, reverse and recovery\n");
}
static void expressionQA(){
 int timelines=0,samples=0;
 for(int i=0;i<Total;i++){
  if(optional(i))library.active=readSample(i);
  for(int hz:{30,60,144,240}){
   float dt=1.f/hz;
   auto p=makePet(i,50,35),b=makePet(i,50,35);
   b.cfg.effects=false;
   int seen=0;
   float charge=0;
   for(int j=0;j<12*hz;++j){
    p.advance(p.tip,dt);b.advance(b.tip,dt);
    if(p.gestures.active())seen|=1<<int(p.gestures.kind);
    if(p.breath.active())seen|=1<<IdleGestures::Play;
    demand(!b.view.play.weight&&!b.view.charge&&!b.breath.active(),"muted visual effects");
    if(i!=Ember)demand((p.anchor-b.anchor).len()<.001f,"effect changed the anchor");
    charge=max(charge,p.view.charge);
    if(j%max(1,hz/8)==0){checkPose(p);checkPose(b);}
    ++samples;
   }
   if(i==Eevee){
    demand((seen&3)==3&&p.gestures.perched()&&p.gestures.doze>.99f,"missing seat or seated nap");
    demand(b.gestures.perched()&&b.gestures.doze>.99f,"muted effects displaced seat");
   }else demand((seen&7)==7,"missing idle cue");
   if(i==Emolga||i==Pika)demand(charge>.84f,"missing idle discharge");
   demand(p.nap>1&&(!p.gestures.active()||p.gestures.perched())&&!p.view.play.weight,"idle displaced sleep");
   ++timelines;
  }
  // Text recognition and repeated resize reports must not interrupt
  // a resting hover. They may change opacity or mute small accents.
  for(int kind=0;kind<2;kind++){
   auto a=makePet(i,50),b=makePet(i,50);
   a.cfg.effects=b.cfg.effects=false;
   for(int j=0;j<1248;j++){
    bool beam=(j/7)%2!=0;
    a.advance(a.tip,1.f/120,false,beam,false,beam&&kind==0,beam&&kind==1?Pin::Horizontal:Pin::Dot);
    b.advance(b.tip,1.f/120);
    demand((a.anchor-b.anchor).len()<.001f&&abs(a.view.yaw-b.view.yaw)<.00001f,"text changed idle pose");
    ++samples;
   }
   ++timelines;
  }
 }
 printf("Expressions: %d timelines, %d updates, effects, text, resize and sleep\n",timelines,samples);
}
static void returnToRestQA(){
 int stops=0,wakes=0;
 for(int i=0;i<Total;i++){
  if(optional(i))library.active=readSample(i);
  for(int hz:{30,60,144,240})for(int gap:{0,MaxDistance}){
   const float dt=1.f/hz;
   auto p=makePet(i,50,gap);
   V home=p.tip;
   for(int j=0;j<12*hz;++j)p.advance(home,dt);
   demand(p.nap>1,"did not nap before wake-up");
   for(int j=0;j<hz/2;j++){
    float f=smooth(0.f,.50f,(j+1)*dt);
    p.advance(home+V{17,-8}*sq(sin(pi*f)),dt);
   }
   int starts=0;bool prior=false;
   for(int j=0;j<3*hz;++j){
    p.advance(home,dt);
    bool look=p.gestures.active()&&p.gestures.kind==IdleGestures::Curious;
    if(look&&!prior){
     ++starts;
     demand(p.gestures.age<=dt+.0001f&&!p.path.movingHome,"joined gesture in the middle of parking");
    }
    prior=look;
    if(j%(hz/3)==0)checkPose(p);
   }
   if(starts!=1)printf("Missed stop %d at %d Hz gap %d: %d\n",themes[i].dex,hz,gap,starts);
   demand(starts==1,"missed or repeated second-stop gesture");
   ++wakes;
   for(int j=0;j<hz/4;++j)p.advance(home+V{(j+1)*490.f*dt,0},dt);
   demand(!p.gestures.active()&&!p.view.play.weight,"idle followed into run");
  }
  // Short rests must vary too. Alternate sides over the full cycle,
  // keeping the start of each gesture continuous at different rates.
  for(int n=0;n<6;++n){
   auto p=makePet(i,50,35);p.gestures.visit=n;
   float dt=1.f/90;
   int seen=0;
   for(int j=0;j<945;++j){
    p.advance(p.tip,dt);
    auto& g=p.gestures;
    if(g.active())seen|=1<<int(g.kind);
    if(j%9==0)checkPose(p);
   }
   int count=0;for(;seen;seen>>=1)count+=seen&1;
   demand(count>=2,"missing gesture variation");
   ++stops;
  }
 }
 printf("Idle: %d wake, park, interrupt runs, %d repeated stops\n",wakes,stops);
}
static void hoverSpacingQA(){
 int count=0;
 float worst=0;
 for(int id:{Mew,Jirachi}){
  if(optional(id))library.active=readSample(id);
  for(int hz:{60,144})for(int size:{32,50,62,112})for(int extra:{8,16,24,35,MaxDistance}){
   auto pet=makePet(id,size,0),spaced=makePet(id,size,extra);
   V target=pet.tip;float step=1.f/hz;
   for(int j=0;j<6*hz;++j){
    if(j>=hz&&j<3*hz)target.x-=size*2.12f*step;
    pet.advance(target,step);spaced.advance(target,step);
   }
   V stride=(spaced.path.offset()-pet.path.offset())*float(size);
   float error=(spaced.anchor-pet.anchor-stride).len();
   worst=max(worst,error);
   demand(error<.006f*size,"resting gap changed the flight gesture");
   demand(abs(spaced.gestures.age-pet.gestures.age)<step,"offset affected gesture clock");
   ++count;
  }
 }
 printf("Hover: %d spacing comparisons, maximum residual %.3f px\n",count,worst);
}
static void expressiveQA(){
 strikeQA();vineOverlapQA();compactQA();expressionQA();returnToRestQA();hoverSpacingQA();library.active.reset();
}
