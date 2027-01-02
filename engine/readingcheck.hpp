#pragma once
#include "qa.hpp"
#include "preferences.hpp"
namespace trail {
// Inspect the real Windows capture flag on our own hidden overlay only.
// Cursor writes, input and screen presentation stay inside the test sandbox.
inline void streamQA(){
 if(!captureExclusionAvailable()){printf("SKIP capture exclusion unavailable on this Windows build\n");return;}
 for(int launch=0;launch<2;launch++){
  Desktop overlay;Settings s;s.size=50;
  probe::lastSurface=nullptr;
  auto frames=[](){
   int goal=probe::frame+4;
   double end=seconds()+4;
   while(probe::frame<goal&&seconds()<end)Sleep(1);
   require(probe::frame>=goal,"no capture test frames");
  };
  overlay.configure(s);overlay.start(nullptr);overlay.enable(true);frames();
  HWND layer=probe::lastSurface;
  auto check=[&](bool allow){
   double end=seconds()+3;
   while(overlay.recordingMode()!=int(allow)&&seconds()<end)Sleep(1);
   require(overlay.recordingMode()==int(allow),"capture menu state mismatch");
   DWORD value=0;
   require(layer&&layer==probe::lastSurface&&GetWindowDisplayAffinity(layer,&value),"capture surface unavailable");
   require(value==(allow?WDA_NONE:WDA_EXCLUDEFROMCAPTURE),"capture policy disagrees with menu");
  };
  check(false);
  overlay.toggleRecording();frames();check(true);
  s.theme=1;s.outline=false;overlay.configure(s);frames();check(true);
  overlay.enable(false);overlay.toggleRecording();check(false);
  overlay.toggleRecording();check(true);overlay.enable(true);frames();check(true);
  overlay.toggleRecording();frames();check(false);
  // Leave the override on at shutdown. A new process must default to hidden.
  overlay.toggleRecording();frames();check(true);overlay.shutdown();
 }
 printf("PASS real overlay capture flags: hidden on launch, stream on/off, partner change, pause, resume and restart\n");
}
inline void thumbnailQA(){
 using Strip=TaskPreview;
 require(Strip::match(L"XamlExplorerHostIslandWindow",true)&&!Strip::match(L"TaskListThumbnailWnd",true)&&
         Strip::match(L"Xaml_WindowedPopupClass",true),"taskbar host not recognized");
 for(auto name:{L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L"CabinetWClass",L"tooltips_class32",L"#32768",
                L"TopLevelWindowForOverflowXamlIsland",L"TrayNotifyWnd",L"OtherApp"})
  require(!Strip::match(name,true),"tray or ordinary Explorer surface mistaken for a preview");
 require(!Strip::match(L"XamlExplorerHostIslandWindow",false),"wrong owner");
 // Reproduce the measured Win11 host, including its monitor-sized
 // bounds. All windows and role changes in this test are private.
 HINSTANCE mod=GetModuleHandleW(nullptr);
 auto popup=[&](const wchar_t* name,int w,int h){
  WNDCLASSEXW wc{sizeof(wc)};
  wc.hInstance=mod;wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=name;
  require(!!RegisterClassExW(&wc),"preview test class");
  HWND host=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,name,L"",WS_POPUP,0,0,w,h,
                            nullptr,nullptr,mod,nullptr);
  require(host!=nullptr,"preview test host");return host;
 };
 HWND panel=popup(L"TopLevelWindowForOverflowXamlIsland",234,234);
 HWND preview=popup(L"XamlExplorerHostIslandWindow",2560,1440);
 HWND child=CreateWindowExW(0,L"STATIC",L"",WS_CHILD,630,1210,656,172,preview,nullptr,mod,nullptr);
 probe::shellTarget=panel;probe::taskTarget=panel;
 Pet point;point.cfg.size=50;point.cfg.distance=35;point.screen=rect(0,0,2560,1440);
 point.reset({2260,1300});point.advance(point.tip,1.f/60);
 point.body.outlineBox=around(V{},25,23);point.placed=point.anchor;point.opacity=1;
 Strip strip;V before=point.anchor;
 require(!strip.sample(point,1,0)&&(point.anchor-before).len2()==0,"tray diverted companion");
 probe::taskTarget=child;point.reset({950,1290});point.placed=point.anchor;
 require(strip.sample(point,1,.04)&&strip.card==preview,"full-screen XAML parent was rejected");
 strip.observe(nullptr,.064);require(strip.card==preview,"brief shell hand-off dropped preview");
 strip.observe(nullptr,.17);require(!strip.card,"preview leaked into normal desktop");
 // Hit only the real content, with a narrow gap between two cards.
 // At the taskbar, along each rim and around all four corners, both
 // centres can be out of the preview while its edge still hides ink.
 probe::taskHit=[](POINT p)->HWND{
  return p.x>=630&&p.x<1286&&(p.x<954||p.x>962)&&p.y>=1210&&p.y<1382?
         probe::taskTarget:nullptr;
 };
 point.body.outlineBox=around(V{},25,23);point.opacity=1;
 strip.monitor(RECT{0,0,2560,1440},RECT{0,0,2560,1392});
 point.tip={880,1425};point.placed={918,1415};
 require(!strip.sample(point,1,.20),"proximity alone moved a stationary pet to the cursor");
 point.placed={918,1402};
 require(strip.sample(point,1,.21),"popup opened across a stationary pet's outline");
 int contacts=0;
 for(float x:{614.f,800.f,958.f,1301.f})for(float y:{1195.f,1295.f,1396.f}){
  Strip fresh;
  point.tip={x,y};point.placed={1510,1050};
  require(!fresh.sample(point,1,.20),"a pointer corner alone must not transfer the pet");
  point.placed={x,y};
  require(fresh.sample(point,1,.205),"missed body crossing a rounded corner or gutter");
  for(int k=0;k<60;k++)require(fresh.sample(point,1,.21+k/143.),"edge target lost at rest");
  contacts++;
 }
 for(V p:{V{609,1265},V{1306,1288},V{791,1190},V{900,1400},V{609,1190},V{1306,1400}}){
  Strip fresh;point.tip={550,1150};point.placed=p;
  require(fresh.sample(point,1,.25),"partial body overlap was missed");
  contacts++;
 }
 point.tip={880,1250};point.placed={930,1210};
 require(strip.sample(point,1,.4),"inside strip");
 probe::taskTarget=nullptr;
 require(strip.sample(point,1,.46),"transient XAML gap caused a hand-off");
 require(!strip.sample(point,1,.55),"stale strip remained active");
 probe::taskHit=nullptr;
 probe::taskTarget=probe::shellTarget=nullptr;
 DestroyWindow(preview);DestroyWindow(panel);
 UnregisterClassW(L"XamlExplorerHostIslandWindow",mod);
 UnregisterClassW(L"TopLevelWindowForOverflowXamlIsland",mod);
 constexpr int rates[]={60,75,90,120,143,144,165,180,240};
 constexpr float scales[]={1.f,1.25f,1.5f,1.75f,2.f};
 int checked=0;
 probe::TrialScheme scheme;scheme.reset(0);probe::trial=&scheme;
 int full=0,handSize=0;
 {
  PointerLease lease;
  require(lease.finishPreview()&&!scheme.writes,"preview without pointer ownership");
  for(int id=0;id<Count;id++){
   require(lease.acquire(themes[id]),"could not lease preview roles");
   Stencil stencil;
   auto handImg=stencil.make(true,themes[id]);
   C handInk=probe::getCenter(handImg,true);
   DestroyCursor(handImg);
   auto measure=[&](int index){
    int extent=0;
    C center=probe::getCenter(scheme.slots[index],true,nullptr,&extent);
    require(center==(index==1?handInk:themes[id].accent),"wrong preview colour");
    return extent;
   };
   full=measure(0);handSize=measure(1);
   auto beam=scheme.slots[2];
   int beamSize=measure(2),edgeSize=measure(3),start=scheme.writes;
   require(full>=11&&handSize>=full&&beamSize>=9&&edgeSize>=9&&lease.safe(),"native cursor is only a speck");
   require(lease.finishPreview()&&!lease.onPreview()&&measure(0)==full&&measure(1)==handSize&&
           scheme.writes==start&&beam==scheme.slots[2],"ordinary motion reinstalled a cursor");
   // Ask Windows to rasterize the created HCURSOR at its true size
   // and compare every pixel using the physical hotspot, never a
   // manually resized preview. Exercise drag, movement and role changes.
   for(int hz:rates)for(float scale:scales){
    DesktopFrames frames;Region region;PreviewCursor cursor;
    Pet m;m.cfg.theme=id;m.cfg.size=50;m.cfg.distance=35;m.screen=rect(-2560,0,2560,1440);
    m.reset({-1620,1416});
    Paint g;Surface sample;sample.create(g,512,512);
    double t=0;
    for(int n=0;n<28;n++){
     // Uneven presentation, including one 42 ms frame. Check that the
     // next pose is current even after missing several display ticks.
     float dt=n==16?.042f:(1.f+.095f*sin(n*1.4f))/hz;
     t+=dt;
     int x=int(round((-1620+172*sin(n*.15f))*scale)),y=int(round((1303+49*cos(n*.31f))*scale));
     bool hand=n>=10&&n<14;
     m.advance({x/scale,y/scale},dt,hand);
     if(n==13)m.event(Event::Down);
     if(n==24)m.event(Event::Up);
     V home=m.anchor;
     region.update(m,scale,t);
     auto& frame=frames.draw(m,region,scale,false);
     int hx=x-region.x,hy=y-region.y;
     int prior=scheme.writes;
     auto reach=PreviewCursor::reach(m,scale);
     require(cursor.compose(lease,frame,hx,hy,hand,t,0,true,reach),"native transfer failed");
     require(scheme.writes==prior+2,"unpaired or duplicate cursor refresh");
     require(cursor.image.intact(scheme.slots[hand?0:1]),"sibling role lost composite hotspot");
     HCURSOR pic=scheme.slots[hand?1:0];
     auto hot=cursor.image.hot();int size=max(cursor.image.size(),cursor.image.height());
     if(size>sample.w)sample.create(g,size,size);
     require(size<=1024&&cursor.image.intact(pic)&&scheme.slots[2]==beam,"bad cursor metadata");
     memset(sample.bits,0,size_t(sample.w)*sample.h*4);
     require(!!DrawIconEx(sample.dc,0,0,pic,0,0,0,nullptr,DI_NORMAL),"native rendering failed");
     GdiFlush();
     int body=0;
     for(int j=0;j<frame.h;j++)for(int i=0;i<frame.w;i++){
      int sx=i-hx+hot.x,sy=j-hy+hot.y;
      C expected=reinterpret_cast<C*>(frame.bits)[j*frame.w+i];
      C got=sx>=0&&sy>=0&&sx<size&&sy<size?reinterpret_cast<C*>(sample.bits)[sy*sample.w+sx]:0;
      if(got!=expected)for(int shift:{0,8,16,24})
       require(abs(int(expected>>shift&255)-int(got>>shift&255))<=2,"miniature, offset or dimmed cursor");
      if((abs(i-hx)>15*scale||abs(j-hy)>15*scale)&&(got>>24)>100)body++;
     }
     require(body>100&&(m.anchor-home).len2()==0&&m.drawSize()==50,"missing or displaced companion");
     int writes=scheme.writes;
     require(cursor.compose(lease,frame,hx,hy,hand,t+.001,0,true,reach)&&scheme.writes==writes,"duplicate role write");
     checked++;
    }
    require(lease.finishPreview()&&measure(0)==full&&measure(1)==handSize,"end at the edge");
    auto& edge=frames.draw(m,region,scale,false);
    for(int i:{2,3,waitRole,waitRole+1}){
     require(cursor.compose(lease,edge,int(round(m.tip.x*scale))-region.x,
         int(round(m.tip.y*scale))-region.y,i,.50+i*.01)&&cursor.image.intact(scheme.slots[i]),
         "edge pointer shape changed layers");
    }
    require(lease.finishPreview()&&measure(2)==beamSize&&measure(3)==edgeSize,"edge pin not restored");
    beam=scheme.slots[2];
    probe::getCenter(scheme.slots[waitRole],true,nullptr,nullptr,themes[id].accent);
    scheme.delayRole=0;scheme.failuresLeft=1;
    cursor.reset();
    auto& frame=frames.draw(m,region,scale,false);
    require(!cursor.compose(lease,frame,int(round(m.tip.x*scale))-region.x,
            int(round(m.tip.y*scale))-region.y,false,1.)&&measure(0)==full&&measure(1)==handSize,
            "a refused native cursor left a missing tip");
   }
   lease.release();
   require(!lease.onPreview()&&visibleRoles()&&probe::getCenter(scheme.slots[0])==probe::savedArrow&&
           probe::getCenter(scheme.slots[1])==probe::savedHand,"pausing on preview left an override");
  }
  for(int role:{0,1}){
   require(lease.acquire(themes[Turtle]),"preview failure case setup");
   require(lease.publishPreview(duplicateCursor(scheme.slots[role]),role),"stage preview rollback");
   scheme.delayRole=role;scheme.failuresLeft=1;
   require(!lease.finishPreview(),"ignored a failed shell cursor write");
   lease.release();
   require(!lease.restoreError()&&visibleRoles()&&probe::getCenter(scheme.slots[0])==probe::savedArrow&&
           probe::getCenter(scheme.slots[1])==probe::savedHand,"partial preview update did not recover");
  }
 }
 probe::trial=nullptr;
 printf("PASS XAML, tray, restore, %d edges, %d/%d px native dot/link, %d native frames, %d pets at %zu rates x %zu DPIs\n",
        contacts,full,handSize,checked,Count,std::size(rates),std::size(scales));
}
inline void readingQA(){
 // An older user's sleep preference must not disable reading or naps.
 PreferencesFile file;
 file.dir=L"../checks/read-"+std::to_wstring(GetCurrentProcessId());
 require(!!CreateDirectoryW(file.dir.c_str(),nullptr),"create isolated preference fixture");
 auto path=file.dir+L"/settings.ini";
 for(int nap:{0,1}){
  auto f=_wfopen(path.c_str(),L"wb");
  require(f!=nullptr,"create legacy settings");
  fprintf(f,"PokeTrail 1\nsize=50\nspeed=33\nspecies=4\noutline=1\neffects=0\nnap=%d\nkeep=1\nnight=1\n",nap);
  if(nap)fprintf(f,"distance=18\n");
  fclose(f);
  auto s=file.load();
  require(s.size==50&&s.power==33&&s.theme==4&&s.outline&&!s.effects&&s.autoFade&&s.keep&&s.night&&
          s.distance==nap*18,"legacy preference migration");
  for(bool on:{false,true}){
   s.autoFade=on;require(file.write(s),"persist auto fade");
   auto back=file.load();
   require(back.autoFade==on&&back.distance==s.distance&&back.keep&&back.theme==s.theme,"auto fade round trip");
  }
 }
 DeleteFileW(path.c_str());RemoveDirectoryW(file.dir.c_str());
 int frames=0;
 for(int hz:{30,60,120,144,165,240}){
  float dt=1.f/hz;
  for(bool keep:{false,true}){
   Pet m;m.cfg.keep=keep;m.cfg.size=50;m.reset({510,275});
   auto tick=[&](bool text,bool link=false){
    float alpha=m.opacity;
    m.advance(m.tip,dt,link,text,false,text);
    require(m.opacity>=Reading::dim-.0001f&&m.opacity<=1&&abs(m.opacity-alpha)<5.32f*dt,"discontinuous opacity");
    frames++;
   };
   for(int i=0;i<2*hz;i++)tick(i%2);
   require(m.opacity==1&&m.letter.u==0,"single samples pulsed the pet");
   for(int i=0;i<hz;++i)tick(true);
   for(int i=0;i<3*hz;++i){
    bool text=i%max(2,int(.1f*hz))==0;
    tick(text,!text);
    require(abs(m.opacity-Reading::dim)<.0001f&&m.letter.u==1&&m.hoverLift.x<.001f,"inline icons broke reading");
   }
   m.cfg.autoFade=false;
   for(int i=0;i<hz;++i)tick(true);
   require(m.opacity>.9999f&&m.letter.u==1,"disabling transparency removed text input");
   for(int i=0;i<6*hz;i++)tick(true);
   require(m.nap>1.f,"rest was disabled with transparency");
   m.advance(m.tip+V{1,0},dt,false,true,false,true);
   require(!m.nap,"did not wake with transparency off");
   m.cfg.autoFade=true;
   for(int i=0;i<hz;++i)tick(true);
   for(int i=0;i<int(.15f*hz);i++)tick(false);
   require(abs(m.opacity-Reading::dim)<.0001f,"short break in text caused a flash");
   for(int i=0;i<hz;i++)tick(false);
   require(m.opacity>.9999f&&m.letter.u==0,"leaving text left residual fade");
  }
 }
 printf("PASS legacy and saved preferences, %d reading frames at 30-240 Hz, native pointer, switching, sleep and wake\n",frames);
}

