#pragma once
static void budgetChecks(){
 for(int hz:{60,75,90,120,144,165,240})for(float pixels:{32.f,62.f,148.f,224.f}){
  CompanionPacing q;
  q.prepare(Karp,hz,pixels);
  for(int n=0;n<5*hz;n++)q.sample(.040,true);
  demand(!q.reduced&&q.target()==hz,"changed builtin pacing");
  q.prepare(Rowlet,hz,pixels);
  for(int n=0;n<hz*4;n++)q.sample((n%59==1?16.:.40)/hz,true);
  demand(!q.reduced&&q.target()==hz,"changed for isolated stall");
  for(int n=0;n<hz*4;n++)q.sample(.018,false);
  demand(!q.reduced&&q.target()==hz,"adapted to sleep");
  for(int n=0;n<hz*4;n++)q.sample(1.09/hz,true);
  demand(q.reduced==(pixels!=62)&&q.target()>=60&&(hz==60||q.target()<hz),"sustained raster pacing");
  for(int n=0;n<hz*9;n++)q.sample(.09/hz,true);
  demand(!q.reduced&&q.target()==hz,"no recovery at light load");
  for(int n=0;n<hz*4;n++)q.sample(2.4/hz,true);
  q.prepare(Eevee,hz,pixels);demand(!q.reduced&&q.target()==hz,"pacing carried across rigs");
 }
 for(int i=Count;i<Total;i++){
  library.active=readSample(i);
  auto p=makePet(i,112);p.event(Event::Down);
  for(int n=0;n<78;n++)p.advance(p.tip,1.f/90);
  p.view.dazed=.5f;
  for(float scale:{1.f,1.25f,2.f}){
   for(float size:{32.f,62.f,112.f}){
    auto& body=p.body;body.reducedSamples=false;
    body.render(i,p.rig.pose,p.view,size,scale);
    V eye=body.eye[0],mid=middle(body.outlineBox);float density=body.res;
    body.reducedSamples=true;
    body.render(i,p.rig.pose,p.view,size,scale);
    demand(body.W&&body.H&&(middle(body.outlineBox)-mid).len()<.01f&&(eye-body.eye[0]).len()<.01f,"quality changed model pivot");
    demand(body.res<=density,"inverted quality");
   }
  }
 }
 printf("Pacing: 28 load/recovery profiles and 54 rendering comparisons passed\n");
}
static void chargeChecks(){
 library.active=readSample(Emolga);
 Paint g;Surface s;constexpr int w=152,h=138;
 s.create(g,6*w,h*2);g.begin();g.clear(0xfff7e2,1);
 int front=0,back=0;
 for(int i=0;i<12;i++){
  auto pet=makePet(Emolga,112,35);
  V axis{sin(i*tau/12),cos(i*tau/12)};
  pet.event(Event::Down);
  for(int j=0;j<150;j++)pet.advance(pet.tip+axis*2.2f,1.f/120);
  pet.view.chargeAge=.299f;
  paintCell(g,pet,i%6,i/6,w,h);
  auto& body=pet.body;
  for(int k=0;k<2;k++){
   CheekFlash arc(pet.view,body,k);
   if(arc.alpha>.4f){
    V ray=body.emit[k],transverse=body.sparkAcross[k];
    if(axis.y>.65f){
     ++front;
     float width=abs(transverse.dot(ray.perp()))/max(.001f,ray.len());
     demand(width>.35f&&width<1.7f&&ray.len()<1.6f,"flattened or elongated spark");
    }
    if(axis.y<-.65f)++back;
   }
  }
 }
 check(g.end());snap(L"../checks/emolga-sparks.png",s);
 printf("Emolga: %d visible cheek sparks from front, %d from back\n",front,back);
 demand(front>=3&&!back,"cheek lighting or occlusion");
}
// Project a regular sample of the skin. Catch discontinuities which are
// invisible in the root transform, e.g. a tail re-entering a motion loop.
struct TracePoint {
 static constexpr int N=144;
 std::array<V,N> pos{},speed{};
 float peak=0,change=0,leg=0,tilt=0;
 int tick=0,when=0,whenChange=0;
 void mark(const Pet& p){
  auto& m=model(p.id);
  auto& v=p.view;
  Mat bones[maxBones];
  m.skin(p.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  Projection camera(v,p.id);
  float motion=0,accel=0;
  for(int j=0;j<N;j++){
   auto& vert=m.vertices[j*m.vertices.size()/N];Vec point{};
   for(int k=0;k<4&&vert.w[k];k++)point+=bones[vert.bone[k]].point(vert.pos)*vert.w[k];
   Vec normal{};v.rounded.fold(point,normal,camera.center);
   V next=camera.apply(point,v)*(p.drawSize()/themes[p.id].unit)+p.anchor;
   demand(next.len()<1.e5f,"non-finite vertex");
   auto delta=next-pos[j];
   motion+=delta.len2();accel+=(delta-speed[j]).len2();
   pos[j]=next;speed[j]=delta;
  }
  if(tick>1){
   float a=sqrt(motion/N),b=sqrt(accel/N);
   if(a>peak){peak=a;when=tick;}
   if(b>change){change=b;whenChange=tick;}
  }
  tick++;
 }
};
static void kinetic(){
 for(int i=Count;i<Total;i++){
  library.active=readSample(i);
  for(int hz:{60,120,240}){
   float dt=1.f/hz;
   for(int mode=0;mode<7;mode++){
    auto p=makePet(i,72);
    V center={400,400},start=mode==4?Studio::demoPoint(0,center,72):center;
    p.reset(start);TracePoint tr;
    bool fall=false;float fold=1,minimum=999;
    int n=mode==0?6:mode==1?6:mode==2?6:mode==3?14:mode==4?7:mode==5?5:8;
    auto step=[&](float seconds){return int(round(seconds*hz));};
    for(int j=0;j<hz*n;j++){
     float t=float(j)/hz;V cursor=start;
     if(mode==0||mode==6){
      if(mode==6){
       if(j==step(.25f))p.event(Event::Down);
       if(j==step(6.0f))p.event(Event::Up);
      }
      float f=smooth(.34f,2.35f,t),g=smooth(1.94f,4.28f,t);
      cursor+=V{1640*(f-g),135*sin(t*5.f)*smooth(.30f,.86f,t)*(1-smooth(3.5f,4.6f,t))};
     }else if(mode==1){
      if(j==step(.24f)||j==step(.97f)||j==step(1.11f))p.event(Event::Down);
      if(j==step(.3f)||j==step(1.03f)||j==step(1.18f))p.event(Event::Up);
      if(j==step(2.4f))p.event(Event::Right);
      if(j==step(2.45f))p.event(Event::RightUp);
      if(j==step(3.8f))p.event(Event::Middle);
      if(j==step(3.85f))p.event(Event::MiddleUp);
     }else if(mode==2){
      if(t<4.5f&&j%(hz/10)==0)p.event(Event::Wheel,t<2.46f?1.f:-1.f);
     }else if(mode==3){
      cursor.x+=330*smooth(12.3f,13.9f,t);
     }else if(mode==4){
      cursor=fall?p.tip:Studio::demoPoint(t,center,72);
      if(fall&&t>4.25f)cursor=start+V{432,120}*smooth(4.25f,5.08f,t);
     }
     bool busy=mode==5&&t<2.55f,beam=mode==5&&t>2.87f&&t<3.68f;
     p.advance(cursor,dt,false,false,busy,beam,beam?Pin::Beam:Pin::Dot);
     if(mode==2&&t>.65f&&t<4.5f){
      fold=min(fold,p.wheel.fold());
      if(abs(t-2.5f)>.30f)minimum=min(minimum,abs(p.wheel.rate.x));
     }
     if(mode==4&&p.dizzy.down>.73f)fall=true;
     tr.mark(p);
    }
    // Screen-space second differences in logical pixels at a 72 px
    // partner size. An unblended pose or wrap violates this at high Hz.
    demand(tr.change<(hz==240?1.33f:hz==120?2.9f:10.8f),"abrupt projected pose change");
    demand(mode!=2||(fold>.99f&&minimum>2.f&&!p.wheel.active()),"wheel pause or failed reentry");
    demand(mode!=4||fall,"failed dizzy");
    printf("series %d %d %d %.4f %d %.4f %d\n",themes[i].dex,hz,mode,tr.peak,tr.when,tr.change,tr.whenChange);fflush(stdout);
   }
  }
 }
}
static void silhouette(){
 for(int i=Count;i<Total;i++){
  library.active=readSample(i);
  for(int size:{32,83,112}){
   auto p=makePet(i,size);
   p.event(Event::Down);
   float low=999,high=-999,alow=0,ahigh=0;
   for(int j=0;j<455;j++){
    float heading=tau*float(j)/360;
    p.advance(p.tip+dir(heading)*5.1f,1.f/120);
    if(j<90||j%3)continue;
    p.body.render(i,p.rig.pose,p.view,p.drawSize());
    const auto& b=p.body;
    V local=p.tip-p.anchor-V{b.bounds.left,b.bounds.top};
    float distance=1000;bool inside=false;
    auto filled=[&](int x,int y){return x>=0&&y>=0&&x<b.W&&y<b.H&&(b.pixels[x+b.W*y]>>24)>126;};
    inside=filled(int(floor(local.x)),int(floor(local.y)));
    for(int y=0;y<b.H;y++)for(int x=0;x<b.W;x++){
     if(filled(x,y)!=inside)distance=min(distance,(V{x+.5f,y+.5f}-local).len());
    }
    if(inside)distance=-distance;
    if(distance<low){low=distance;alow=p.view.yaw;}
    if(distance>high){high=distance;ahigh=p.view.yaw;}
   }
   printf("edge %d %d %.2f %.2f %.2f %.2f\n",themes[i].dex,size,low,alow,high,ahigh);
  }
 }
}
static void monitorEdges(){
 constexpr int cell=148;
 Surface surface;Paint g;surface.create(g,8*cell,Extra*cell);g.begin();g.clear(0xffffff,1);
 for(int id=Count;id<Total;id++){
  library.active=readSample(id);
  for(int size:{32,90,112}){
   float maxGap=0,biggest=0,correction=0;
   float maxReturn=0,maxOpening=0;int returnAt=0,returnDir=0;
   for(int k=0;k<8;k++){
    int row=id-Count;
    const V start{720,460};
    V move=dir((k-2)*pi*.25f);move=move/max(abs(move.x),abs(move.y));
    float offset=4,span=399;
    auto p=makePet(id,size,MaxDistance);p.cfg.power=0;
    p.screen=around(start,span,span);
    p.reset(start);p.event(Event::Down);
    V prev{};
    V tip=start+move*(span-offset);
    for(int j=0;j<145;j++){
     p.advance(mix(start,tip,smooth(.18f,.99f,j/90.f)),1.f/90);
     if(j>24){
      auto v=p.anchor-prev;
      biggest=max(biggest,v.len());
     }
     prev=p.anchor;
    }
    demand((p.tip-tip).len2()<.001f&&p.holding,"corner drag stopped");
    const V lower{float(k*cell+cell*.5f),float(row*cell+cell*.5f)};
    V delta=lower-(start+move*(span-cell*.5f+4.f));
    R r=rect(k*cell+1.f,row*cell+1.f,cell-2.f,cell-2.f);
    if(size==90){
     g.clip(r);g.fill(r,themes[id].paper,.59f,4);
     auto trans=g.transform();g.rt->SetTransform(Matrix3x2F::Translation(delta.x,delta.y));
     p.paint(g);g.rt->SetTransform(trans);g.unclip();
    }else{
     g.clip(rect(0,0,1,1));p.paint(g);g.unclip();
    }
    auto& b=p.body;
    V local=p.tip-p.placed-V{b.bounds.left,b.bounds.top};
    float nearest=1e4f;
    for(int y=0;y<b.H;y++)for(int x=0;x<b.W;x++)if((b.pixels[x+y*b.W]>>24)>155)
     nearest=min(nearest,(V{x+.5f,y+.5f}-local).len());
    correction=max(correction,(p.anchor-p.placed).len());
    maxGap=max(maxGap,nearest);
    demand(nearest<=(size==32?5.2f:size*.17f+1.f),"failed edge reach");
    auto position=[&](){
     g.clip(rect(0,0,1,1));p.paint(g);g.unclip();
     checkPose(p);
     return p.placed;
    };
    // The click is already over before the next display refresh.
    V held=position();p.event(Event::Up);
    V released=position();
    if((released-held).len()>.009f){
     printf("release %d size %d dir%d held %.4f %.4f released %.4f %.4f anchor %.4f %.4f\n",id,size,k,held.x,held.y,released.x,released.y,p.anchor.x,p.anchor.y);
    }
    demand((released-held).len()<.01f,"release stepped before frame");
    // Sample both movement phases: opening paws, then stepping back.
    V before=held;
    for(int j=0;j<112;j++){
     p.advance(tip,1.f/90);
     V here=position();
     float travelled=(here-before).len();
     if(travelled>maxReturn){
      maxReturn=travelled;returnAt=j;returnDir=k;
     }
     if(j<9)maxOpening=max(maxOpening,travelled);
     before=here;
    }
    for(int j=0;j<90;j++)p.advance(tip,1.f/90);
    demand(p.path.softReturn>.95f&&!p.holding&&!p.path.movingHome,"did not walk back at edge");
   }
   demand(maxReturn<=size*.05f+.80f&&maxOpening<=size*.05f+.52f,"abrupt corner recovery");
   printf("  dex %d size %d g%.2f step%.2f fit %.2f open%.2f return%.2f frame%d dir%d\n",themes[id].dex,size,maxGap,biggest,correction,maxOpening,maxReturn,returnAt,returnDir);
  }
 }
 check(g.end());snap(L"../checks/edge-poses.png",surface);
}

// One live actor at a time, running on the same native CPU compositor as
// the cursor. This timing excludes OS presentation, warmup and disk I/O.
static void profileFrames(){
 Paint g;Surface s;s.create(g,360,300);
 for(int size:{Smallest,DefaultSize,Biggest})for(int id=0;id<Total;id++){
  if(optional(id))library.active=readSample(id);
  auto p=makePet(id,size,MaxDistance);
  vector<double> metrics;
  for(int j=-32;j<240;j++){
   double t0=seconds();
   if(j==80)p.event(Event::Down);
   if(j==162)p.event(Event::Up);
   if(j==180||j==191||j==200)p.event(Event::Wheel,1);
   float f=j*(1.f/120);
   p.advance({400+226*sin(f*4.f),400+83*cos(f*6.f)},1.f/120);
   g.begin();g.clear(0,0);
   g.rt->SetTransform(Matrix3x2F::Translation(180-round(p.anchor.x),150-round(p.anchor.y)));
   p.paint(g);check(g.end());
   if(j>=0)metrics.emplace_back((seconds()-t0)*1000);
  }
  std::sort(metrics.begin(),metrics.end());
  printf("frame %d %d median %.4f p95 %.4f p99 %.4f\n",themes[id].dex,size,metrics[120],metrics[228],metrics[237]);
  fflush(stdout);library.active.reset();
 }
}
