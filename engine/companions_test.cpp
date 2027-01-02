// Windows development checks. Does not read settings, start a desktop overlay
// or send system input. All pointer samples below are simulated in process.
#include "sandbox.hpp"
#include "collection.hpp"
#include "check.hpp"
using namespace trail;
static void demand(bool condition,const char* s){if(!condition)throw std::runtime_error(s);}
static std::shared_ptr<Rig> readSample(int id){
 char name[96];sprintf_s(name,"../build/optional/%03d.rig",themes[id].dex);
 FILE* fp=fopen(name,"rb");demand(fp!=nullptr,name);
 fseek(fp,0,SEEK_END);size_t n=ftell(fp);rewind(fp);vector<BYTE> src(n);
 demand(fread(src.data(),1,n,fp)==n,name);fclose(fp);
 auto r=std::make_shared<Rig>();r->load(id,src.data(),src.size());return r;
}
static void checkPose(const Pet& p){
 auto& r=model(p.id);
 for(int i=0;i<r.nb;i++){
  auto& j=p.rig.pose[i];
  demand(j.pos.len()<10000&&j.scale.len()<1000&&j.rot.w>=-1.001f&&j.rot.w<=1.001f,"invalid pose");
 }
 demand(p.anchor.len()<1e5f&&p.tip.len()<1e5f&&abs(p.view.yaw)<1e4f,"invalid projection");
}
static Pet makePet(int id,int size=105,int gap=35){
 Pet p;p.cfg.theme=id;p.cfg.size=size;p.cfg.distance=gap;p.screen=rect(-5000,-5000,10000,10000);
 p.reset({400,400});return p;
}
static void paintCell(Paint& g,Pet& p,int x,int y,int w,int h,bool showPin=true){
 V pos=V{(x+.5f)*w,(y+.5f)*h};
 g.clip(rect(float(x*w),float(y*h),float(w),float(h)));
 g.fill(rect(x*w+1.f,y*h+1.f,w-2.f,h-2.f),themes[p.id].paper,.46f,5);
 auto tf=g.transform();V delta=pos-p.anchor;g.rt->SetTransform(Matrix3x2F::Translation(delta.x,delta.y));
 p.paint(g,!showPin);g.rt->SetTransform(tf);g.unclip();
 demand(p.body.W>4&&p.body.W<600&&p.body.H>4&&p.body.H<600,"invalid render");
}
static void gallery(){
 Paint g;Surface surface;constexpr int w=156,h=150;
 surface.create(g,10*w,Extra*h);g.begin();g.clear(0xfafaf9,1);
 Paint g2;Surface drag;drag.create(g2,9*w,Extra*h);g2.begin();g2.clear(0xfafaf9,1);
 Paint g3;Surface wheels;wheels.create(g3,9*w,Extra*h);g3.begin();g3.clear(0xfafaf9,1);
 for(int id=Count;id<Total;id++){
  library.active=readSample(id);
  auto p=makePet(id);int y=id-Count;
  constexpr float dt=1.f/120;
  auto hold=[&](int n){while(n-->0)p.advance(p.tip,dt);};
  auto show=[&](int x){checkPose(p);paintCell(g,p,x,y,w,h);};
  hold(145);show(0);
  for(int j=0;j<44;j++)p.advance(p.tip+V{-1.8f,0},dt);show(1);
  for(int j=0;j<56;j++)p.advance(p.tip+V{-15.f,0},dt);show(2);
  p=makePet(id);hold(42);p.event(Event::Down);hold(7);p.event(Event::Up);hold(15);show(3);
  p.event(Event::Down);hold(7);p.event(Event::Up);hold(26);show(4);
  hold(100);p.event(Event::Right);p.event(Event::RightUp);hold(19);show(5);
  hold(100);p.event(Event::Down);hold(90);show(6);paintCell(g2,p,0,y,w,h);
  for(int j=1;j<=320;j++){
   float a=pi+tau*(j/320.f);
   p.advance(p.tip+dir(a)*6.9f,dt);
   if(j%40==0)paintCell(g2,p,j/40,y,w,h);
  }
  p.event(Event::Up);hold(132);
  for(int k=0;k<112;k++)p.advance(p.tip,dt,false,false,true);show(7);
  p=makePet(id);hold(1570);show(8);demand(p.nap>1.5f,"sleep");
  p=makePet(id);p.reset(Studio::demoPoint(0,{400,400},p.currentSize));
  bool dizzy=false;
  for(int j=0;j<960;++j){
   V tip=p.dizzy.active()?p.tip:Studio::demoPoint(j*dt,{400,400},p.currentSize);
   p.advance(tip,dt);
   if(p.dizzy.active()&&p.dizzy.age>.92f){
    dizzy=true;show(9);break;
   }
  }
  demand(dizzy,"dizzy activation");
  p=makePet(id);hold(72);
  for(int j=0;j<150;j++){
   if(j%6==0&&j<90)p.event(Event::Wheel,1);
   p.advance(p.tip,dt);
   if(j%17==7)paintCell(g3,p,(j-7)/17,y,w,h);
  }
  printf("%d: all actions rendered\n",themes[id].dex);fflush(stdout);
 }
 check(g.end());check(g2.end());check(g3.end());
 snap(L"../checks/companion-actions.png",surface);snap(L"../checks/companion-hold.png",drag);snap(L"../checks/companion-wheel.png",wheels);
}
static float bytesMiB(const Rig& r){
 size_t total=r.vertices.size()*sizeof(Vertex)+r.faces.size()*sizeof(Triangle)+r.bones.size()*sizeof(Bone);
 for(auto& surface:r.surfaces)for(auto& mip:surface.levels)total+=mip.pixels.size()*sizeof(C);
 for(auto& track:r.clips)total+=track.second.data.size()*sizeof(Joint);
 return total/(1024.f*1024);
}
static void panel(Studio& ui,const wchar_t* name,float scale=1.f){
 Paint g;Surface s;s.create(g,int(round(W*scale)),int(round(H*scale)));
 ui.point({-20,-20});
 for(int j=0;j<34;j++)ui.tick(.016f);
 g.begin(scale);ui.render(g);check(g.end());snap(name,s);
}
static void tapUI(Studio& ui,int control){
 int id=control>=First&&control<=Last?control-First:
        control>=Quick&&control<=QuickEnd?Count+control-Quick:-1;
 if(known(id)){
  for(int j=0;j<40&&ui.pages.moving();j++)ui.tick(.016f);
  for(int pass=0;pass<PartnerStrip::total&&!ui.pages.includes(id);pass++){
   tapUI(ui,NextPage);
   for(int j=0;j<18;j++)ui.tick(.016f);
  }
 }
 V pt=middle(ui.box(control));
 demand(ui.which(pt)==control,"incorrect hit target");
 ui.press(pt,1,false);ui.release(pt,1);
}
static void waitFor(catalog::Collection& c,Studio& u){
 for(int j=0;j<10000;j++){if(!c.poll(u))return;Sleep(1);}
 demand(false,"install queue stalled");
}
static void installChecks(){
 using namespace catalog;
 auto ui=std::make_unique<Studio>();auto& u=*ui;
 double when=seconds();float base=0;
 for(int i=0;i<Count;i++)base+=bytesMiB(model(i));
 printf("Built-in six (mesh + mipmaps + decoded animation): %.2f MiB\n",base);
 wstring test=L"..\\build\\qa-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
 Collection c;c.queue.store=Store(test,L"..\\build\\CompanionStore");
 auto& store=c.queue.store;
 u.cfg.theme=Karp;u.cfg.distance=35;u.cfg.size=32;u.cfg.power=0;c.open(u);c.refresh(u);waitFor(c,u);
 demand(!library.active&&u.cfg.theme==Karp&&u.packs.available[Piplup].revision==1,"startup/catalog");
 panel(u,L"../checks/available.png");
 for(int i=0;i<Total;i++){
  demand(u.thumbs[i].W&&u.thumbs[i].H,"empty gallery card");
  if(valid(i))demand(u.thumbs[i].fromRig(),"builtin used a stored thumbnail");
  else demand(!u.thumbs[i].fromRig()&&!library.active,"list loaded a mesh");
 }
 auto fresh=std::make_unique<Studio>();
 Collection empty;empty.queue.store=c.queue.store;
 fresh->cfg.theme=Jirachi;empty.open(*fresh);
 demand(fresh->cfg.theme==Pika&&fresh->selected()==Jirachi&&fresh->placeholder()&&!library.active,"missing startup fallback");
 tapUI(u,First+Piplup);
 demand(u.placeholder()&&u.selected()==Piplup&&u.cfg.theme==Karp&&!library.active,"browsing missing model");
 panel(u,L"../checks/missing.png");
 // A screenshot of the empty state must not trigger a load from either source.
 for(int id=Count;id<Total;id++){
  tapUI(u,First+id);demand(u.placeholder()&&!u.live(),"missing preview");
  auto was=library.active;
  std::weak_ptr<const Rig> before=was;was.reset();
  when=seconds();tapUI(u,GetPack);waitFor(c,u);
  demand(before.expired(),"stale model after switch");
  demand(u.cfg.theme==id&&!u.placeholder()&&library.active&&library.active->id==id,"single click install");
  printf("Installed %d in %.1fms (+%.2f MiB)\n",themes[id].dex,(seconds()-when)*1000,bytesMiB(*library.active));
  wchar_t file[80];swprintf_s(file,L"../checks/screen-%03d.png",themes[id].dex);
  panel(u,file);
 }
 auto pt=middle(u.box(RemovePack));u.press(pt,1,false);
 u.select(Piplup);waitFor(c,u);u.release(pt,1);
 demand(!c.queue.job&&u.packs.present(Piplup)&&u.packs.present(Rowlet),"release removed another pet");
 u.select(Rowlet);waitFor(c,u);
 auto other=std::make_unique<Studio>();
 Collection restarted;restarted.queue.store=store;restarted.queue.store.source=L"..\\build\\no-store";
 other->cfg=u.cfg;library.active.reset();
 restarted.open(*other);
 demand(library.active&&library.active->id==Rowlet&&other->cfg.theme==Rowlet,"offline restore");
 for(int i=Count;i<Total;i++)demand(other->packs.present(i),"missing installed file");
 // Simulate a feed waiting indefinitely for a connection. An installed
 // selection still dispatches and finishes on the independent local reader.
 c.queue.job=std::make_shared<Work>(-1,Task::Refresh);
 tapUI(u,First+Snivy);
 for(int n=0;n<1000&&u.cfg.theme!=Snivy;n++){c.poll(u);Sleep(1);}
 demand(u.cfg.theme==Snivy&&c.queue.job&&!c.reader.job,"installed selection blocked by refresh");
 c.queue.job.reset();
 for(int i=0;i<5;i++){
  tapUI(u,First+Piplup);tapUI(u,First+Eevee);tapUI(u,First+Snivy);tapUI(u,First+Rowlet);
  waitFor(c,u);demand(u.cfg.theme==Rowlet&&library.active&&library.active->id==Rowlet&&!u.placeholder(),"stale select");
 }
 tapUI(u,First+Jirachi);tapUI(u,First+Karp);waitFor(c,u);
 demand(!library.active&&u.cfg.theme==Karp,"stale selection won after builtin");
 std::weak_ptr<const Rig> last;
 double elapsed=0;
 for(int j=0;j<60;j++){
  int id=Count+j%Extra;when=seconds();tapUI(u,First+id);waitFor(c,u);
  elapsed+=seconds()-when;
  demand(last.expired()&&u.cfg.theme==id&&library.active.use_count()==1,"optional rig retained");last=library.active;
 }
 printf("60 independent loads / releases: %.1f ms per selection (including queue)\n",elapsed*1000/60);
 tapUI(u,First+Piplup);waitFor(c,u);
 // Model replacement without an app update, including rollback protection.
 auto original=store.source;store.source=L"..\\build\\test-update";c.refresh(u,true);waitFor(c,u);
 demand(u.packs.update(Piplup),"update not offered");
 panel(u,L"../checks/update.png");
 auto good=library.active;auto keep=store.source;store.source=L"..\\build\\missing-store";tapUI(u,GetPack);waitFor(c,u);
 demand(library.active==good&&u.packs.installed[Piplup].revision==1,"bad download lost previous pack");
 good.reset();store.source=keep;
 last=library.active;tapUI(u,GetPack);waitFor(c,u);
 demand(last.expired()&&library.active->revision==2&&!u.packs.update(Piplup),"independent revision");
 store.source=original;
 Work old(Piplup,Task::Install,u.packs.installed[Piplup]);old.run(store);
 demand(old.error==Error::Old,"older pack replaced an update");
 // Check the raw signatures/digest and slot binding without opening models.
 Bytes data;Progress progress;Entry stored;
 demand(store.fetch(L"133-1.ptp",u.packs.installed[Eevee].length(),data,progress),"missing file");
 for(int id:{Piplup,Eevee}){
  for(size_t off:{size_t(2),size_t(9),size_t(14),size_t(54),size_t(184),data.size()-11}){
   data[off]^=4;
   demand(!validate(id,data.data(),data.size(),nullptr,stored,releases::authentic,releases::hashBytes),"modified data accepted");
   data[off]^=4;
  }
 }
 demand(!validate(Emolga,data.data(),data.size(),nullptr,stored,releases::authentic,releases::hashBytes),"wrong species");
 demand(!validate(Eevee,data.data(),data.size()-1,nullptr,stored,releases::authentic,releases::hashBytes),"truncated pack accepted");
 data.back()^=1;
 demand(store.replace(Eevee,data,progress),"fixture write");
 auto live=library.active;
 tapUI(u,First+Eevee);waitFor(c,u);
 demand(library.active==live&&u.packs.broken[Eevee]&&u.placeholder(),"damaged rig became active");
 live.reset();
 tapUI(u,GetPack);waitFor(c,u);demand(u.cfg.theme==Eevee&&!u.packs.broken[Eevee],"repair failed");
 u.cfg.night=true;panel(u,L"../checks/dark.png",1.25f);u.cfg.night=false;
 for(int id=Count;id<Total;id++){
  tapUI(u,First+id);waitFor(c,u);
  last=library.active;
  tapUI(u,RemovePack);waitFor(c,u);
  demand(last.expired()&&!library.active&&!u.packs.present(id)&&u.cfg.theme==Karp&&u.placeholder(),"remove active/fallback");
  demand(GetFileAttributesW(store.file(id).c_str())==INVALID_FILE_ATTRIBUTES,"file retained after uninstall");
 }
 for(int id=0;id<Count;id++){
  tapUI(u,First+id);
  demand(store.remove(id)==Error::Storage&&!u.allow(RemovePack)&&!u.allow(GetPack)&&model(id).nb,"builtin removal guard");
 }
 tapUI(u,First+Snivy);tapUI(u,GetPack);tapUI(u,First+Ember);waitFor(c,u);
 demand(u.cfg.theme==Ember&&!library.active&&u.packs.present(Snivy),"late installation stole selection");
 tapUI(u,First+Snivy);waitFor(c,u);demand(u.cfg.theme==Snivy,"load installed");
 tapUI(u,RemovePack);waitFor(c,u);demand(u.cfg.theme==Ember&&!library.active,"wrong fallback");
 // Exercise the download arrow, including overlapping clicks during refresh.
 c.refresh(u,true);
 for(int id=Count;id<Total;id++)tapUI(u,Quick+id-Count);
 demand(u.packs.pending.size()==Extra,"lost explicit install while refreshing");
 waitFor(c,u);
 demand(u.cfg.theme==Rowlet&&library.active&&library.active.use_count()==1,"queued install focus");
 for(int id=Count;id<Total;id++)demand(u.packs.present(id),"missing queued install");
 tapUI(u,First+Ember);
 for(int id=Count;id<Total;id++){
  tapUI(u,First+id);waitFor(c,u);
  tapUI(u,RemovePack);waitFor(c,u);
 }
 // App-level uninstalls are remembered even if the ZIP has been moved.
 for(int id=Count;id<Total;id++)
  demand(DeleteFileW(store.ignored(id).c_str())!=0,"uninstall decision lost");
 demand(RemoveDirectoryW(store.cache().c_str())&&RemoveDirectoryW(test.c_str()),"non-empty test store");
 printf("Install / offline / replace / rapid selection / update / integrity / repair / removal passed\n");
}
#include "offline_checks.hpp"
static void gaitChecks(){
 constexpr V strokes[]={{-1,.27f},{1,.19f},{-.125f,-1},{0,1},{-.8f,.6f},{-1,.27f}};
 for(int id=Count;id<Total;id++){
  library.active=readSample(id);
  float shift=0,drift=0,farthest=0,minStride=100;
  int cases=0,minimum=100;float weak=1;
  for(int hz:{30,60,90,144,240})for(int size:{32,50,112})for(int power:{0,100})for(int k=0;k<6;k++){
   auto p=makePet(id,size,35);p.cfg.power=power;
   V origin{860,580};p.reset(origin);V home=p.path.offset();
   float dt=1.f/hz,pace=0,leg[2]={};p.event(Event::Down);
   V cursor;
   for(int j=1;j<=hz;++j){
    float t=j*dt;
    cursor=origin+strokes[k]*(375.f*(k==4?max(0.f,t-.238f):t));
    if(k==5)cursor+=V{285,-48}*smooth(.36f,.635f,t);
    p.advance(cursor,dt);
    if(j%9==0)checkPose(p);
    demand((p.tip-cursor).len2()==0&&p.anim.type!=Act::Press&&p.sparks.empty(),"drag interpreted as click");
    if(t<.083f)demand(p.hang<.06f,"missed approach");
    if(p.hang<.45f)pace=max(pace,p.pace);
    if(t>.64f){
     demand(p.holding&&p.dragging&&p.hang>.98f,"no grip");
     farthest=max(farthest,(p.anchor-cursor).len()/size);
     for(int l=0;l<2;l++)leg[l]=max(leg[l],p.view.detail.toe[l].z);
    }
   }
   if(stepsOnGround(id)){minStride=min(minStride,pace);weak=min(weak,min(leg[0],leg[1]));}
   V last=p.anchor;p.event(Event::Up);
   shift=max(shift,(p.anchor-last).len());
   int steps=0;bool air[2]={},walked=false;
   for(int j=1;j<=hz*3;++j){
    float t=j*dt;
    V dot=cursor+V{-.55f,.25f}*smooth(0,.04f,t);p.advance(dot,dt);
    if(j%13==0)checkPose(p);
    if(p.path.movingHome){
     walked=true;
     for(int l=0;l<2;l++){
      bool up=p.view.detail.toe[l].z>.017f;
      if(up&&!air[l])steps++;
      air[l]=up;
     }
    }
    if(t>2.53f)drift=max(drift,(p.path.offset()-home).len()*size);
   }
   demand(walked&&!p.path.movingHome,"no return walk");
   if(stepsOnGround(id))minimum=min(minimum,steps);
   ++cases;
  }
  printf("%d %d strokes, release discontinuity=%.4f px, return=%.3f px, max grip=%.2f",
         themes[id].dex,cases,shift,drift,farthest);
  if(stepsOnGround(id)){
   printf(", #steps=%d, minimum pace %.3f & step %.4f\n",minimum,minStride,weak);
   demand(minimum>=3&&minStride>.28f&&weak>.034f,"grounded return steps");
  }else{
   printf(", hovering return\n");
   demand(hovering(id),"unexpected floating rig");
  }
  fflush(stdout);
  demand(shift<.05f&&drift<.16f&&farthest<.91f,"motion gates");
 }
}
static void sampleGrips(){
 bool smooth=true;
 for(int id=Count;id<Total;id++){
  library.active=readSample(id);
  float nearest=1000,maxGap=0,bigStep=0,peakAccel=0;
  int overlap=0,n=0;float bad=0;
  auto& rig=model(id);
  for(int sign:{-1,1})for(int k:{0,1}){
   auto p=makePet(id,83);p.reset({540,440});p.event(Event::Down);
   V previous{},last{};
   for(int j=1;j<=350;j++){
    float a=tau*float(j)/350.f;
    V dot=V{398,440}+V{cos(a)*(k?47.f:142.f),sin(a)*sign*(k?47.f:98.f)};
    p.advance(dot,1.f/120);if(j<46)continue;
    V d=p.anchor-dot,v=d-previous;
    if(j>47){bigStep=max(bigStep,v.len());peakAccel=max(peakAccel,(v-last).len());}
    previous=d;last=v;
    auto& view=p.view;Mat bones[maxBones];rig.skin(p.rig.pose,bones,view.headYaw,view.tailYaw,view.tailLift,view.detail);
    Projection camera(view,id);
    float dist=1000;
    for(auto& eye:rig.lids)for(int idx:eye){
     auto& vert=rig.vertices[idx];Vec pos{};
     for(int l=0;l<4&&vert.w[l];l++)pos+=bones[vert.bone[l]].point(vert.pos)*vert.w[l];
     dist=min(dist,(camera.apply(pos,view)*(p.drawSize()/themes[id].unit)+d).len());
    }
    if(dist<nearest){nearest=dist;bad=view.yaw;}
    if(dist<5&&cos(view.yaw)>-.47f)overlap++;
    maxGap=max(maxGap,d.len());n++;
   }
  }
  smooth&=overlap==0&&nearest>6.0f&&bigStep<2.f&&peakAccel<.65f;
  printf("%d min eye %.2f at %.2f rad, overlap %d/%d, max step %.2f accel %.2f outer %.2f\n",themes[id].dex,nearest,bad,overlap,n,bigStep,peakAccel,maxGap);
 }
 demand(smooth,"grip eclipsed eye or jumped");
}
static void liveSwitch(){
 // Desktop's OS operations have been replaced by sandbox.hpp at compile
 // time. No system role is changed, no cursor input is injected.
 using namespace trail::probe;
 auto until=[](auto test,const char* why){
  double deadline=seconds()+6;
  while(!test()&&seconds()<deadline)Sleep(2);
  demand(test(),why);
 };
 auto m=MonitorFromPoint(POINT{},MONITOR_DEFAULTTOPRIMARY);
 MONITORINFO info{sizeof(info)};GetMonitorInfoW(m,&info);
 mouseX=(info.rcMonitor.left+info.rcMonitor.right)/2;
 mouseY=(info.rcMonitor.top+info.rcMonitor.bottom)/2;
 Desktop desktop;Settings cfg;cfg.theme=Turtle;cfg.distance=MaxDistance;cfg.size=50;
 desktop.configure(cfg);desktop.start(nullptr);desktop.enable(true);
 until([&](){return frame>=3&&activeRGB==themes[Turtle].accent;},"desktop sandbox not ready");
 int swaps=0;
 for(int round=0;round<2;round++)for(int i=Count;i<=Total;i++){
  const int next=i==Total?Karp:i;
  std::weak_ptr<const Rig> previous=library.active;
  library.active=optional(next)?readSample(next):nullptr;
  cfg.theme=next;
  int f=frame;
  mouseX+=round?-6:6;desktop.configure(cfg);
  until([&](){return frame>f+2&&previous.expired()&&activeRGB==themes[next].accent;},"switch/release/color");
  demand(desktop.requested(),"desktop went inactive");
  if(round==0&&next==Eevee){
   desktop.enable(false);until([](){return activeRGB==savedArrow;},"pause restore");
   std::weak_ptr<const Rig> paused=library.active;
   library.active=readSample(next);desktop.configure(cfg);
   until([&](){return paused.expired();},"paused worker retained its model");
   desktop.enable(true);until([&](){return activeRGB==themes[next].accent;},"resume swapped pack");
  }
  swaps++;
 }
 desktop.enable(false);desktop.shutdown();
 demand(!library.active&&!wrongRestores&&activeRGB==savedArrow,"system role not restored");
 printf("Desktop sandbox: %d switches, pause, resume, color and render-thread release passed\n",swaps);
}
static void checkDistribution(const wstring& dir){
 using namespace catalog;
 const auto program=dir+L"\\PokeTrail.exe";
 // Treat the distributed executable purely as a resource container.
 // The normal guard, settings, hooks and taskbar are never touched.
 HMODULE module=LoadLibraryExW(program.c_str(),nullptr,LOAD_LIBRARY_AS_IMAGE_RESOURCE|LOAD_LIBRARY_AS_DATAFILE);
 demand(module!=nullptr,"cannot inspect distribution");
 ComPtr<IWICImagingFactory> wic;
 check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
 auto entry=[&](int slot){
  auto item=FindResourceW(module,MAKEINTRESOURCEW(slot),RT_RCDATA);
  demand(item!=nullptr,"missing resource");
  auto data=LoadResource(module,item);
  const BYTE* src=(const BYTE*)LockResource(data);
  size_t n=SizeofResource(module,item);
  demand(src&&n,"empty entry");
  Reader expected(slot-201);
  demand(expected.left==n&&!memcmp(src,expected.pos,n),"shipped resources differ from build");
  return Reader(src,n);
 };
 for(int i=0;i<Count;i++){
  auto raw=entry(201+i);
  Rig r;r.loadBody(i,raw,wic.Get());demand(r.nb&&r.clips.count(0),"absent permanent model");
 }
 for(int i=0;i<Extra;i++){
  auto image=entry(301+i);
  RawImage list;list.decode(wic.Get(),image.pos,UINT(image.left));demand(list.w>=64&&list.h>=64,"empty optional portrait");
  demand(!FindResourceW(module,MAKEINTRESOURCEW(207+i),RT_RCDATA),"additional rig embedded");
 }
 FreeLibrary(module);
 auto base=L"..\\build\\verify-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
 Store store(base,dir+L"\\CompanionStore");
 Work index(-1,Task::Refresh);index.run(store);
 demand(index.error==Error::None,"no catalog");
 for(int i=Count;i<Total;++i){
  Work install(i,Task::Install);install.run(store);
  demand(install.error==Error::None&&install.rig&&install.item.same(index.index[i]),"pack not installable");
  install.rig.reset();
  Work read(i,Task::Load,install.item);read.run(store);
  demand(read.error==Error::None&&read.rig&&read.rig->id==i,"offline check");
  library.active=move(read.rig);
  auto p=makePet(i,32);
  for(int j=0;j<60;j++)p.advance(p.tip+V{-5.f,0},1.f/120);
  p.body.render(i,p.rig.pose,p.view,32);
  demand(p.body.W>5&&p.body.fromRig(),"empty rendered bitmap");
  library.active.reset();
  demand(store.remove(i)==Error::None,"uninstall check");
 }
 demand(RemoveDirectoryW(store.cache().c_str())&&RemoveDirectoryW(base.c_str()),"distribution left files");
 printf("Distribution verified: 6 resident meshes, 6 portraits, 6 signed installs / offline loads / renders / removals\n");
}
#include "companion_demo.hpp"
#include "companion_metrics.hpp"
#include "expression_checks.hpp"
#include "contact_checks.hpp"
#include "quiet_checks.hpp"
#include "flight_checks.hpp"
static void pageChecks(){
 static_assert(W==720&&H==634&&Count==6,"fixed 2.3 window and one six-slot strip");
 // Partial last page, double-tap, wrap, reverse without a position jump.
 CompanionPages<19> pages;pages.reset(18);
 demand(pages.first()==18&&pages.end()==19,"partial last page");
 pages.turn(1);pages.advance(.078f);
 float out=pages.offset(18),in=pages.offset(0);
 pages.turn(-1);
 demand(abs(out-pages.offset(18))<.0001f&&abs(in-pages.offset(0))<.0001f,"strip reversal jumped");
 pages.advance(.24f);pages.turn(-1);pages.turn(-1);
 for(int j=0;j<34;j++)pages.advance(.016f);
 demand(!pages.moving()&&pages.page==1,"queued strip turn");
 auto panel=std::make_unique<Studio>();auto& u=*panel;
 int calls=0;
 u.cfg.theme=Turtle;u.pages.reset(Turtle);
 u.onSelection=[&](){calls++;};
 u.onPack=[&](int,catalog::Task){calls++;};
 u.point({-10,-10});
 for(int hz:{30,60,144,240})for(int direction:{-1,1}){
  for(int pass=0;pass<PartnerStrip::total;++pass){
   int next=PartnerStrip::wrapPage(u.pages.page+direction);
   tapUI(u,direction>0?NextPage:PrevPage);
   int count=0;
   while(u.pages.moving()&&count++<hz){
    for(int j=0;j<Count;j++)
     demand(u.which({105.f+102.f*j,366})==Backdrop,"hit during gallery motion");
    u.tick(1.f/hz);
   }
   demand(!u.pages.moving()&&u.pages.page==next,"wrong page");
   for(int j=u.pages.first();j<u.pages.end();++j){
    auto cell=u.box(First+j);
    demand(cell.left>u.box(PrevPage).right&&cell.right<u.box(NextPage).left&&
           cell.top==330&&cell.bottom==427&&u.which(middle(cell))==First+j,"card overlap");
    if(optional(j)){
     int op=Quick+j-Count;
     demand(u.which(middle(u.box(op)))==op,"wrong download badge");
    }
   }
   demand(u.selected()==Turtle&&u.cfg.theme==Turtle&&!calls,"browsing changed active companion");
  }
 }
 u.focus=First+Turtle;u.keyboard=true;u.turnPage(1);
 demand(u.focus==First+Count+Turtle,"lost keyboard focus");
 u.tick(.25f);u.stepSelection(-1);
 demand(u.selected()==Total-1&&u.cfg.theme==Turtle&&u.placeholder()&&calls==1,"selection across pages");
 printf("Gallery: fixed window, partial last page, both directions and four display rates\n");
}