// Compare the actual pixels of a complete frame against precisely the
// same pose with the cursor omitted. Only the small hotspot may differ.
inline void morphPixelsQA(){
 DesktopFrames shown,reference;
 int frames=0,interruptions=0,mismatches=0,empty=0;
 float worstShift=0;
 for(int id=0;id<Count;id++)for(float dpi:{1.f,1.5f,2.f}){
  Pet pet;pet.cfg.theme=id;pet.cfg.size=50;pet.cfg.power=0;pet.cfg.distance=8;
  V origin{430,290};pet.reset(origin);
  Region r;double t=0;
  BYTE* front=nullptr;int priorIndex=0;C sample=0;
  for(int role=1;role<=8;role++)for(int n=0;n<84;n++){
   float dt=1.f/60;t+=dt;
   bool on=(n>=3&&n<10)||(n>=19&&n<52);
   bool text=role==1&&on,link=role==7&&on,busy=role==8&&on;
   Pin edge=on&&role>=2&&role<=6?Pin(role):Pin::Dot;
   V at=origin+V{round(22.f*sin(float(t)*4.f)*dpi),round(7.f*cos(float(t)*3.f)*dpi)}/dpi;
   V prior=pet.anchor;
   pet.advance(at,dt,link,text||resizePin(edge),busy,text,edge);
   if(n==17){
    bool shrinking=role<=6?pet.letter.v<0:role==7?!pet.previousLink:pet.waiting.velocity<0;
    require(shrinking,"test failed to interrupt an active shape");interruptions++;
   }
   if(n==49){
    bool complete=role<=6?pet.letter.u==1:role==7?pet.linkAmount>.98f:pet.waiting.progress==1;
    require(complete,"shape did not reach its target");
   }
   worstShift=max(worstShift,(pet.anchor-prior).len());
   r.update(pet,dpi,t);
   auto& out=shown.draw(pet,r,dpi,false);
   // The previous surface must survive both rendering and a region resize.
   if(front){
    require(front!=out.bits,"drawing into the front buffer");
    require(reinterpret_cast<C*>(front)[priorIndex]==sample,"previous frame was cleared");
   }
   auto& ref=reference.draw(pet,r,dpi,true);
   auto a=reinterpret_cast<const C*>(out.bits),b=reinterpret_cast<const C*>(ref.bits);
   int tx=int(round(at.x*dpi))-r.x,ty=int(round(at.y*dpi))-r.y;
   int pad=int(ceilf(15*dpi)),area=0,peak=0,index=0;
   for(int y=0,j=0;y<r.h;y++)for(int x=0;x<r.w;x++,j++){
    if(abs(x-tx)<=pad&&abs(y-ty)<=pad)continue;
    if(a[j]!=b[j])mismatches++;
    int alpha=a[j]>>24;
    if(alpha>50)area++;
    if(alpha>peak){peak=alpha;index=j;}
   }
   if(area<50*dpi*dpi||peak<75)empty++;
   priorIndex=index;
   front=out.bits;sample=a[index];frames++;
  }
 }
 printf("DIB 6 pets x 8 roles x 3 scales, %d frames, %d reversals, %d non-pointer pixel differences, %d missing bodies, max step %.2f px\n",
        frames,interruptions,mismatches,empty,worstShift);
 require(!mismatches&&!empty&&worstShift<11,"cursor animation blanked or changed the body");
}

