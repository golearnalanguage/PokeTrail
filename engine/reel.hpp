#pragma once
#include "studio.hpp"
#include "check.hpp"
#include <fcntl.h>
#include <io.h>
namespace trail {
constexpr float rate=120.f;
struct Cue {float at;const wchar_t* title;int icon;};
inline V example(float t){
 V p{66,157};
 auto run=[&](float a,float b,V end,float bend){
  if(t<a)return;float x=smooth(a,b,t);
  p=mix(p,end,x);p.y+=sin(pi*x)*bend;
 };
 run(.15f,.735f,{245,148},-13.f);
 run(1.594f,2.028f,{58,166},7);
 run(3.04f,3.81f,{237,132},-9);
 run(4.845f,5.481f,{66,157},-15);
 run(5.90f,7.19f,{222,149},-3);
 run(8.915f,9.15f,{155,155},0);
 if(t>=9.15f&&t<9.70f)p.x+=68.f*sin((t-9.15f)*tau*(3.f/.55f));
 run(9.76f,10.28f,{69,151},-4);
 run(15.94f,16.615f,{242,141},-15);
 run(16.92f,17.55f,{66,157},-9);
 return p;
}
inline void simulate(Pet& m,int index,float hz){
 float t=index/hz;V p=example(t);
 if(!index){m.reset(p);return;}
 // Two explicitly captioned cuts skip inactive waiting. All motion and input
 // response after them run on the same clock and code as the desktop overlay.
 int k=int(round(t*rate)),before=int(round((index-1)*rate/hz));
 if(k==1308){m.idle=3.685f;m.sinceGlance=8;}
 if(k==1554)m.idle=10.43f;
 m.advance(p,1.f/hz);
 for(int q=before+1;q<=k;++q)switch(q){
  case 118:case 258:case 281:case 352:m.event(Event::Down);break;
  case 128:case 266:case 289:case 456:m.event(Event::Up);break;
  case 490:m.event(Event::Wheel,-1);break;
  case 886:m.event(Event::Right);break;
  case 899:m.event(Event::RightUp);break;
  case 985:m.event(Event::Middle);break;
  case 998:m.event(Event::MiddleUp);break;
 }
}
inline void cueIcon(Paint& g,int icon,V center,C bg,C fg){
 if(!icon){arrowGlyph(g,center,fg,1.55f);return;}
 if(icon==4){
  g.circle(center,12,fg,1,2.1f);g.path({center+V{0,-7},center,center+V{5,3}},fg,1,2.2f);return;
 }
 g.frame(around(center,10,14),fg,1,2.f,10);
 g.line(center-V{10,1},center+V{10,-1},fg,1,2);
 g.line(center+V{0,-13},center+V{0,-1},fg,1,2);
 if(icon==1||icon==2)g.dot(center+V{icon==1?-4.4f:4.4f,-6.6f},3.45f,0xffd323);
 if(icon==3){g.fill(around(center-V{0,7},2.6f,5.9f),bg,1,2.6f);g.fill(around(center-V{0,7},2,4.2f),0xffce20,1,2);}
}

// Interaction reel. Timelines below contain pointer input only; both
// exports exercise the production solver, gestures and renderer directly.
constexpr Cue acts[]={
 {0,L"跟着圆点跑",0},{.78f,L"收步",4},{1.45f,L"迈步让到右边",4},
 {2.60f,L"单击",1},{3.48f,L"双击",1},{4.52f,L"轻拨滚轮",3},
 {5.57f,L"连续滚动",3},{6.91f,L"反向滚动",3},{8.11f,L"松开滚轮",3}
};
constexpr Cue runCues[]={
 {0,L"加速奔跑",0},{1.21f,L"停步",4},{1.89f,L"转身让开",4},
 {3.17f,L"按住左键",1},{3.50f,L"按住转向",1},{5.86f,L"松手",0},
 {6.42f,L"进入文本区",5},{7.21f,L"文本选择",5},{8.06f,L"移出文本区",0}
};
constexpr Cue more[]={
 {0,L"耳朵和尾巴",4},{2.56f,L"按住拖动",1},{4.83f,L"松手",0},
 {5.51f,L"快速绕 3 到 5 圈",0},{7.85f,L"晕乎乎地打转",0},{8.86f,L"晕乎乎地打转",4},{9.62f,L"转晕了",4},{11.12f,L"慢慢起身",4},{11.66f,L"恢复跟随",0}
};
inline V orbitPoint(float t,float begin,float duration,float centerY,float radius){
 float a=pi+5*tau*sat((t-begin)/duration);
 return V{150,centerY}+dir(a)*radius;
}
inline V reelPath(float t,int scene,bool small){
 V p=small?V{105,153}:scene==0?V{64,150}:scene==1?V{122,211}:V{109,136};
 auto go=[&](float a,float b,V end,float bow=0.f){
  if(t<=a)return;
  float f=smooth(a,b,t);p=mix(p,end,f);p.y+=bow*sin(pi*f);
 };
 if(small){
  go(.14f,.746f,{173,153},-11);
  go(2.69f,3.378f,{105,153},6);
  if(t>=4.36f)p=orbitPoint(t,4.36f,2.34f,153,45);
 }else if(scene==0){
  go(.136f,.770f,{169,150},-13);
  go(4.62f,5.36f,{112,150},4);
 }else if(scene==1){
  go(.131f,1.19f,{548,191},-46);
  if(t>3.39f){
   float f=sat((t-3.39f)/2.36f),a=tau*f-.65f*sin(tau*f);
   p={384+164*cos(a),191-87*sin(a)};
  }
  go(6.41f,6.91f,{503,279});
  go(7.18f,7.95f,{348,279});
  go(8.053f,8.59f,{220,193},-8);
 }else{
  if(t>2.75f){
   float f=sat((t-2.75f)/1.97f),a=tau*f-.618f*sin(tau*f);
   p={163-54*cos(a),136-34*sin(a)};
  }
  if(t>=5.51f)p=orbitPoint(t,5.51f,2.34f,136,41);
  go(11.704f,12.20f,{187,154},-19);
 }
 return p;
}
constexpr int loopFrames=594;
constexpr float loopRate=50.f;
struct Trim {float gait=0,fly=0,time=0;};
inline void reelStep(Pet& m,int n,float hz,int scene,bool small,Trim phase={}){
 float t=n/hz,dt=1.f/hz;
 auto p=reelPath(t,scene,small);
 if(!n){
  m.reset(p);m.sinceGlance=0;
  // Match the quiet variant at both ends. A skill cannot start midway
  // through this pre-recorded loop's final dizzy recovery.
  if(small)m.gestures.visit=1;
  // This looping recording replays the same five-lap example. Match
  // the leading breathing pose to the time left after the last input.
  m.dizzy.turns.dice=0x51f15e;
  // At the cut the pet has just recovered from the spin. Start that
  // rest on cooldown as well, so no idle flame straddles the seam.
  if(small&&m.id==Ember)m.breath.cooldown=9.f;
  int warm=int(round((small?loopFrames/loopRate-6.70f:.56f)*hz));
  for(int i=0;i<warm;i++)m.advance(p,dt);
  return;
 }
 if(small){
  // Match only the background breathing and tail cycles through the
  // covered part of the roll. The motion solver, inputs and ballistics
  // stay on the real simulation clock throughout both captures.
  // The last pause uses the same leading ear and paw as the first.
  // Choose its idle variation while the pet is fully tucked.
  if(n==int(hz*3)){m.life.turn=6;m.life.side=1;m.gestures.visit=1;}
  float w=smooth(2.81f,3.41f,t)-smooth(2.81f,3.41f,t-dt);
  m.time+=phase.time*w;
  if(m.id==Mew)m.fly=cycle(m.fly+phase.fly*w);
  if(m.id==Karp)m.gait=cycle(m.gait+phase.gait*w);
 }
 bool text=scene==1&&contains(rect(137,250,494,58),p)&&t>6.32f;
 m.advance(p,dt,false,text,false,text);
 int now=int(round(t*120)),last=int(round((n-1)*120.f/hz));
 for(int k=last+1;k<=now;k++){
  if(small){
   if(k==320||k==337||k==353)m.event(Event::Wheel,-1);
  }else if(scene==0){
   if(k==320||k==424||k==445)m.event(Event::Down);
   if(k==330||k==434||k==455)m.event(Event::Up);
   if(k==550)m.event(Event::Wheel,-1);
   if(k>=675&&k<957&&(k-675)%14==0)m.event(Event::Wheel,k<830?1.f:-1.f);
  }else if(scene==1){
   if(k==388)m.event(Event::Down);
   if(k==703)m.event(Event::Up);
  }else{
   if(k==312)m.event(Event::Down);
   if(k==581)m.event(Event::Up);
  }
 }
}
inline Trim alignLoop(const Pet& source,float hz){
 Pet m;m.cfg=source.cfg;m.screen=source.screen;
 reelStep(m,0,hz,0,true);
 float start=m.time,gait=m.gait,fly=m.fly;
 for(int i=1;i<=loopFrames*2;i++)reelStep(m,i,hz,0,true);
 auto phase=[](float t){return round(t)-t;};
 float duration=model(m.id).clip(0).duration;
 return {phase(m.gait-gait),phase(m.fly-fly),duration*phase((m.time-start)/duration)};
}
inline void media(bool smallLoop,bool inspect,bool audit=false){
 const int width=smallLoop?932:1600,height=smallLoop?524:900;
 const int frames=smallLoop?loopFrames:1818;
 const float hz=smallLoop?2*loopRate:120.f;
 const int pad=smallLoop?8:32,gap=smallLoop?8:18,top=smallLoop?8:112;
 const int cellW=smallLoop?300:500,cellH=smallLoop?250:370;
 C base=smallLoop?0xffffff:0xf9f9fa;
 if(!inspect&&!audit)_setmode(_fileno(stdout),_O_BINARY);
 Paint g;Surface s;s.create(g,width,height);
 array<Pet,Count> team;
 Trim offsets[Count]{};bool seen[Count]{};
 int n=0,overlaps=0,clip=0,wrong=0;
 for(int frame=0;frame<frames;frame++){
  int scene=smallLoop?0:min(2,frame/540);
  bool single=scene==1;
  int origin=scene*540,step=(frame-origin)*2;
  float t=step/hz;
  float scale=smallLoop?1.f:single?2.f:cellW/300.f;
  int count=single?1:Count;
  float w=single?768.f:cellW/scale,h=single?379.f:cellH/scale;
  if(frame==origin){
   n=0;
   for(int i=0;i<count;i++){
    auto& m=team[i];m.cfg.theme=i;
    m.cfg.size=smallLoop?92:single?99:scene==0?85:77;
    m.screen=rect(5,single?6.f:31.f,w-10,h-(single?12.f:36.f));
    if(smallLoop)offsets[i]=alignLoop(m,hz);
   }
  }
  while(n<=step){
   for(int j=0;j<count;j++)reelStep(team[j],n,hz,scene,smallLoop,offsets[j]);
   n++;
  }
  if(inspect){
   bool sample=false;
   for(int ms:{0,330,410,510,600,790,1150,1490,1850,2070,2320,2760,3200,3620,4210,4630,4840,5110,5490,5710,5760,5970,6180,6760,7450,8040,8730,9640,10200,10700,11400,12010})
    if(frame-origin==int(ms*(smallLoop?.05f:.06f)+.5f))sample=true;
   if(!sample)continue;
  }
  g.begin();g.clear(base,1);
  if(!smallLoop){
   auto* current=scene==0?acts:scene==1?runCues:more;
   if(scene==0){for(auto& c:acts)if(t>=c.at)current=&c;}
   if(scene==1){for(auto& c:runCues)if(t>=c.at)current=&c;}
   if(scene==2){for(auto& c:more)if(t>=c.at)current=&c;}
   ball(g,{64,56},22.5f,0x242429,0xff5145,White);
   g.text(L"PokéTrail",{103,54},34,0x222328,1,Paint::Roman);
   g.line({286.5f,41},{286.5f,73},0xd8d9df,1,1.65f);
   g.text(single?L"皮卡丘":L"宝可梦 3D 指针",{313,57},24,0x747681,1,Paint::Medium);
   float label=g.text(current->title,{1556,56},24,0x27282c,1,Paint::Title,1);
   if(current->icon==5)inkShape(g,{1527-label,56},themes[0].accent,1);
   else cueIcon(g,current->icon,{1527-label,56},base,0x282a32);
  }
  int dotX[Count]{},dotY[Count]{};
  for(int i=0;i<count;i++){
   auto& m=team[i];auto& th=themes[i];
   if(m.dizzy.down>.985f)seen[i]=true;
   float x=float(pad+(i%3)*(cellW+gap)),y=float(top+(i/3)*(cellH+gap));
   g.scale=scale;g.rt->SetTransform(Matrix3x2F::Scale(scale,scale)*Matrix3x2F::Translation(x,y));
   bool night=scene==2;
   auto theme=palette(i,night);
   g.fill(rect(0,0,w,h),night?theme.paper:th.paper,1,smallLoop?17.f:single?16.f:27.f/scale);
   if(!single){
    float textScale=smallLoop?1.09f:1.66f/scale;
    g.text(th.cn,{16.f*textScale,20.f*textScale},14.f*textScale,theme.deep,.98f,Paint::Title);
    if(!smallLoop){
     wchar_t number[16];swprintf_s(number,L"No. %04d",th.dex);
     g.text(number,{w-17.f*textScale,20.f*textScale},11.3f*textScale,theme.deep,.68f,Paint::Number,1,.35f);
    }
   }else{
    float alpha=smooth(6.11f,6.44f,t)*(1-smooth(8.20f,8.57f,t));
    g.fill(rect(137,250,494,58),White,alpha*.88f,13);
    g.frame(rect(137,250,494,58),0x9b7725,alpha*.4f,1,13);
    g.text(L"Aa",{158,279},19,0x4a3921,alpha,Paint::Title);
    g.line({196,266},{196,292},0x4a3921,.24f*alpha,1);
    g.text(L"在这里输入文字",{214,279},15,0x4a3921,alpha*.66f,Paint::Sans);
    // Show the same native shape up close, using the same interpolation.
    float z=smooth(6.16f,6.48f,t)*(1-smooth(8.25f,8.57f,t));
    g.dot({91,87},47.f,0x282935,z);
    g.scale=6.f;g.rt->SetTransform(Matrix3x2F::Scale(6,6)*Matrix3x2F::Translation(x+182,y+174));
    inkShape(g,{},th.accent,m.letter.u,z);
    g.scale=scale;g.rt->SetTransform(Matrix3x2F::Scale(scale,scale)*Matrix3x2F::Translation(x,y));
   }
   g.clip(rect(0,0,w,h));
   dotX[i]=int(x+m.tip.x*scale);dotY[i]=int(y+m.tip.y*scale);
   m.paint(g);g.unclip();
   R box=m.body.at(m.placed);
   if(contains(box,m.tip)){
    int px=int((m.tip.x-box.left)*scale),py=int((m.tip.y-box.top)*scale);
    if(px>=0&&px<m.body.W&&py>=0&&py<m.body.H&&(m.body.pixels[py*m.body.W+px]>>24)>150){
     ++overlaps;
    }
   }
   auto v=m.body.outlineBox;
   if(m.placed.x+v.left<0||m.placed.y+v.top<0||m.placed.x+v.right>w||m.placed.y+v.bottom>h)clip++;
  }
  check(g.end());
  if(audit){
   for(int i=0;i<count;i++){
    int x=dotX[i],y=dotY[i];
    if(x<0||x>=width||y<0||y>=height||
       (reinterpret_cast<const C*>(s.bits)[y*s.w+x]&0xffffff)!=themes[i].accent){
     if(++wrong<=4){
      fprintf(stderr,"marker mismatch id %d frame %d at %d,%d\n",i,frame,x,y);
      snap((L"../checks/fail"+std::to_wstring(frame)+L".png").c_str(),s);
     }
    }
   }
  }else if(inspect)snap((wstring(L"../checks/")+(smallLoop?L"gif":L"film")+std::to_wstring(frame)+L".png").c_str(),s);
  else{
   size_t len=size_t(s.w)*s.h*4;
   if(fwrite(s.bits,1,len,stdout)!=len)throw std::runtime_error("Encoder disconnected");
  }
 }
 fprintf(stderr,"media frames %d | body behind marker %d | clipped outlines %d | wrong marker pixels %d\n",frames,overlaps,clip,wrong);
 if(audit)for(bool shown:seen)if(!shown)throw std::runtime_error("missed the circle gesture");
 if(audit&&(clip||wrong||(!smallLoop&&!overlaps)))throw std::runtime_error("marker/outline error or missing crossings");
}
}