int wmain(int argc,wchar_t**argv){
 if(argc==4&&!wcscmp(argv[1],L"--restore-on-exit"))
  return watchCursor(wcstoul(argv[2],nullptr,10),wcstoul(argv[3],nullptr,10));
 check(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
 try{
  auto boot=seconds();library.load();
  if(argc==2&&!wcscmp(argv[1],L"bench")){
   printf("Original six decoded in %.2f ms\n",(seconds()-boot)*1000);
   profileFrames();
  }
  if(argc==3&&!wcscmp(argv[1],L"package"))checkDistribution(argv[2]);
  if(argc==3&&!wcscmp(argv[1],L"bundle"))offlineChecks(argv[2]);
  if(argc==3&&!wcscmp(argv[1],L"frames"))demoFrames(_wtoi(argv[2]));
  if(argc==2&&!wcscmp(argv[1],L"kinetic"))kinetic();
  if(argc==1||!wcscmp(argv[1],L"pages"))pageChecks();
  if(argc==1||!wcscmp(argv[1],L"contacts"))contact_checks::run();
  if(argc==1||!wcscmp(argv[1],L"flight"))flight_checks::run();
  if(argc==1||!wcscmp(argv[1],L"quietposes"))quiet_checks::run();
  if(argc==1||!wcscmp(argv[1],L"expressions"))expressiveQA();
  if(argc==1||!wcscmp(argv[1],L"budget"))budgetChecks();
  if(argc==2&&!wcscmp(argv[1],L"bounds"))monitorEdges();
  if(argc==2&&!wcscmp(argv[1],L"edges"))silhouette();
  if(argc==1||!wcscmp(argv[1],L"store"))installChecks();
  if(argc==1||!wcscmp(argv[1],L"gallery"))gallery();
  if(argc==1||!wcscmp(argv[1],L"faces")){sampleGrips();chargeChecks();}
  if(argc==1||!wcscmp(argv[1],L"gaits"))gaitChecks();
  if(argc==1||!wcscmp(argv[1],L"live"))liveSwitch();
  library.active.reset();
 }catch(const std::exception&e){fprintf(stderr,"FAILED: %s\n",e.what());return 1;}
 CoUninitialize();return 0;
}
