#pragma once
// Exercise the real skin and desktop gestures in isolation. The checks
// consume the same local revision-one rigs a returning user already has.
namespace quiet_checks {
static void sit(){
 library.active=readSample(Eevee);
 const auto& m=model(Eevee);
 float worst=0,drift=0,peak=0;int samples=0;
 for(int hz:{30,60,144,240})for(int size:{32,60,112})for(int gap:{0,35}){
  auto pet=makePet(Eevee,size,gap);
  float dt=1.f/hz,hold=0;
  Vec feet[2]{};
  for(int k=0;k<hz*14;k++){
   pet.advance(pet.tip,dt);
   if(pet.gestures.seated()<.999f||pet.gestures.age<.31f*pet.gestures.duration)continue;
   const auto& v=pet.view;
   Mat b[maxBones];m.skin(pet.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   Vec center[2]{};int n[2]{};
   float bottom=1,sole[2]={1,1};
   for(auto& vert:m.vertices){
    int j=vert.bone[0];
    if(j!=2&&j!=43&&j!=47)continue;
    Vec p=contact_checks::skinned(vert,b);
    if(j==2){bottom=min(bottom,p.z);continue;}
    int foot=j==47;
    center[foot]+=p;n[foot]++;sole[foot]=min(sole[foot],p.z);
   }
   worst=max(worst,abs(bottom));
   for(int j=0;j<2;j++){
    demand(n[j]>0&&abs(sole[j])<.002f,"Eevee lifted a front pad");
    center[j]=center[j]*(1.f/n[j]);if(!hold)feet[j]=center[j];
    drift=max(drift,(center[j]-feet[j]).len());
   }
   hold+=dt;samples++;
  }
  demand(hold>8.f&&pet.gestures.perched()&&pet.gestures.seated()>.999f,"left the seat without input");
  demand(pet.nap>3&&pet.gestures.doze>.999f&&!pet.view.play.weight,"did not nod off in place");
 }
 // Track tail speed at the troublesome handoff, in body lengths/s.
 auto pet=makePet(Eevee,60,35);
 vector<Vec> prior(m.vertices.size());
 for(int k=0;k<8*120;k++){
  pet.advance(pet.tip,1.f/120);
  if(!pet.gestures.sitting||!pet.gestures.active())continue;
  auto& v=pet.view;
  Mat b[maxBones];m.skin(pet.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  for(int j=0;j<int(m.vertices.size());j++)if(m.vertices[j].bone[0]==51){
   auto p=contact_checks::skinned(m.vertices[j],b);
   if(prior[j].len()>0)peak=max(peak,(p-prior[j]).len()*120/themes[Eevee].unit);
   prior[j]=p;
  }
 }
 printf("Sit: %d supported frames, rump error %.2f mm, pad drift %.2f mm, peak tail %.2f/s\n",samples,worst*1000,drift*1000,peak);
 demand(worst<.0015f&&drift<.0005f&&peak<2.58f,"Eevee contact or tail discontinuity");
}
static void wish(){
 library.active=readSample(Jirachi);
 int tracks=0;
 for(int hz:{30,60,144,240})for(int size:{32,60,112})for(int gap:{0,35}){
  auto pet=makePet(Jirachi,size,gap);
  float dt=1.f/hz,light=0,streak=0;
  int starts=0,frames=0;bool visible=false,eyes=false;
  V first{},prev{};
  for(int k=0;k<8*hz;k++){
   pet.advance(pet.tip,dt);
   auto play=pet.view.play;
   float lids=pet.gestures.blink(Jirachi);
   if(lids>.80f&&lids<.86f&&play.phase>.22f&&play.phase<.34f&&play.weight>.9f)eyes=true;
   light=max(light,wishLight(play));
   auto star=WishStar::sample(play,pet.drawSize(),false);
   if(star.alpha<.035f){visible=false;continue;}
   auto center=pet.anchor+star.point;
   if(!visible){
    demand(eyes&&light>.94f,"meteor before wish");
    first=center;starts++;
   }else demand(center.x<prev.x&&center.y>prev.y,"meteor reversed");
   demand((center-pet.tip).len()>star.radius+5,"covered the marker");
   visible=true;prev=center;frames++;
   streak=max(streak,star.wake.len());
  }
  demand(starts==1&&frames*dt>.75f&&prev.y-first.y>.62f*size&&
         first.x-prev.x>.78f*size&&streak>.31f*size,"missing or truncated meteor");
  tracks++;
 }
 printf("Wish: %d closed-eye pulses and single diagonal trails\n",tracks);
}
// Compare lit and unlit versions of the same prayer. Project the three
// paper strips and both palm meshes independently of the lighting mask.
static void illumination(){
 const auto& m=model(Jirachi);
 auto pet=makePet(Jirachi,50);
 bool inspected=false;int closed=0;
 for(int k=0;k<9*120;k++){
  pet.advance(pet.tip,1.f/120);
  if(!pet.gestures.wishing||!pet.gestures.active())continue;
  closed+=pet.gestures.blink(Jirachi)>.80f;
  const auto& v=pet.view;
  if(inspected||v.play.phase<.266f||wishLight(v.play)<.9f)continue;
  inspected=true;
  Mat bones[maxBones];m.skin(pet.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  Projection camera(v,Jirachi);
  for(float size:{32.f,50.f,112.f,224.f}){
   R area[5];int hits[5]{},white[5]{};
   for(auto& r:area)r={1e6f,1e6f,-1e6f,-1e6f};
   for(auto& u:m.vertices){
    int joint=u.bone[0];
    int i=(joint>=8&&joint<=10)?0:(joint>=17&&joint<=19)?1:(joint>=22&&joint<=24)?2:joint==41?3:joint==47?4:-1;
    if(i<0)continue;
    auto pos=contact_checks::skinned(u,bones);
    include(area[i],camera.apply(pos,v)*(size/themes[Jirachi].unit),0.f);
   }
   View unlit=v;unlit.play.weight=0;
   Body a,b;
   a.render(Jirachi,pet.rig.pose,v,size);b.render(Jirachi,pet.rig.pose,unlit,size);
   demand(a.W==b.W&&a.H==b.H&&a.offX==b.offX&&a.offY==b.offY,"wish lighting changed geometry");
   for(int y=0;y<a.H;y++)for(int x=0;x<a.W;x++){
    C lit=a.pixels[y*a.W+x],dark=b.pixels[y*b.W+x];
    if(lit==dark)continue;
    V at{a.offX+x+.5f,a.offY+y+.5f};bool local=false;
    for(int i=0;i<5;i++){
     local|=contains(inset(area[i],-((i<3?.10f:.078f)*size+2)),at);
     // The blue paper regains red as it lights. Pale hands gain
     // cooler highlights even against an already-white chest.
     bool changed=i<3?int((lit>>16)&255)>int((dark>>16)&255)+20:int(lit&255)>int(dark&255)+12;
     if(contains(inset(area[i],-.5f),at)&&changed){
      hits[i]++;
      int red=(lit>>16)&255,green=(lit>>8)&255,blue=lit&255;
      if(red>196&&green>228&&blue>237&&blue>=red-5)white[i]++;
     }
    }
    demand(local,"wish light reached beyond the paper and hands");
   }
   for(int i=0;i<5;i++){
    int minimum=i<3?2:1;
    demand(hits[i]>=minimum,i<3?"one of the three paper strips was dark":"one of the palms was dark");
    demand(white[i]>=minimum,i<3?"paper strip lost its white light":"palm lost its white light");
   }
  }
 }
 demand(inspected&&closed>210,"wish bow was truncated");
 printf("Wish: three white strips and both palms at four sizes, eyes closed for %.2f s\n",closed/120.f);
}
// The wheel and wish are independent. Turning off effects preserves
// the spin trajectory and disables all emitted light.
static void crown(){
 library.active=readSample(Jirachi);
 int frames=0,litFrames=0;
 for(int hz:{30,60,144,240})for(int size:{32,50,112}){
  auto on=makePet(Jirachi,size,17),off=on;
  off.cfg.effects=false;
  Body a,b;
  float previous=0;
  for(int j=0;j<2*hz;j++){
   float t=float(j)/hz;
   if(j<hz&&j%max(1,hz/9)==0){
    float delta=j<hz/2?1.f:-1.f;
    on.event(Event::Wheel,delta);off.event(Event::Wheel,delta);
   }
   on.advance(on.tip,1.f/hz);off.advance(off.tip,1.f/hz);
   auto& v=on.view;
   demand(off.view.crownLight==0&&abs(v.yaw-off.view.yaw)<.0001f,"effects changed the spin");
   demand(!v.play.wish&&v.crownLight>=0&&v.crownLight<1.0001f,"wheel launched a wish");
   demand(abs(v.crownLight-previous)*hz<6.35f,"spin light stepped");
   previous=v.crownLight;frames++;
   if(t<.065f)demand(v.crownLight<.23f,"instant flash at scroll onset");
   if(t<.26f||t>.96f)continue;
   demand(v.crownLight>.84f,"light cut out on a notch or reversal");
   if(j%max(1,hz/12)!=0)continue;
   a.render(Jirachi,on.rig.pose,v,float(size));
   b.render(Jirachi,off.rig.pose,off.view,float(size));
   demand(a.W==b.W&&a.H==b.H&&a.offX==b.offX&&a.offY==b.offY,"spin light moved the sprite");
   int bright=0;
   for(int y=0;y<a.H;y++)for(int x=0;x<a.W;x++){
    C from=b.pixels[y*b.W+x],to=a.pixels[y*a.W+x];
    if(from==to)continue;
    demand(x>0&&x+1<a.W&&y>0&&y+1<a.H,"clipped crown bloom");
    if((from>>24)==255&&int(to&255)>int(from&255)+50)bright++;
   }
   demand(bright>size*size/42,"hood was dark during spin");
   litFrames++;
  }
  demand(!on.wheel.active()&&on.view.crownLight==0,"halo left after spin");
 }
 printf("Crown: %d frames, %d raster pairs, light follows the wheel through reversals\n",frames,litFrames);
}
// Every scroll pulse should fade in and out, even after a direction
// change. A new notch reuses the existing light, not a fresh flash.
static void crownFade(){
 int frames=0;float slope=0;
 for(int hz:{30,60,75,120,144,165,240})for(int trial=0;trial<4;++trial){
  WheelMotion wheel;float before=0,peak=0;
  float first=0,dim=0;
  int n=trial==3?6:2;
  for(int j=0;j<n*hz;++j){
   float time=(j+1.f)/hz;
   if(!j||(trial==1&&j==int(.594f*hz))||(trial==2&&j==int(.726f*hz))||
      (trial==3&&j<hz*5&&j%max(1,hz/20)==0))wheel.add(j<hz/2?1.f:-1.f,0);
   wheel.advance(1.f/hz,Jirachi);
   float level=wheel.crown();
   slope=max(slope,abs(level-before)*hz);
   if(level>.9f&&!first)first=time;
   if(trial==0){
    if(time<.39f)demand(level+.0002f>=before,"dipped while brightening");
    if(time>.45f)demand(level<=before+.0002f,"flashed on spin exit");
    if(time>.5f&&level<.10f&&!dim)dim=time;
   }
   if(trial==3&&time>.34f&&time<5.f)demand(level>.88f,"interrupted during continuous scroll");
   if(time>.70f&&time<.91f&&trial==1)demand(level>.20f,"restarted from dark");
   peak=max(peak,level);before=level;frames++;
  }
  demand(peak>.98f&&first>.22f&&first<.34f,"unnatural glow onset");
  if(!trial)demand(dim>.61f&&dim<.84f,"no gentle fade-out");
  demand(wheel.crown()==0&&!wheel.active(),"light did not settle");
 }
 demand(slope<6.35f,"glow derivative spiked");
 printf("Wheel fade: %d samples including re-entry, maximum change %.2f/s\n",frames,slope);
}
// A forward ray from the tag must not hit the front of the crown
// during the bow, the release or the return to neutral.
static void checkTag(){
 const auto& m=model(Jirachi);
 int count=0;
 float peak=0;
 for(int n:{0,2,3,4}){
  auto p=makePet(Jirachi,60);p.gestures.visit=n;
  for(int k=0;k<630;k++){
   p.advance(p.tip,1.f/60);
   if(!p.gestures.active()||p.gestures.kind!=IdleGestures::Play)continue;
   auto& v=p.view;Mat b[maxBones];m.skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   vector<Vec> skin(m.vertices.size());vector<Vec> tags;
   for(int j=0;j<int(skin.size());j++){
    auto& u=m.vertices[j];auto pos=contact_checks::skinned(u,b);
    skin[j]=pos;
    if(u.bone[0]>=8&&u.bone[0]<=10)tags.push_back(pos);
   }
   for(auto& f:m.faces){
    auto x=f.v[0],y=f.v[1],z=f.v[2];
    int bone=m.vertices[x].bone[0];
    if(bone<5||bone>7)continue;
    Vec a=skin[x],u=skin[y]-a,e=skin[z]-a;
    float den=u.x*e.z-u.z*e.x;if(abs(den)<1e-10)continue;
    for(auto& mark:tags){
     Vec d=mark-a;
     float i=(d.x*e.z-d.z*e.x)/den,j=(u.x*d.z-u.z*d.x)/den;
     if(i<0||j<0||i+j>1)continue;
     float delta=d.y-i*u.y-j*e.y;
     peak=max(peak,delta);
    }
   }
   count++;
  }
 }
 demand(count>600&&peak<.0001f,"blue tag inside the crown");
 printf("Wish tag: %d frames, peak penetration %.3f mm\n",count,1000*peak);
}
static void interruptions(){
 int cases=0;
 for(int id:{Eevee,Jirachi}){
  library.active=readSample(id);
  for(float phase:{.04f,.16f,.42f,.67f,.86f,1.61f})for(int action=0;action<4;action++){
   if(phase>1&&id!=Eevee)continue;
   auto p=makePet(id,60,35);float dt=1.f/120;
   while(p.time<15.f&&!(p.gestures.active()&&p.gestures.kind==IdleGestures::Play
          &&p.gestures.age>=phase*p.gestures.duration))p.advance(p.tip,dt);
   demand(p.time<15,"no interruption point");
   if(action==1||action==2)p.event(Event::Down);
   if(action==3)p.event(Event::Wheel,1);
   for(int j=0;j<58;j++){
    V at=p.tip;
    if(action==0||action==2)at+=V{2.f,.21f};
    if((action==1&&j==5)||(action==2&&j==46))p.event(Event::Up);
    p.advance(at,dt);checkPose(p);
    demand((at-p.tip).len()<.01f,"gesture moved the hotspot");
    if(j>30)demand(p.gestures.seated()==0&&!p.view.play.weight,"stale idle gesture");
   }
   ++cases;
  }
 }
 printf("Interrupted poses: %d movement, click, drag and wheel transitions\n",cases);
}
// A brief pause, returning to a selected partner or spending time with
// another species must not reset the next *played* signature gesture.
static void rotation(){
 using G=IdleGestures;
 int starts=0,portraits=0;
 for(int id:{Eevee,Jirachi}){
  library.active=readSample(id);
  for(int hz:{30,60,144,240}){
   float dt=1.f/hz;
   auto p=makePet(id,56,35);
   int seen=0;
   for(int round=0;round<6;round++){
    if(round==3)p.reset(p.tip);
    // Give both the ordinary rest and the interrupted one time to settle.
    bool play=false,accent=false,classic=false;
    for(int n=0;n<hz*12;n++){
     p.advance(p.tip,dt);
     auto& g=p.gestures;
     if(!g.active()||g.cancelling)continue;
     seen|=1<<g.kind;
     if(g.kind!=G::Play)continue;
     if(!play)++starts;
     play=true;
     demand((g.sitting||g.wishing)==(round%2==0),"idle variation repeated");
     if(id==Eevee){
      accent|=g.seated()>.999f;
      classic|=!g.sitting&&(p.view.detail.toe[2].z>.06f||p.view.detail.toe[3].z>.06f);
     }else{
      accent|=WishStar::sample(p.view.play,p.drawSize(),false).alpha>.62f;
      classic|=p.view.play.weight>.7f&&!p.view.play.wish&&abs(p.view.detail.arm[0].x)>.53f;
     }
    }
    demand(play&&accent!=classic&&accent==(round%2==0),"old or new gesture missing");
    demand(p.nap>1&&p.gestures.perched()==(id==Eevee&&round%2==0),"sleep after rotation");
    p.advance(p.tip+V{2,0},dt);
    if(round==1||round==3){
     auto pending=p.gestures.classicNext;
     for(int j=0;j<2*hz;++j)p.advance(p.tip,dt);
     p.advance(p.tip+V{-2,0},dt);
     demand(pending==p.gestures.classicNext,"short pause used the next variation");
    }
   }
   demand((seen&31)==31,"lost a listening, glance, stretch or curious pose");
   // One portrait stays visible across several wraps of its clock.
   G preview;
   int count=0;bool before=false;
   for(int j=0;j<60*hz;j++){
    preview.tick(id,fmod(j*dt,G::period),dt,true,true);
    bool active=preview.active()&&preview.kind==G::Play;
    if(active&&!before){
     demand((preview.wishing||preview.sitting)==(count%2==0),"portrait order");
     count++;portraits++;
    }
    demand(!preview.perched(),"stationary portrait blocked the next round");
    before=active;
   }
   demand(count==6,"portrait missed a turn");
  }
 }
 G wing;
 for(int round=0;round<6;round++){
  wing.restart();
  // Reopening the same card at the same time used to always glide.
  for(int j=0;j<541;j++)wing.tick(Emolga,j/60.f,1.f/60,true,true);
  demand(wing.active()&&wing.kind==G::Relax&&wing.soaring==(round%2==0),"lost Emolga stretch");
 }
 G switching;int visits[2]{};
 for(int id:{Jirachi,Eevee,Eevee,Jirachi,Jirachi,Eevee}){
  switching.restart();
  for(int j=0;j<248;j++)switching.tick(id,j/60.f,1.f/60,true,true);
  demand(switching.kind==G::Play,"portrait restart missed middle cue");
  demand(((visits[id-Eevee]++%2)==0)==(switching.wishing||switching.sitting),"shared species order");
 }
 printf("Idle rotation: %d live, %d portrait turns, all five cues\n",starts,portraits);
}
static void depart(){
 library.active=readSample(Eevee);
 const auto& m=model(Eevee);
 int cases=0;float worst=0;
 for(int hz:{30,60,144,240})for(int size:{32,56,112})for(int gap:{0,MaxDistance})for(int power:{0,100}){
  float dt=1.f/hz;
  auto still=makePet(Eevee,size,gap);still.cfg.power=power;
  int age=0;
  for(int wait:{6,15}){
   while(age<wait*hz){still.advance(still.tip,dt);age++;}
   demand(still.gestures.seated()>.999f,"expected seated start");
   for(V speed:{V{185,0},V{-580,0},V{0,1450},V{-2400,0},V{1,0}}){
    auto p=still;V home=p.anchor,tip=p.tip;
    bool small=speed.len()<5,lift=false;
    float motion=0,farthest=0;
    for(int k=1;k*dt<.64f;k++){
     float t=k*dt;V at=tip+speed*(small?1.f:t);
     p.advance(at,dt);
     demand((p.tip-at).len2()<1e-6f&&!p.nap&&p.anim.type!=Act::Wake,"seated wake blocked the pointer");
     float moved=(p.anchor-home).len()/size;
     farthest=max(farthest,moved*size);
     if(t<.09f)demand(moved<.0005f,"sliding before taking weight");
     if(p.gestures.seated()>.42f)worst=max(worst,moved);
     if(!small&&t<.245f&&!lift&&t>.073f){
      auto& v=p.view;Mat b[maxBones];m.skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
      int lead=p.riseStep.fore==2?43:47;
      float z=1;
      for(auto& u:m.vertices)if(u.bone[0]==lead)z=min(z,contact_checks::skinned(u,b).z);
      lift=z>.0035f;
     }
     if(!small&&moved>.06f)demand(lift,"translation before first paw lift");
     if(t>.26f)demand(!p.gestures.perched()&&!p.gestures.seated(),"seat persisted into chase");
     motion=max(motion,p.pace);
    }
    demand(small?(motion<.04f&&farthest<1.5f):lift&&!p.riseStep.active(),"step handoff or false sprint");
    cases++;
   }
  }
 }
 printf("Rise: %d starts, max travel while supported %.3f body lengths\n",cases,worst);
 demand(worst<.02f,"hips slid before takeoff");
}
// Track real ribbon tips through the yawn, sleep, an entire loop wrap
// and the place where the old six-second clamp used to freeze them.
static void streamers(){
 library.active=readSample(Jirachi);const auto& m=model(Jirachi);
 float sleepPeak=0,entryPeak=0,accel=0;
 int frames=0;
 for(int hz:{30,60,120,240}){
  float dt=1.f/hz;
  auto p=makePet(Jirachi,112,35);
  V last[2]{},vel[2]{};float travel[2]{};
  for(int j=0;j<hz*24;j++){
   p.advance(p.tip,dt);
   if(j<hz*10)continue;
   auto& v=p.view;Mat b[maxBones];m.skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   Projection camera(v,Jirachi);Vec tip[2]{};int n[2]{};
   for(auto& u:m.vertices)if(u.bone[0]==55||u.bone[0]==61){
    int side=u.bone[0]==61;
    tip[side]+=contact_checks::skinned(u,b);n[side]++;
   }
   for(int k=0;k<2;k++){
    demand(n[k]>0,"missing streamer");
    V at=p.anchor+camera.apply(tip[k]*(1.f/n[k]),v)*p.drawSize()/themes[Jirachi].unit;
    V speed=(at-last[k])/dt;
    if(j>=hz*13){
     sleepPeak=max(sleepPeak,speed.len());
     accel=max(accel,(speed-vel[k]).len()/dt);
     if(j>=hz*18)travel[k]+=(at-last[k]).len();
    }else if(p.nap>0)entryPeak=max(entryPeak,speed.len());
    last[k]=at;vel[k]=speed;
   }
   frames++;
  }
  demand(travel[0]>29&&travel[1]>29,"streamers froze");
 }
 printf("Streamers: %d frames, %.2f px/s entering, %.2f asleep, peak acceleration %.1f px/s^2\n",frames,entryPeak,sleepPeak,accel);
 demand(entryPeak<92&&sleepPeak<28&&accel<135,"ribbon snap");
}
// A continuous chain can still flash when a folded strip is edge-on
// for a single frame. Check the actual shaded pixels, without the rim.
static void ribbonPixels(){
 library.active=readSample(Jirachi);
 int rendered=0;
 for(int size:{32,50,56,112}){
  auto p=makePet(Jirachi,size,35);
  const V tip=p.tip;
  for(int j=0;j<23*30;j++){
   float move=sin(pi*smooth(22.f,22.69f,j/30.f));
   p.advance(tip+V{.131f,-.054f}*(size*sq(move)),1.f/30);
   View v=p.view;v.rim=0;
   auto& b=p.body;b.render(Jirachi,p.rig.pose,v,p.drawSize());
   int first=-1,last=-1,span=0;
   for(int x=0;x<b.W;x++){
    int coverage=0;
    for(int y=0;y<b.H;y++)coverage+=b.pixels[y*b.W+x]>>24;
    if(coverage<76)continue;
    if(first<0)first=x;
    if(last>=0)span=max(span,x-last-1);
    last=x;
   }
   demand(last-first>.565f*size&&!span,"ribbon split in the raster");
   rendered++;
  }
 }
 printf("Streamer coverage: %d frames at 32, 50, 56 and 112 px\n",rendered);
}
static void run(){
 sit();wish();illumination();crown();crownFade();checkTag();interruptions();rotation();depart();streamers();ribbonPixels();
 library.active.reset();
}
}
