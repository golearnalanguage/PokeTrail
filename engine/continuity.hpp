#pragma once
// Run with bin/test.exe continuity. All input, DPI and display timings are
// synthetic. No part of these tests changes the user's desktop cursor.
namespace trail {
inline void clickOrGripQA(){
 int cases=0;float tapShift=0,handGap=0,soleError=0;
 for(int id=0;id<Count;id++)for(int hz:{30,60,90,120,144,165,240})
 for(int gap:{0,MaxDistance})for(int size:{32,51,112}){
  Pet p;p.cfg.theme=id;p.cfg.size=size;p.cfg.distance=gap;p.cfg.power=0;
  float dt=1.f/hz;V c{580,490};p.reset(c);
  auto hold=[&](float time){for(int j=0;j<round(hz*time);++j)p.advance(c,dt);};
  V home=p.path.offset();p.event(Event::Down);
  hold(.10f);
  require(p.down&&!p.holding&&!p.dragging&&p.anim.type==Act::None&&p.sparks.empty()&&p.reach()==0,"button down emitted a short tap");
  tapShift=max(tapShift,(p.path.offset()-home).len()*size);
  p.event(Event::Up);
  require(!p.down&&p.anim.type==Act::Press&&p.sparks.size()==1,"tap missing on button up");
  hold(.09f);p.event(Event::Down);hold(.069f);p.event(Event::Up);
  require(p.anim.type==Act::Happy&&p.sparks.size()==2,"double tap was not preserved");
  hold(.92f);p.event(Event::Down);
  float maxLift[2]={};
  for(int k=0;k<hz;k++){
   p.advance(c,dt);
   require(p.anim.type!=Act::Press&&p.anim.type!=Act::Happy&&p.sparks.empty()&&p.clickAge>.8f,"hold fired click");
   for(int j=0;j<2;j++)maxLift[j]=max(maxLift[j],p.view.detail.toe[j].z);
  }
  require(p.holding&&!p.dragging&&p.hang>.99f&&p.spacing.x<.003f,"incomplete stationary grip");
  if(gap==MaxDistance&&id<=Ember)
   require(min(maxLift[0],maxLift[1])>.015f,"approach without steps");
  if(id==Ember){
   auto& m=model(id);auto& v=p.view;Mat b[maxBones];m.skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   float z[2]={1,1},d[2]={500,500};
   for(const auto& a:m.vertices){
    int j=a.bone[0];Vec w{};
    for(int n=0;n<4&&a.w[n];n++)w+=b[a.bone[n]].point(a.pos)*a.w[n];
    if(j==39||j==40||j==43||j==44)z[j>=43]=min(z[j>=43],w.z);
    if((j>=17&&j<=24)||(j>=28&&j<=35))d[j>=28]=min(d[j>=28],(projected(w,p)-c).len());
   }
   soleError=max(soleError,max(abs(z[0]),abs(z[1]))*size/themes[id].unit);
   handGap=max(handGap,max(d[0],d[1]));
  }
  V a=p.anchor;p.event(Event::Up);
  require((p.anchor-a).len()<.1f&&p.anim.type==Act::Drop,"release displaced the body");
  hold(2.35f);
  require((p.path.offset()-home).len()*size<.15f,"did not walk back to original spacing");
  p.eventAt(Event::Down,0,c);p.eventAt(Event::Up,0,c+V{8,0});
  require(p.sparks.empty()&&p.anim.type!=Act::Press,"same frame drag counted as a tap");
  p.event(Event::Down);p.advance(c+V{9,0},dt);
  require(p.holding&&p.dragging&&p.anim.type!=Act::Press&&p.sparks.empty(),"fast drag played the tap pose");
  cases++;
 }
 printf("press %d cases, pending movement %.4f px, foot deviation %.3f px, finger gap %.3f px\n",cases,tapShift,soleError,handGap);
 require(tapShift<.015f&&soleError<.62f&&handGap<5.f,"contact test failed");
}
inline void dizzyTravelQA(){
 int cases=0;float drift=0,worst=0;int splits=0;
 for(int id=0;id<Count;id++)for(int hz:{30,60,144,240})for(int gap:{0,MaxDistance})for(int distance:{112,895,3240}){
  float dt=1.f/hz;Pet p;p.cfg.theme=id;p.cfg.size=51;p.cfg.distance=gap;
  p.dizzy.turns.dice=0x6d2b79f5;
  V home{500,480},remote=home+V{.81f,-.46f}*float(distance);
  auto path=[&](float t){return home+dir(tau*t/.394f)*34;};
  p.reset(path(0));V ground{},start{},last{};bool hit=false,split=false;int n=0;
  for(int j=1;j<=int(8*hz);j++){
   V q=hit?mix(start,remote,smooth(.0f,.165f,(n+1)*dt)):path(dt*j);
   p.advance(q,dt);
   require((p.tip-q).len2()==0,"live marker delayed during recovery");
   V foot=p.anchor-V{0,p.view.floorZ*p.view.zoom*cos(p.view.pitch)*p.drawSize()/themes[id].unit};
   if(!hit&&p.dizzy.active()&&p.dizzy.age>=.695f){
    hit=true;ground=foot;start=q;last=p.anchor;
   }
   if(!hit)continue;
   if(n*dt<.74f){
    require(p.dizzy.active()&&p.dizzy.down>.95f&&p.dizzy.exit==0,"moving pointer woke the pet");
    drift=max(drift,(foot-ground).len());
   }
   float speed=(p.anchor-last).len()/dt;
   worst=max(worst,speed/max(340.f,float(distance)));
   split=Region::apart(p,split);
   if(split){
    Region a,b=Region::contact(p.tip,1.5f);
    a.update(p,1.5f,dt*j,true);
    require(a.w<=576&&a.h<=576&&b.w<=66&&b.h<=66,"allocated full screen for two objects");
    splits++;
   }
   ++n;last=p.anchor;
  }
  require(hit&&!p.dizzy.separated&&!split&&(p.path.offset()-Pursuit::home(id,p.aim)-Pursuit::restingRay(id,p.aim)*(gap/51.f)).len()<.014f,"recovery failed to return to the pointer");
  cases++;
 }
 printf("recovery %d routes, %.3f px floor drift, max %.2f/s, %d separate frames\n",cases,drift,worst,splits);
 require(drift<.6f&&worst<6.1f&&splits>0,"fall or chase discontinuity");
}
inline void flameQA(){
 for(int hz:{30,60,144,240})for(int gap:{0,MaxDistance}){
  V c{500,400};float dt=1.f/hz;
  for(int kind=0;kind<5;kind++){
   Pet p;p.cfg.theme=Ember;p.cfg.distance=gap;p.cfg.effects=kind!=1;p.reset(c);
   bool lit=false;float jaw=0;
   for(int j=1;j<=hz*11;j++){
    float t=dt*j;
    if(kind==4&&t>4.5f)c.x+=dt*430;
    p.advance(c,dt,false,kind==2,kind==3,kind==2);
    lit|=p.breath.active();jaw=max(jaw,p.view.detail.jaw);
    if(kind==4&&t>4.67f)require(!p.breath.active(),"flame dragged along after input");
   }
   bool allowed=kind==0||kind==4;
   require(lit==allowed&&(jaw>.23f)==allowed,"missing flame or interrupted another gesture");
   if(kind==0)require(p.nap>0,"fire displaced automatic nap");
  }
 }
 printf("idle flame on 40 timelines, including text, waiting, cancellation and sleep\n");
}
// Replay a press that goes straight into a drag, a hold that starts
// moving during the first step, vertical strokes and a quick reversal.
// Measure the real displayed anchor, not just the chase spring.
inline void wideDragQA(){
 int cases=0,fewest=100;
 float shift=0,drift=0;
 constexpr V strokes[]={{-1,.27f},{1,.19f},{-.125f,-1},{0,1},{-.8f,.6f},{-1,.27f}};
 for(int id=0;id<Count;id++)for(int hz:{30,60,144,240})for(int size:{32,50,112})
 for(int strength:{0,100})for(int k=0;k<6;k++){
  Pet p;p.cfg.theme=id;p.cfg.distance=MaxDistance;p.cfg.size=size;p.cfg.power=strength;
  V origin{860,580};p.reset(origin);V home=p.path.offset();
  float dt=1.f/hz,pace=0,leg[2]={};p.event(Event::Down);
  V cursor;
  for(int j=1;j<=hz;++j){
   float t=j*dt;
   cursor=origin+strokes[k]*(375.f*(k==4?max(0.f,t-.238f):t));
   if(k==5)cursor+=V{285,-48}*smooth(.36f,.635f,t);
   p.advance(cursor,dt);
   require((p.tip-cursor).len2()==0&&p.anim.type!=Act::Press&&p.sparks.empty(),"drag held back the dot or played a tap");
   if(t<.083f)require(p.hang<.06f,"skipped the approach");
   if(p.hang<.45f)pace=max(pace,p.pace);
   if(t>.64f){
    require(p.holding&&p.dragging&&p.hang>.98f&&(p.anchor-cursor).len()<.91f*size,"missed moving grip");
    for(int l=0;l<2;l++){
     const auto& a=p.view.detail;
     if(id==Pika)require(a.toe[l].len()<.001f&&abs(a.flex[l])<.001f,"Pika pedalled while holding");
     leg[l]=max(leg[l],a.toe[l].z);
    }
   }
  }
  if(id<=Ember)require(pace>.28f,"skipped running approach");
  if(id>=Turtle&&id<=Ember)require(min(leg[0],leg[1])>.034f,"dragged on motionless legs");
  V last=p.anchor;p.event(Event::Up);
  shift=max(shift,(p.anchor-last).len());
  int steps=0;bool air[2]={},walked=false;
  for(int j=1;j<=hz*3;++j){
   float t=j*dt;
   // A final sensor sample must not cancel the transfer to the first foot.
   V dot=cursor+V{-.55f,.25f}*smooth(0,.04f,t);p.advance(dot,dt);
   if(t<.18f)require(!p.path.movingHome&&(p.anchor-last).len()<.31f*size,"slid past release");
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
  require(walked&&!p.path.movingHome,"missing return walk");
  if(id<=Ember)fewest=min(fewest,steps);
  ++cases;
 }
 printf("drag %d strokes, release jump %.3f px, min %d footfalls, rest error %.3f px\n",cases,shift,fewest,drift);
 require(shift<.05f&&fewest>=3&&drift<.16f,"grip release did not return on foot");
}
inline void fireStrokeQA(){
 float advance=1,plant=0;
 for(int hz:{30,60,144,240})for(int gap:{0,MaxDistance})for(int size:{32,50,112})for(int side:{-1,1}){
  Pet p;p.cfg.theme=Ember;p.cfg.size=size;p.cfg.distance=gap;p.cfg.effects=1;
  p.screen=rect(0,0,1600,950);V c{side>0?780.f:1600.f-size*.9f,519};p.reset(c);
  float dt=1.f/hz,first=0,reach=0;V lip{},sole{};bool lit=false;
  for(int j=0;j<hz*6;j++){
   p.advance(c,dt);
   const auto& fire=p.breath;
   if(!fire.active())continue;
   if(fire.age>.70f)break;
   const auto& v=p.view;Mat b[maxBones];
   model(Ember).skin(p.rig.pose,b,v.headYaw,v.tailYaw,v.tailLift,v.detail);
   V mouth=projected(mix(b[6].point({0,.403378f,.177700f}),b[7].point({0,.379471f,.148629f}),.35f),p);
   V foot=projected(b[39].point({.083f,0,.081f}),p);
   if(fire.age<.27f){lip=mouth;sole=foot;continue;}
   plant=max(plant,(foot-sole).len()/size);
   if(fire.age<FireBreath::ignition)continue;
   float forward=(lip.x-mouth.x)*side/size;
   if(!lit){
    require(v.detail.jaw>.15f&&forward>.055f,"fire before opening mouth or leaning forward");
    first=forward;lit=true;
   }
   reach=max(reach,forward);
  }
  require(lit&&reach>first+.004f,"fire missed forward stroke");
  advance=min(advance,reach);
 }
 printf("fire 48 strokes, snout travel %.3f, foot drift %.4f body lengths\n",advance,plant);
 require(advance>.13f&&plant<.012f,"head thrust moved feet or became a nod");
}
// Sample the skinned mesh too. Counting gait phases alone misses a knee
// flipping at the top of a stride or a planted foot skating up the screen.
inline void movingGripQA(){
 constexpr int legs[][2]={{47,51},{29,33},{52,57},{39,43}};
 constexpr V direction[]={{-1,.25f},{.95f,-.31f},{.07f,1.f},{-.12f,-1}};
 int n=0;float jerk=0,contact=0,distance=0;
 for(int id=0;id<Count;id++)for(int lag:{0,29,40})for(auto dir:direction){
  Pet p;p.cfg.theme=id;p.cfg.distance=MaxDistance;p.cfg.size=50;p.cfg.power=0;
  V center{780,520};p.reset(center);p.event(Event::Down);
  Pulse pulse;V feet[2]={},last=p.anchor;
  int up=lag?62:130;
  for(int j=1;j<up+240;j++){
   float u=smooth(0,.67f,(min(j,up)-lag)/120.f);
   p.advance(center+dir*(210.f*u),1.f/120);
   if(j==up)p.event(Event::Up);
   pulse.add(p,j/120.f+.065f);
   if(p.path.movingHome&&id<=Ember){
    float still=100;
    for(int k=0;k<2;k++){
     V foot=surfaceCenter(p,legs[id][k]);
     still=min(still,(foot-feet[k]).len());
     feet[k]=foot;
    }
    if(p.path.progress()>.075f&&p.path.progress()<.98f){
     contact+=still;distance+=(p.anchor-last).len();
    }
   }
   last=p.anchor;
  }
  jerk=max(jerk,pulse.ddd.peak);n++;
 }
 printf("moving grip %d transfers, peak jerk %.3f, support drift %.3f\n",n,jerk,contact/max(1.f,distance));
 require(jerk<2.15f&&distance>1000&&contact/distance<.39f,"grip, leg or camera discontinuity");
}
// At maximum spacing the space needed above the pointer grows as the grip opens.
// When it no longer fits, walk to the lower side without a second slide.
inline void edgeReleaseQA(){
 int n=0;float drift=0,rate=0;
 for(int id=0;id<=Ember;id++)for(int hz:{30,60,144})for(float y:{0.f,68.f,75.f,83.f}){
  Pet p;p.cfg.theme=id;p.cfg.size=50;p.cfg.distance=MaxDistance;p.cfg.power=0;
  p.screen=rect(0,0,1600,950);V root{828,489},end{767,y};p.reset(root);p.event(Event::Down);
  float dt=1.f/hz;
  for(int j=1;j<=hz;j++)p.advance(mix(root,end,smooth(.01f,.89f,j*dt)),dt);
  V last=p.anchor,at{};p.event(Event::Up);bool walking=false,arrived=false;
  for(int j=1;j<=hz*3;j++){
   p.advance(end,dt);
   rate=max(rate,(p.anchor-last).len()/(50*dt));last=p.anchor;
   if(p.path.movingHome)walking=true;
   else if(walking){
    if(!arrived){arrived=true;at=p.anchor;}
    drift=max(drift,(p.anchor-at).len());
   }
  }
  require(arrived,"no walk after releasing at top edge");++n;
 }
 printf("edge release %d returns, max speed %.2f/s, late drift %.3f px\n",n,rate,drift);
 require(drift<.75f&&rate<3.f,"edge margin pushed the pet after release");
}
// Only the legs should be re-targeted when Squirtle catches up. Compare
// the two shoulder frames to the authored open-arm push in the same pose.
inline void turtlePushQA(){
 constexpr V motions[]={{0,0},{-1,.24f},{1,.15f},{0,1},{0,-1}};
 float error=0;
 auto& m=model(Turtle);
 for(auto dir:motions){
  Pet p;p.cfg.theme=Turtle;p.cfg.size=50;p.cfg.distance=MaxDistance;p.cfg.power=0;
  V c{730,580};p.reset(c);p.event(Event::Down);
  for(int j=1;j<=120;j++)p.advance(c+dir*(2.5f*j),1.f/120);
  auto& v=p.view;Mat skinned[maxBones],world[maxBones];
  m.skin(p.rig.pose,skinned,v.headYaw,v.tailYaw,v.tailLift,v.detail);
  for(int i=0;i<=21;i++){
   int parent=m.bones[i].parent;
   Mat local=Mat::local(p.rig.pose[i]);
   world[i]=parent<0?local:world[parent]*local;
   if(i!=15&&i!=21)continue;
   Mat expected=world[i]*m.bones[i].inv;
   for(int r=0;r<3;r++)for(int k=0;k<4;k++)error=max(error,abs(expected.a[r][k]-skinned[i].a[r][k]));
  }
  if(!dir.len2())require((p.anchor-p.tip).len()>34.f,"resting push folded over the dot");
 }
 printf("turtle push 5 bearings, shoulder matrix error %.5f\n",error);
 require(error<.012f,"changed original open-arm push");
}
// Compare two paints of one solved frame so that the mouth, tail flame,
// cursor and lighting are identical. Only the breath may change pixels.
inline void breathPixelsQA(){
 Paint g;Surface s;s.create(g,420,360);
 auto pixels=[&](Pet& p){
  vector<C> off;
  p.sparks.clear();
  for(bool effects:{false,true}){
   p.cfg.effects=effects;
   g.begin();g.clear(0xf7f7f7,1);p.paint(g,false,2);check(g.end());
   auto src=reinterpret_cast<const C*>(s.bits);
   if(!effects)off.assign(src,src+s.w*s.h);
   else{
    int count=0;
    for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){
     int i=y*s.w+x;if(off[i]==src[i])continue;
     require((V{float(x),float(y)}-p.tip).len()>3,"covered the click point");
     ++count;
    }
    return count;
   }
  }
  return 0;
 };
 int n=0;
 for(int size:{32,50,112})for(int gap:{0,MaxDistance}){
  Pet p;p.cfg.theme=Ember;p.cfg.size=size;p.cfg.distance=gap;p.cfg.effects=true;
  V c{134,219};p.reset(c);
  require(!p.breath.active(),"fire on startup");
  p.event(Event::Right);
  for(int j=1;j<=60;j++){
   if(j==8)p.event(Event::RightUp);
   p.advance(c,1.f/120);
   if(j==8||j==60)require(!pixels(p),"puff while mouth closed");
   if(j==22||j==30)require(pixels(p)>12,"no fire on the arms-out pose");
  }
  bool first=false,last=false;
  for(int i=0;i<720;i++){
   p.advance(c,1.f/120);if(!p.breath.active())continue;
   if(!first&&p.breath.age>=.70f)first=pixels(p)>5;
   if(p.breath.age>=1.80f){last=pixels(p)>5;break;}
  }
  require(first&&last,"idle breath did not linger over the dot");
  for(int i=0;i<22;i++)p.advance(c+V{.91f*i,0},1.f/120);
  require(!p.breath.active()&&!pixels(p),"lingering heat on cursor move");n++;
 }
 printf("breath %d sizes/gaps, short puff, sustained jet, clean interruption\n",n);
}
inline void fishFlopQA(){
 float high=0,low=1,small=0,drift=0;
 for(int hz:{30,60,144,240})for(int size:{32,50,112})for(int gap:{0,MaxDistance})for(bool right:{false,true}){
  Pet p;p.cfg.theme=Karp;p.cfg.size=size;p.cfg.distance=gap;p.cfg.effects=false;
  V c{730,560};p.reset(c);float dt=1.f/hz;
  for(int i=0;i<hz;i++)p.advance(c,dt);
  V rest=p.anchor;float peak=0,tail=0,fin=0;
  p.event(right?Event::Right:Event::Down);
  for(int i=0;i<hz;i++){
   if(i==2)p.event(right?Event::RightUp:Event::Up);
   p.advance(c,dt);
   peak=max(peak,(p.fishFloor-p.anchor.y)/size);
   tail=max(tail,p.view.detail.slap);fin=max(fin,p.view.detail.fin);
   if(right)drift=max(drift,abs(p.fishFloor-rest.y)/size);
   require((p.tip-c).len2()==0,"moving the marker during a flop");
  }
  require((p.anchor-rest).len()<.16f,"fish failed to land");
  if(right){
   high=max(high,peak);low=min(low,peak);
   require(fin>.48f&&tail>.92f,"fish rose without kicking");
  }else{
   small=max(small,peak);
   require(peak>.042f&&peak<.067f&&tail>1.02f&&tail<1.27f,"left slap strength");
  }
 }
 printf("fish 48 actions, left %.3f, right %.3f to %.3f body lengths, ground drift %.5f\n",small,low,high,drift);
 require(low>.27f&&high<.33f&&drift<.012f,"wrong flop height or moving shadow");
}
inline void continuityQA(){
 clickOrGripQA();turtlePushQA();wideDragQA();movingGripQA();edgeReleaseQA();
 dizzyTravelQA();flameQA();fireStrokeQA();breathPixelsQA();fishFlopQA();
}
}
