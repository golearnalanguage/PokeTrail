#pragma once
#include "qa.hpp"
#include "update.hpp"
#include "../mac/pinfilter.h"
namespace trail {

inline void thresholdQA(){
 int miss=0,early=0,n=0;
 float first=99,last=0;
 for(int wanted:{3,4,5})for(int hz:{30,60,120,144,165,240}) for(int d:{-1,1})
 for(float period:{.247f,.369f,.48f,.685f,.76f})
 for(float k:{.0f,.312f,.714f,1.553f,3.14f})
 for(float squeeze:{.64f,1.0f}){
  Winding w;w.dice=wanted==5?0x51f15eu:wanted==4?0x9e3779b8u:0x6d2b79f5u;V prev=dir(k)*53;prev.y*=squeeze;w.seed(prev);float t=0,hit=0;
  for(int i=1;i<=int(ceil(5.2f*period*hz));i++){
   t=float(i)/hz;float lap=t/period;
   if(lap>wanted)lap=float(wanted);
   V p=dir(k+d*lap*tau)*53;p.y*=squeeze;
   if(w.add(p,1.f/hz,(p-prev).len(),0,52)){
    first=min(first,lap);last=max(last,lap);hit=lap;break;
   }
   prev=p;
  }
  if(hit<wanted-.0002f&&hit>0){if(early++<5)printf("early %.5f hz%d d%d %.3f phase%.3f y%.2f\n",hit,hz,d,period,k,squeeze);}
  if(!hit){if(miss++<6)printf("miss %.6f hz%d d%d %.3f phase%.3f y%.2f\n",w.completed,hz,d,period,k,squeeze);}
  n++;
 }
 printf("random 3-5: miss %d early %d total %d first %.6f last %.6f\n",miss,early,n,first,last);
 require(!miss&&!early,"full consecutive turns");
}
inline void sustainedQA(){
 for(int wanted:{3,4,5})for(int hz:{60,144,240})for(int side:{-1,1})for(int type=0;type<5;type++){
  Winding winding;
  winding.dice=wanted==5?0x51f15e:wanted==4?0x9e3779b8:0x6d2b79f5;
  V prev{43,0};winding.seed(prev);
  for(int i=1;i<hz*4;i++){
   float t=i/float(hz),lap=t/.5f;
   if(type==0)lap=min(wanted-.03f,lap);
   if(type==1)lap=2.85f-abs(min(lap,5.7f)-2.85f);
   if(type==2)lap=min(lap,2.96f)+clamp(lap-3.6f,0.f,2.96f);
   if(type==3)lap=min(lap,2.f);
   if(type==4)lap=min(wanted-1.f,lap)+clamp(lap-wanted+.34f,0.f,2.f);
   V p=dir(lap*tau*side)*43.f;
   require(!winding.add(p,1.f/hz,(p-prev).len(),0,56),"interrupted or short turn");
   prev=p;
  }
 }
 int cases=0;
 int distribution[3]{};Winding roll;
 for(int i=0;i<3000;i++){int n=roll.draw();require(n>=3&&n<=5,"invalid turn target");distribution[n-3]++;}
 printf("draws 3/4/5: %d/%d/%d\n",distribution[0],distribution[1],distribution[2]);
 for(int n:distribution)require(n>860&&n<1140,"unbalanced turns");
 float least=10,most=0,reverse=0;
 for(int target=3;target<=5;target++)for(int id=0;id<Count;id++)for(int hz:{60,144})for(int side:{-1,1})for(float offset:{0.f,1.3f,3.22f}){
  Pet pet;pet.cfg.theme=id;pet.cfg.size=56;
  V center{427,302};
  auto pointer=[&](float lap){return center+dir(offset+side*lap*tau)*36.f;};
  pet.dizzy.turns.dice=target==5?0x51f15e:target==4?0x9e3779b8:0x6d2b79f5;
  pet.reset(pointer(0));float after=0,sway=0;bool fell=false,movingFall=false;
  for(int j=1;j<=int(hz*6.65f);j++){
   float lap=min(5.f,j/(.43f*hz));V p=pointer(lap);
   float prior=pet.path.yaw.a;
   pet.advance(p,1.f/hz);
   require((pet.tip-p).len2()==0,"dizzy moved the hotspot");
   auto& d=pet.dizzy;
   if(!d.active())continue;
   require(pet.anim.type!=Act::Glance,"idle interrupted recovery");
   require(lap>=target-.0002f&&d.laps==target&&d.side==-side,"early or reversed turn");
   if(d.age<=Dizzy::stop){
    float delta=d.side*wrap(pet.path.yaw.a-prior);
    after+=delta/tau;reverse=min(reverse,delta);
    if(d.age<0&&d.rate>1.8f&&d.lights>.3f)sway=max(sway,abs(pet.view.roll));
    if(d.age>.22f&&d.age<.42f&&d.rate>.85f&&abs(pet.view.fall)>.23f&&delta>0)movingFall=true;
    if(d.age<.45f&&d.age+d.leadTime>.1f)require(d.rate>.45f,"stopped before landing");
   }
   fell|=d.down>.97f;
  }
  require(after>1.81f&&after<3.18f&&sway>.085f&&movingFall&&fell&&!pet.dizzy.active(),"coast, stagger or stand up");
  least=min(least,after);most=max(most,after);cases++;
 }
 printf("coast %d cases, %.3f..%.3f additional turns, reverse %.6f rad\n",cases,least,most,reverse);
 require(reverse>-.0002f,"backwards during spin");
}
inline void parkingQA(){
 int scenarios=0;
 float low=100,high=0;
 for(int id=0;id<Count;id++)for(int size:{32,50,112})for(int hz:{30,120,240}){
  float dt=1.f/hz;
  Pet p;p.cfg.theme=id;p.cfg.size=size;p.screen=rect(-900,-500,1700,1000);
  V dot{-45,40};
  p.reset(dot);
  require(p.anchor.x>dot.x&&p.anchor.y<dot.y-.42f*size,"initial parking position");
  for(int j=0;j<hz;++j){dot.x+=size*4.f*dt;p.advance(dot,dt);}
  for(int j=0;j<3*hz;++j)p.advance(dot,dt);
  auto home=Pursuit::home(id,{1,-1});
  float up=(dot.y-p.anchor.y)/size;
  low=min(low,up);high=max(high,up);
  require(up>.43f&&up<.75f&&p.anchor.x>dot.x+.43f*size,"rest was not above and right");
  require((p.path.offset()-home).len()<.003f,"parking drift after the last step");
  if(size==50&&hz==120){
   for(int j=0;j<10*hz;j++)p.advance(dot,dt);
   require(p.nap>.5f&&p.anchor.y<dot.y-.35f*size,"nap returned to the baseline");
  }
  for(V at:{V{795,-475},V{795,400},V{-800,-475},dot}){
   for(int j=0;j<hz*3;j++)p.advance(at,dt);
   require((p.tip-at).len2()==0,"parking moved the hotspot");
   require((at.x>780?p.anchor.x<at.x:p.anchor.x>at.x)&&
           (at.y<-450?p.anchor.y>at.y:p.anchor.y<at.y),"resting side at monitor edge");
   scenarios++;
  }
 }
 printf("PASS %d return and corner cases, idle height %.2f..%.2f diameters above the dot\n",scenarios,low,high);
}
inline void spacingQA(){
 int n=0;
 float error=0,run=100;
 for(int id=0;id<Count;id++)for(int hz:{60,144})for(int px:{32,50,62,112})for(int extra:{8,16,24,35,MaxDistance}){
  Pet baseline,spaced;
  baseline.cfg.theme=spaced.cfg.theme=id;
  baseline.cfg.size=spaced.cfg.size=px;
  spaced.cfg.distance=extra;
  V p{800,520};float dt=1.f/hz;
  auto checkGap=[&](){
   // Measure the landing point independently of the flyer’s idle
   // animation. Different stride timings can shift its bob phase.
   V delta=(spaced.path.offset()-baseline.path.offset())*float(px);
   error=max(error,abs(delta.len()-extra));
   V body=spaced.anchor-baseline.anchor;
   require((body-delta).len()<(id==Mew?.006f*px:.08f),"visible gap drift");
   require(delta.x>extra*.55f&&delta.y<-extra*.55f,"spacing must extend both axes");
   require(body.unit().dot((baseline.anchor-p).unit())>.997f,"spacing left the resting diagonal");
  };
  baseline.reset(p);spaced.reset(p);
  for(int i=0;i<hz;i++){baseline.advance(p,dt);spaced.advance(p,dt);}
  checkGap();
  for(int i=0;i<hz*2;i++){
   p.x-=px*2.12f*dt;baseline.advance(p,dt);spaced.advance(p,dt);
   require((spaced.tip-p).len2()<.0001f,"spacing shifted the hotspot");
  }
  run=min(run,(spaced.anchor.x-baseline.anchor.x)/extra);
  for(int i=0;i<hz*3;i++){baseline.advance(p,dt);spaced.advance(p,dt);}
  checkGap();
  spaced.event(Event::Down);
  for(int i=0;i<hz;i++)spaced.advance(p,dt);
  require(spaced.spacing.x<.001f,"grab did not retract spacing");
  spaced.event(Event::Up);spaced.cfg.distance=0;
  for(int i=0;i<hz*2;i++)spaced.advance(p,dt);
  require(abs(spaced.path.shift.x-Pursuit::home(id,spaced.aim).x)<.005f,"spacing did not reset");
  n++;
 }
 printf("spacing %d cases, parked max error %.4f px, min gain on run %.3f\n",n,error,run);
 require(error<.24f&&run>.67f,"incorrect rest or follow gap");
 Studio u;u.tick(.02f);R box=u.box(DistanceBar);
 u.press(middle(box),1,false);u.release(middle(box),1);
 require(u.cfg.distance==25,"spacing centre");
 u.wheel(1);require(u.cfg.distance==27,"spacing wheel");
 u.press({box.right-1,middle(box).y},1,false);u.release({box.right-1,middle(box).y},1);
 require(u.cfg.distance==MaxDistance,"full spacing");
 bool tab=false;for(int j=0;j<24;j++){u.keyboardStep(false);tab|=u.focus==DistanceBar;}
 require(tab,"keyboard cannot reach distance");
}
inline void transientQA(){
 CursorSample cursor;HCURSOR marker=nullptr;POINT pt{};bool hidden=false;
 auto bounds=rect(0,0,float(GetSystemMetrics(SM_CXSCREEN)),float(GetSystemMetrics(SM_CYSCREEN)));
 auto editor=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,0,0,
    int(bounds.right),int(bounds.bottom),nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 require(editor&&!IsWindowVisible(editor),"hidden editor fixture");
 probe::foreground=editor;
 require(immersiveCursor(POINT{probe::mouseX,probe::mouseY}),"borderless fixture must cover the monitor");
 probe::textArea=true;probe::hit=VK_BACK;
 require(cursor.sample(1,pt,marker,hidden)&&!hidden,"text start");
 auto saved=marker;
 probe::misses=160;
 for(int i=0;i<160;i++){
  probe::mouseX+=1;
  require(cursor.sample(1+(i+1)/144.,pt,marker,hidden)&&hidden&&marker==saved&&pt.x==probe::mouseX,"typing lost shape or position");
 }
 probe::confined=true;probe::misses=1;
 require(!cursor.sample(2.14,pt,marker,hidden),"pointer lock ignored");
 probe::confined=false;
 require(immersiveCursor(pt,nullptr,true),"old I-beam leaked into a new full-screen app");
 probe::textArea=true;
 require(cursor.sample(2.15,pt,marker,hidden)&&marker==saved,"editor lost its I-beam");
 probe::textArea=false;
 require(cursor.sample(2.16,pt,marker,hidden)&&marker!=saved,"expected one real arrow sample");
 probe::misses=1;
 require(cursor.sample(2.56,pt,marker,hidden)&&hidden&&marker==saved,"arrow before key repeat hid the overlay");
 probe::hit=0;probe::textArea=false;probe::suppressed=true;
 require(!cursor.sample(2.6,pt,marker,hidden),"touch suppression ignored");
 probe::suppressed=false;
 require(cursor.sample(2.61,pt,marker,hidden)&&!hidden&&marker!=saved,"arrow lost after suppression");
 probe::misses=2;probe::caret=true;
 require(cursor.sample(3.05,pt,marker,hidden)&&hidden,"focused text with a parked arrow disappeared");
 probe::caret=false;
 require(!cursor.sample(3.1,pt,marker,hidden),"immersive non-editor should stay hidden");
 probe::foreground=nullptr;DestroyWindow(editor);
 Letter form;
 for(int n=0;n<400;n++)form.advance(n%2?Pin::Beam:Pin::Dot,1/120.f);
 require(form.u==0,"unstable OCR sample morphed the dot");
 for(int n=0;n<48;n++)form.advance(Pin::Beam,1/120.f);
 require(form.u==1&&form.form==Pin::Beam,"stable text failed to morph");
 for(int n=0;n<400;n++)form.advance(n%2?Pin::Beam:Pin::Dot,1/120.f);
 require(form.u==1,"unstable OCR sample collapsed text beam");
 ::pt::PinFilter filter;
 require(filter.accept(1,0,true)==0&&filter.pending()&&filter.accept(1,.016,true)==1,"Mac text confirmation");
 for(int i=1;i<=80;i++)
  require(filter.accept(i%2?-1:0,i*.05,false)==1,"Mac mixed text/arrow cursor flickered");
 require(filter.accept(-1,4.2,false)==1&&filter.accept(-1,5,false)==1,"Mac hidden text reset");
 require(filter.accept(-1,5.1,true)==0,"Mac stale shape after motion");
 require(filter.accept(2,5.2,true)==0&&filter.accept(2,5.21,true)==2,"Mac edge confirmation");
 require(filter.accept(8,5.3,false)==2&&filter.accept(8,5.33,false)==8,"Mac loading confirmation");
 require(filter.accept(-1,5.4,false)==8&&filter.accept(-1,5.85,false)==0,"Mac stuck busy cursor");
 unsigned icon[::pt::tile*::pt::tile]{};
 const unsigned palette[]={0xffee3030u,0xff23b339u,0xff334cffu,0xffffde31u};
 for(int j=0;j<24;j++)for(int i=0;i<24;i++){
  if(sq(i-11.5f)+sq(j-11.5f)<100)icon[j*24+i]=palette[(i<12)+2*(j<12)];
 }
 require(::pt::waitBall(icon),"Mac loading icon missed");
 for(auto& pixel:icon)if(pixel)pixel=0xffeecd23;
 require(!::pt::waitBall(icon),"Mac single colour cursor misread as loading");
 for(int j=0;j<24;j++)for(int i=0;i<24;i++)icon[j*24+i]=palette[(i<12)+2*(j<12)];
 require(!::pt::waitBall(icon),"Mac square artwork misread as loading");
 printf("full-screen typing 160 hidden samples, caret, pointer lock, app switch, suppression, 800 alternating text/arrow frames\n");
}
inline void versionQA(){
 using namespace releases;
 require(parse("3.0.0\n",6)==current&&parse("2.3.8",5)<current&&parse("2.3.7",5)<current&&parse("2.3.6",5)<current&&parse("2.3.5",5)<current&&parse("2.3.4",5)<current&&parse("2.3.3",5)<current&&parse("2.3.2",5)<current&&parse("2.3.1",5)<current&&parse("2.3.0",5)<current&&parse("2.2.1",5)<current&&parse("3.0.1\r\n",7)>current&&parse("2.2.0",5)<current&&parse("2.1.1",5)<current&&parse("2.1.0",5)<current&&parse("2.0.99",6)<current,"update ordering");
 for(auto s:{"","<html>","v2.2.1","2.1","-2.1.0","2.1.0.3","2.1.000","2.1.0\nbad","1000.1.1","3.0.1 https://example.invalid"})
  require(!parse(s,strlen(s)),"invalid version accepted");
 Studio u;int clicked=0;u.onUpdate=[&](){clicked++;};
 for(bool dark:{false,true}){
  u.cfg.night=dark;u.cfg.distance=14;u.newer=dark?label(parse("3.0.1",5)):L"";
  u.tick(.02f);V point=middle(u.box(CheckUpdate));u.press(point,1,false);u.release(point,1);
  Paint g;Surface surf;surf.create(g,720,634);g.begin();u.render(g);check(g.end());
  snap(dark?L"../checks/update-ready.png":L"../checks/update-idle.png",surf);
 }
 require(clicked==2,"update entry unreachable");
 u.newer.clear();u.confirmLatest(20.);
 require(u.updateLabel(20.)==L"已是最新版本"&&u.updateLabel(22.59)==L"已是最新版本","latest confirmation missing");
 require(u.updateLabel(22.61)==L"检查并更新","latest confirmation did not reset");
 u.confirmLatest(22.3);require(u.latestVisible(23.),"repeat check did not restart confirmation");
 u.checking=true;require(u.updateLabel(23.)==L"检查中…","confirmation hid recheck");
 u.checking=false;u.newer=L"3.0.1";require(u.updateLabel(23.)==L"一键更新 3.0.1","confirmation hid newer release");
 u.newer.clear();
 for(bool dark:{false,true}){
  u.cfg.night=dark;u.confirmLatest(seconds()-.4);
  Paint frame;Surface sample;sample.create(frame,720,634);frame.begin();u.render(frame);check(frame.end());
  snap(dark?L"../checks/latest-dark.png":L"../checks/latest-light.png",sample);
 }
 u.checking=true;u.download=64;u.newer=L"3.0.1";
 require(u.updateLabel()==L"下载中 64%","download label");
 Paint progress;Surface sample;sample.create(progress,720,634);progress.begin();u.render(progress);check(progress.end());
 snap(L"../checks/update-progress.png",sample);
 u.download=100;require(u.updateLabel()==L"校验中…","verify label");
 Studio guide;guide.cfg.distance=12;guide.active=guide.login=true;guide.tick(.02f);
 Paint g;Surface panel;panel.create(g,1440,1268);g.begin(2);guide.render(g);check(g.end());
 snap(L"../checks/windows-guide.png",panel);
 printf("version parser and both update controls passed\n");
}
}