// Exercise the actual panel roles and the shell paths, including an
// Explorer details list, its splitter, column headers and renaming field.
inline void explorerQA(){
 Studio u;u.active=true;
 auto panel=[&](V p,int expected){
  u.point(p);
  require(u.panelRole()==expected&&systemShape(expected)&&!u.drawLocalPet(),"wrong control role or duplicate pet");
 };
 for(int i:{Minimize,Close,ThemeMode,CheckUpdate,ShowDizzy,Apply,ToggleOutline,ToggleEffects,
            ToggleKeep,ToggleLogin,ToggleAutoFade})panel(middle(u.box(i)),1);
 for(int op:{PrevPage,NextPage})panel(middle(u.box(op)),1);
 for(int i=First;i<=Last;i++){
  u.pages.reset(i-First);panel(middle(u.box(i)),1);
 }
 for(int i:{DistanceBar,StrengthBar,SizeBar})panel(middle(u.box(i)),3);
 panel({93,30},0);panel(middle(u.box(Stage)),0);panel(middle(u.sample),2);
 panel({u.sample.left,middle(u.sample).y},3);panel({middle(u.sample).x,u.sample.top},4);
 panel({u.sample.left,u.sample.top},5);panel({u.sample.right,u.sample.top},6);
 u.active=false;require(u.drawLocalPet(),"paused preview missing");
 u.active=true;u.playing=true;require(u.drawLocalPet(),"explicit demo missing");
 CursorSample cursor;HCURSOR shape=nullptr;POINT pos{};bool hidden=false;
 probe::mouseX=321;probe::mouseY=219;
 require(cursor.sample(1.,pos,shape,hidden)&&pos.x==321&&pos.y==219,"stale shell position");
 probe::positionMiss=2;
 for(int i=1;i<=2;i++)require(!cursor.sample(1+i*.013,pos,shape,hidden)&&cursor.defer,"brief loss used stale role position");
 probe::mouseY+=2;
 require(cursor.sample(1.04,pos,shape,hidden)&&!cursor.defer&&pos.y==221,"position did not resume");
 probe::positionMiss=1;
 require(!cursor.sample(1.2,pos,shape,hidden)&&!cursor.defer,"position frozen too long");
 require(cursor.sample(1.21,pos,shape,hidden),"position stale after loss");
 probe::positionMiss=1;probe::misses=1;
 require(!cursor.sample(1.22,pos,shape,hidden)&&!cursor.defer,"inaccessible desktop not hidden");
 probe::misses=0;probe::positionMiss=0;
 int frames=0,pixels=0,retile=0,missing=0,excess=0,marks=0;
 float worst=0;
 for(int hz:{30,60,144,240}){
  float dt=1.f/hz;
  Reading fade;
  for(int i=0;i<4*hz;i++){
   bool text=i%hz<hz/9;
   require(fade.advance(true,text,text,false,dt,960)>.9999f,"a fast sweep across a label flashed");
  }
  for(int i=0;i<hz;i++)fade.advance(true,true,true,false,dt,0);
  require(fade.focused&&abs(fade.fade.x-(1-Reading::dim))<.001f,"reading did not take over on stop");
  for(int id=0;id<Count;id++)for(int path=0;path<4;path++){
   float dpi=hz==30?1.25f:hz==60?1.5f:hz==240?2.f:1.f;
   Pet p;p.cfg.theme=id;p.cfg.size=50;p.cfg.power=0;p.cfg.distance=path==2?MaxDistance:path==1?24:0;
   p.screen=rect(0,0,2560,1440);
   Region r;DesktopFrames rendered;
   for(int k=0;k<=4*hz;k++){
    float t=k*dt;
    V q{1260+118*sin(t*4),1392+39*cos(t*11)};
    bool link=q.y>=1392,text=false,wait=false;
    Pin edge=Pin::Dot;
    if(path==1){
     q={324+25*cos(t*9),543+493*sin(t*2.9f)};
     link=false;wait=k%51<3;
    }else if(path==2){
     q={485+429*cos(t*3.9f),101+96*sin(t*6)};
     link=q.x<245||q.y<=27;text=!link&&q.x<460&&q.y>96;
     if(abs(q.x-248)<6||abs(q.x-727)<7||abs(q.x-872)<5)edge=Pin::Horizontal;
    }else if(path==3){
     q={690+344*sin(t*2.8f),746+31*sin(t*12)};
     link=false;p.cfg.distance=int(round(MaxDistance*sat(t*.5f)));
    }
    q={round(q.x*dpi)/dpi,round(q.y*dpi)/dpi};
    if(!k)p.reset(q);
    V oldAnchor=p.anchor,oldPin=p.tip;Region before=r;
    p.advance(q,dt,link,text||resizePin(edge),wait,text,edge);
    if(path==1||path==2){
     if(k%hz==hz/5)p.event(Event::Down);
     if(k%hz==hz*3/5)p.event(Event::Up);
    }
    r.update(p,dpi,t);
    // Even far away, a departing click must never drag the window
    // behind it and then release it in a single frame.
    r.fadeMarks(p,dpi);
    for(const auto& mark:p.sparks)if(mark.visibility<1)marks++;
    auto bounds=p.bounds();
    require(r.x<=bounds.left*dpi&&r.y<=bounds.top*dpi&&r.x+r.w>=bounds.right*dpi&&r.y+r.h>=bounds.bottom*dpi,
            "shell pose clipped by backing store");
    if(k){
     if(before.w!=r.w||before.h!=r.h)retile++;
     V box{float(r.x-before.x),float(r.y-before.y)};
     float extra=box.len()-dpi*max((p.anchor-oldAnchor).len(),(p.tip-oldPin).len());
     if(extra>1.5f)excess++;
     worst=max(worst,extra);
    }
    if(id==Turtle||(hz==144&&path==0)){
     Surface& s=rendered.draw(p,r,dpi,false);
     int tx=int(round(p.tip.x*dpi))-r.x,ty=int(round(p.tip.y*dpi))-r.y;
     int radius=int(ceil(15*dpi)),count=0;
     for(int y=0;y<r.h&&count<48;y+=2)for(int x=0;x<r.w;x+=2){
      if(abs(x-tx)<=radius&&abs(y-ty)<=radius)continue;
      if(s.bits[(y*r.w+x)*4+3]>48)count++;
     }
     if(count<24)missing++;
     pixels++;
    }
    frames++;
   }
  }
 }
 printf("panel, tray and Explorer: %d poses, %d rendered, %d missing, %d resizes, %d discontinuities, max excess %.2f physical px\n",
        frames,pixels,missing,retile,excess,worst);
 require(marks>0&&!missing&&!retile&&!excess,"unexpected layer jump or blank frame");
}

