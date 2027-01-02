#pragma once
// Regression tests against the skinned local assets. No desktop input,
// preferences or user-installed data is read by these probes.
namespace contact_checks {
static Vec skinned(const Vertex& vertex,const Mat* bones){
 Vec p{};
 for(int k=0;k<4&&vertex.w[k];++k)p+=bones[vertex.bone[k]].point(vertex.pos)*vertex.w[k];
 return p;
}
// Cast a horizontal ray from each wing into the real cheek triangles.
// This deliberately does not use the animation's collar approximation.
static void checkWings(const Pet& pet){
 const auto& m=model(Piplup);const auto& view=pet.view;
 Mat bones[maxBones];m.skin(pet.rig.pose,bones,view.headYaw,view.tailYaw,view.tailLift,view.detail);
 vector<Vec> skin;skin.reserve(m.vertices.size());
 for(auto& vertex:m.vertices)skin.push_back(skinned(vertex,bones));
 for(auto& face:m.faces){
  auto& idx=face.v;
  if(m.vertices[idx[0]].bone[0]!=5||m.vertices[idx[1]].bone[0]!=5||m.vertices[idx[2]].bone[0]!=5)continue;
  auto a=skin[idx[0]],b=skin[idx[1]],c=skin[idx[2]];
  Vec u=b-a,t=c-a,n=LegChain::cross(u,t);
  int side=a.x+b.x+c.x<0;
  if((side?-n.x:n.x)<1e-8f)continue;
  float low=min(a.z,min(b.z,c.z)),high=max(a.z,max(b.z,c.z));
  float left=min(a.y,min(b.y,c.y)),right=max(a.y,max(b.y,c.y));
  for(int index:m.contacts[side]){
   Vec p=skin[index];
   if(p.z<low||p.z>high||p.y<left||p.y>right)continue;
   Vec e=p-a;
   float f=(e.y*t.z-e.z*t.y)/n.x,h=(u.y*e.z-u.z*e.y)/n.x;
   if(f>=0&&h>=0&&f+h<=1)demand(e.dot(n.unit())>=-.0001f,"Piplup wing inside cheek");
  }
 }
}
static void flippers(){
 library.active=readSample(Piplup);
 int checked=0;
 for(int visit=0;visit<6;visit++){
  auto p=makePet(Piplup);p.gestures.visit=visit;
  for(int j=0;j<1100;j++){
   p.advance(p.tip,.01f);
   if(j%4==0){checkWings(p);checked++;}
  }
 }
 printf("Piplup: %d two-wing clearance checks\n",checked);
}
static void ears(){
 library.active=readSample(Eevee);const auto& m=model(Eevee);
 int checked=0;float worst=0;
 for(int hz:{30,60,144,240})for(int sign:{1,-1}){
  auto p=makePet(Eevee,105,7);p.dizzy.turns.dice=664;
  auto sample=[&](float t){
   V point=Studio::demoPoint(t,{400,400},p.currentSize);
   if(sign<0)point.y=800-point.y;
   return point;
  };
  p.reset(sample(0));int frames=0;
  for(int j=0;j<10*hz;++j){
   p.advance(p.dizzy.active()?p.tip:sample(float(j)/hz),1.f/hz);
   if(!p.dizzy.active()||p.dizzy.age<.43f)continue;
   if(p.dizzy.age>1.43f)break;
   const auto& v=p.view;Mat bones[maxBones];Projection pr(v,Eevee);
   m.skin(p.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   float bottom=10;
   for(int i:m.contacts[p.dizzy.side<0]){
    auto vertex=skinned(m.vertices[i],bones);
    bottom=min(bottom,pr.up.dot(vertex-pr.center)-v.floorZ);
   }
   worst=max(worst,abs(bottom-.002f));
   demand(bottom>=.0001f&&bottom<.005f,"Eevee ear sank or lifted off the floor");
   checked++;frames++;
  }
  demand(frames>=hz-2,"missing dizzy contact interval");
 }
 printf("Eevee: %d ear contact frames, worst error %.3f mm\n",checked,worst*1000);
}
static void flight(){
 library.active=readSample(Emolga);
 for(int hz:{30,60,144,240}){
  float dt=1.f/hz;
  auto p=makePet(Emolga,101,7);
  for(int j=0;j<hz*2;++j)p.advance(p.tip+V{-100*dt,0},dt);
  demand(p.glide.height.x<.04f,"flight while walking");
  float walking=p.anchor.y;
  for(int j=0;j<hz;++j)p.advance(p.tip+V{-760*dt,0},dt);
  demand(p.glide.height.x>.95f&&walking-p.anchor.y>16,"Emolga flew at walking height");
  float airborne=p.anchor.y;
  for(int j=0;j<hz/2;++j){
   p.advance(p.tip,dt);
   demand(p.anchor.y>airborne-4,"second takeoff while braking");
  }
  demand(p.glide.height.x<.09f,"did not land");
  auto idle=makePet(Emolga,101,7);float base=idle.anchor.y;
  int high=0;
  for(int j=0;j<10*hz+hz/2;++j){
   idle.advance(idle.tip,dt);
   if(idle.glide.height.x>.95f){
    if(high==0){
     auto chase=idle;
     for(int k=0;k<hz/2;++k){
      chase.advance(chase.tip+V{-835*dt,0},dt);
      demand(chase.glide.height.x>.76f,"idle glide dipped during takeoff");
     }
    }
    demand(idle.anchor.y<base-15&&idle.glide.spread.x>.88f,"idle flight at ground level");
    high++;
   }
  }
  demand(high>hz&&idle.glide.height.x<.09f,"hover or touchdown missing");
  printf("Emolga %3d Hz: flight %.1f px higher, idle glide %.2fs\n",hz,walking-airborne,high*dt);
 }
}
static void braking(){
 int checked=0;float rise=0,burst=0;
 for(int id=0;id<Total;id++){
  if(optional(id))library.active=readSample(id);
  for(int hz:{30,60,144,240})for(int direction:{-1,1})for(int size:{32,101})
    for(int gap:{0,7,35,MaxDistance})for(int power:{0,100}){
   auto p=makePet(id,size,gap);p.cfg.power=power;
   float dt=1.f/hz;
   for(int j=0;j<hz;++j)p.advance(p.tip+V{direction*775.f*dt,0},dt);
   float y=p.path.offset().y,previous=p.anchor.y;
   for(int j=1;j<=hz*3;++j){
    p.advance(p.tip,dt);
    if(j*dt<Pursuit::pause)rise=max(rise,(y-p.path.offset().y)*p.currentSize);
    if(j*dt>.36f&&j*dt<1.8f)burst=max(burst,(previous-p.anchor.y)*hz/p.currentSize);
    previous=p.anchor.y;
   }
   demand(!p.path.movingHome,"parking never finished");
   V home=Pursuit::home(id,{1,-1})*float(size)+Pursuit::restingRay(id,{1,-1})*float(gap);
   demand((p.path.offset()*float(size)-home).len()<.4f,"wrong resting offset");
   checked++;
  }
 }
 printf("All companions: %d horizontal stops, base rise %.3f px, peak ascent %.2f/s\n",checked,rise,burst);
 demand(rise<.8f&&burst<2.3f,"vertical jump on horizontal braking");
}
// The beak can point at a horizontal stroke without bringing the
// belly onto the cursor line. Exercise both sides of the turn, including
// a reversal which used to steer the bird all the way round its back.
static void birdDrags(){
 int count=0;
 for(int id:{Piplup,Rowlet}){
  library.active=readSample(id);
  const auto& rig=model(id);
  float highest=0,lowest=10,lowRelease=10,clearance=10;
  for(int hz:{60,90,144,240})for(int size:{32,50,112})for(int gap:{0,35,MaxDistance})
   for(int sign:{-1,1})for(int power:{0,100})for(float speed:{660.f,2190.f}){
    const float dt=1.f/hz;
    auto pet=makePet(id,size,gap);pet.cfg.power=power;
    const V start=pet.tip;
    for(int j=-hz;j<=int(2.3f*hz);j++){
     if(j==0)pet.event(Event::Down);
     if(j==hz*2)pet.event(Event::Up);
     float t=float(floor((double(j*dt)+.0001)*125)/125);
     float x=1+t-2*max(t-.88f,0.f);
     V marker=start+V{round(sign*speed*x),0};
     pet.advance(marker,dt);
     demand((pet.tip-marker).len2()<.0001f,"beak moved the hotspot");
     float height=(marker.y-pet.anchor.y)/size;
     if(j>=hz*2){
      lowRelease=min(lowRelease,height);
      continue;
     }
     if(j<.55f*hz)continue;
     demand(pet.holding&&pet.hang>.98f,"bird dropped the grip");
     highest=max(highest,height);lowest=min(lowest,height);
     if(j==int(.79f*hz)||j==int(1.88f*hz)){
      const auto& v=pet.view;
      demand(sin(v.yaw)*sign*(j<hz?1:-1)>.95f,"bird facing away from drag");
      Mat bones[maxBones];rig.skin(pet.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
      Vec beak=id==Piplup?bones[13].point({0,.2188f,.147f}):bones[18].point({0,.198f,.132f});
      float below=Projection(v,id).apply(beak,v).y/themes[id].unit;
      clearance=min(clearance,height-below);
     }
    }
    count++;
   }
  printf("Side grip %d: height %.3f..%.3f, bill clearance %.3f, moving release %.3f\n",
          themes[id].dex,lowest,highest,clearance,lowRelease);
  demand(lowest>.224f&&highest<.46f&&clearance>.034f&&lowRelease>.185f,"bird dipped on horizontal drag");
 }
 printf("Horizontal bird grip: %d runs including reversal and moving release\n",count);
}
// A stable model pivot can hide movement in the wing and walk clips.
// Measure the projected outline of the round body, excluding feet,
// tail and wing tips. A peck may lower the face, not lift the torso.
static void rowletLevel(){
 library.active=readSample(Rowlet);
 const auto& m=model(Rowlet);
 vector<int> shell;
 for(int j=0;j<int(m.vertices.size());++j){
  auto bone=m.vertices[j].bone[0];
  if(bone==3||bone==4||bone==38)shell.push_back(j);
 }
 demand(!shell.empty(),"missing Rowlet body");
 auto height=[&](const Pet& p){
  const View& v=p.view;Mat bones[maxBones];
  m.skin(p.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  Projection camera(v,Rowlet);
  float high=1e4f,low=-1e4f;
  for(int j:shell){
   float y=camera.apply(skinned(m.vertices[j],bones),v).y;
   high=min(y,high);low=max(y,low);
  }
  return (p.tip.y-p.anchor.y)/p.drawSize()-.5f*(high+low)/themes[Rowlet].unit;
 };
 int cases=0;float ascent=0,drift=0,reverse=0;
 for(int hz:{60,120,240})for(int size:{32,50,112})for(int space:{0,35,MaxDistance})
 for(int dir:{-1,1})for(int power:{0,100})for(int mode:{0,1,2}){
  auto p=makePet(Rowlet,size,space);p.cfg.power=power;
  p.screen=rect(-20000,-20000,40000,40000);V start=p.tip;
  float dt=1.f/hz,entry=0,level=0;
  // Slow walking, grabbing in flight, then dragging after a stationary hold.
  for(int j=-3*hz;j<=int(1.56f*hz);++j){
   if(!j)p.event(Event::Down);
   float t=j*dt;
   float x=(mode==2?max(0.f,t-.59f):3+t)-2*max(0.f,t-.92f);
   V marker=start+V{round(dir*x*size*(mode==0?1.5f:13.2f)),0};
   bool starting=!p.holding&&p.down;
   float before=starting?height(p):0;
   p.advance(marker,dt);
   if(!p.holding)continue;
   if(starting)entry=before;
   if(t<.55f&&mode==2)continue;
   float now=height(p);
   if(mode!=2&&t<.62f){
    ascent=max(ascent,now-entry);
    if(mode==0)drift=max(drift,abs(now-entry));
   }
   if(j==int(.80f*hz))level=now;
   if(t>.8f)reverse=max(reverse,abs(now-level));
   demand((p.tip-marker).len2()<.0001f,"Rowlet drag changed the hotspot");
  }
  demand(p.holding&&p.dragging&&p.hang>.98f,"Rowlet missed a drag");
  cases++;
 }
 printf("Rowlet: %d lateral holds, peak rise %.4f, walk drift %.4f, turn drift %.4f body lengths\n",
        cases,ascent,drift,reverse);
 demand(ascent<.065f&&drift<.085f&&reverse<.06f,"Rowlet body lifted or slid during horizontal hold");
}
static void run(){
 library.active.reset();flippers();ears();flight();birdDrags();rowletLevel();library.active.reset();braking();
 library.active.reset();
}
}
