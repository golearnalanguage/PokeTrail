#pragma once
#include <io.h>
#include <fcntl.h>
// Development-only proof strip. Each pass uses just one pack, the exact
// cursor renderer and a deterministic sequence of virtual input reports.
static void demoFrames(int index){
 const int id=Count+index;
 demand(optional(id),"expected add-on index 0...5");
 library.active=readSample(id);
 constexpr int w=424,h=326,frames=30*60;
 constexpr float dt=1.f/60;
 auto pet=makePet(id,103,35);
 const V center={212,182},home={154,212};
 // Follow a real high-speed desktop stroke with the camera. A
 // 424-pixel panel alone cannot reach the belly-slide threshold.
 constexpr float distance=1320;
 pet.screen=rect(-440,-380,2940,1100);pet.reset(home+V{distance,0});
 Paint g;Surface s;s.create(g,w,h);
 auto color=themes[id];
 if(_setmode(_fileno(stdout),_O_BINARY)==-1)throw std::runtime_error("frame pipe");
 auto loopPosition=[&](float time){return Studio::demoPoint(time,center,pet.currentSize);};
 V caught{};bool sawFall=false;
 float maxSprint=0;
 for(int j=0;j<frames;j++){
  const wchar_t* phase=L"待机";
  V at=home;float camera=0;
  if(j<258){
   float u=smooth(26,92,float(j)),v=smooth(95,167,float(j)),r=smooth(170,221,float(j));
   camera=distance*(1-v);
   at.x+=123*u-187*v+64*r+camera;
   at.y-=58*sin(pi*u)+46*sin(pi*v)-13*sin(pi*r);
   if(j>=32)phase=j>=95&&j<177?L"快跑与转向":L"跟随";
  }else if(j<320){
   phase=L"单击";if(j==267)pet.event(Event::Down);if(j==272)pet.event(Event::Up);
  }else if(j<406){
   phase=L"双击";if(j==323||j==332)pet.event(Event::Down);if(j==327||j==336)pet.event(Event::Up);
  }else if(j<492){
   phase=L"右键";if(j==412)pet.event(Event::Right);if(j==418)pet.event(Event::RightUp);
  }else if(j<557){
   phase=L"中键";if(j==495)pet.event(Event::Middle);if(j==501)pet.event(Event::MiddleUp);
  }else if(j<840){
   phase=j<611?L"长按":j<764?L"拖动":L"松手回位";
   if(j==566)pet.event(Event::Down);
   float a=smooth(612,666,float(j)),b=smooth(657,736,float(j)),c=smooth(723,764,float(j));
   at.x+=136*a-177*b+41*c;at.y-=55*sin(a*pi)+82*sin(b*pi)-28*sin(c*pi);
   if(j==764)pet.event(Event::Up);
  }else if(j<995){
   phase=L"连续滚轮";
   if(j%4==1&&j<948)pet.event(Event::Wheel,j<902?1.f:-1.f);
  }else if(j<1095)phase=L"等待";
  else if(j<1182){
   phase=j<1138?L"文本":L"调整大小";
   at.x+=73*sq(sin((j-1095)*pi/87.f));
  }else if(j<1608){
   phase=L"转晕彩蛋";
   at=mix(home,loopPosition((j-1205)*dt),smooth(1182,1203,float(j)));
   if(sawFall)at=caught;
   if(j>1476)at=mix(at,home,smooth(1477,1547,float(j)));
  }else{
   phase=j<1726?L"打盹":L"醒来";
   if(j==1608)for(int k=0;k<674;k++)pet.advance(home,dt);
   if(j>=1726)at.x+=65*sq(sin(pi*sat((j-1726)/69.f)));
  }
  Pin edge=j<1095||j>=1182?Pin::Dot:j<1138?Pin::Beam:Pin::Horizontal;
  pet.advance(at,dt,false,false,j>=995&&j<1095,edge==Pin::Beam,edge);
  if(j<191)maxSprint=max(maxSprint,pet.sprint.x);
  if(!sawFall&&pet.dizzy.active()){sawFall=true;caught=at;}
  checkPose(pet);
  g.begin();g.clear(0xfcfcfd,1);
  g.fill(rect(8,8,w-16,h-16),blend(White,color.paper,.81f),1,28);
  wchar_t num[22];swprintf_s(num,L"No. %04d",color.dex);
  float width=g.text(color.cn,{31,40},23,0x25272b,1,Paint::Title);
  g.text(num,{44+width,42},14,color.ink,.84f,Paint::Number);
  float len=g.text(phase,{0,0},15,color.ink,1,Paint::Medium,0,0,false);
  g.fill(rect(w-55-len,24,len+28,31),White,.72f,16);
  g.text(phase,{w-41-len,39},15,color.ink,1,Paint::Medium);
  auto tx=g.transform();
  // Frame follow-through, including tails, without constraining the
  // actual cursor or changing the pet's velocity or jump height.
  const float lead=102*smooth(89,120,float(j))*(1-smooth(121,173,float(j)));
  const float rise=32*(smooth(291,330,float(j))*(1-smooth(366,399,float(j)))+
                        smooth(467,494,float(j))*(1-smooth(528,561,float(j))));
  g.rt->SetTransform(Matrix3x2F::Translation(-camera-lead,rise));
  pet.paint(g);g.rt->SetTransform(tx);check(g.end());
  if(fwrite(s.bits,4,w*h,stdout)!=w*h)throw std::runtime_error("frame write");
 }
 demand(sawFall,"no spin in preview");
 demand(maxSprint>.72f,"did not show sprint in preview");
}