inline void trayQA(){
 // Reproduce the overflow flyout, a hidden XAML host, the one-pixel
 // helper and a tooltip. No real taskbar icon or application is opened.
 struct Stack {
  struct Item{int id;RECT box;};
  vector<Item> items;size_t i=0;
  bool next(HWND& id,RECT& box){
   if(i>=items.size())return false;
   id=reinterpret_cast<HWND>(INT_PTR(items[i].id));box=items[i++].box;return true;
  }
  bool cloaked(HWND h)const{return INT_PTR(h)==2;}
 };
 const RECT pet{2220,1228,2270,1278},pin{2212,1262,2228,1278};
 LayerOrder order;
 Stack shell{{{1,{2221,1267,2222,1268}},{2,{0,0,2560,1440}},{3,{0,1392,2560,1440}}}};
 require(!order.check(shell,pet,pin),"nonoverlapping topmost window caused a raise");
 for(int i=0;i<48;i++){
  Stack tray=shell;tray.items.push_back({4,{2170,1158,2404,1392}});
  require(order.check(tray,pet,pin),"tray did not restore z-order");
  for(int j=0;j<80;j++)require(!order.check(tray,pet,pin),"periodic flyout raise");
  tray.items.push_back({5,{2235,1222,2360,1251}});
  require(order.check(tray,pet,pin)&&!order.check(tray,pet,pin),"tooltip above pet missed or repeatedly raised");
  tray.items.back().box=RECT{1700,1200,1820,1250};
  require(!order.check(tray,pet,pin),"moving tooltip away caused a raise");
  tray.items.back().box=RECT{2225,1230,2345,1280};
  require(order.check(tray,pet,pin),"same tooltip re-entering hid the pet");
  require(!order.check(shell,pet,pin),"closing flyout should not reorder");
 }
 int shown=probe::showCalls,start=probe::frame;
 probe::mouseX=625;probe::mouseY=390;
 Settings s;s.size=50;
 Desktop overlay;overlay.configure(s);overlay.start(nullptr);overlay.enable(true);
 auto until=[](int goal){
  double end=seconds()+3;
  while(probe::frame<goal&&seconds()<end)Sleep(1);
  require(probe::frame>=goal,"tray renderer stalled");
 };
 until(start+6);
 int writes=probe::nset;
 if(captureExclusionAvailable()&&overlay.recordingMode()!=-1){
  require(overlay.recordingMode()==0,"recording enabled at launch");
  for(int mode:{1,0,1,0}){
   overlay.toggleRecording();until(probe::frame+3);
   require(overlay.recordingMode()==mode,"tray switch not applied");
  }
 }
 for(int n=0;n<60;++n){
  probe::mouseX=625+(n%5)*21;probe::mouseY=390+(n/5%4)*23;
  probe::overLink=n%5==1;probe::hit=n%6==2?VK_LBUTTON:0;
  if(n%3==1)probe::misses=2;
  until(probe::frame+3);
 }
 probe::overLink=false;probe::hit=0;
 overlay.shutdown();
 require(probe::showCalls==shown+1&&probe::nset==writes,"tray restored or showed the layer more than once");
 printf("PASS 48 flyout/tooltip cycles, 60 icon changes, %d live DIB frames, one initial show, no cursor reinstalls\n",int(probe::frame)-start);
}
}
