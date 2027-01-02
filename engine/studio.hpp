#pragma once
#include "draw.hpp"
#include "catalog.hpp"
#include "pages.hpp"
namespace trail {
constexpr float W=720,H=634;
enum Control{
 None,Backdrop,TitleBar,Stage,Minimize,Close,ThemeMode,
 SizeBar,StrengthBar,ToggleOutline,ToggleEffects,ToggleKeep,ToggleAutoFade,Apply,ShowDizzy,ToggleLogin,DistanceBar,CheckUpdate,PrevPage,NextPage,
 First=20,Last=First+Total-1,GetPack,RemovePack,Quick,QuickEnd=Quick+Extra-1
};
struct Palette{
 C bg,ink,gray,muted,outline,cell,track,off,accent,paper,deep;
};
inline Palette palette(int id,bool night){
 auto& t=themes[id];
 if(night)return {0x191b20,0xf6f5f7,0xb7b9c2,0x999ca6,0x383b42,0x26292f,0x393c44,0x484c54,
  t.accent,blend(0x202126,t.ink,.31f),blend(t.paper,t.accent,.32f)};
 return {0xfdfdfd,0x22242a,0x60626c,0x797e88,0xe9e9ed,0xf3f4f6,0xe7e8eb,0xc9cbd2,t.accent,blend(t.paper,t.accent,.14f),t.ink};
}
inline void ball(Paint& g,V origin,float r,C stroke,C top,C bottom,float angle=-.31f){
 auto a=dir(angle),b=a.perp();
 g.dot(origin,r,stroke);
 for(int k=0;k<2;k++){
  V points[34];
  for(int i=0;i<=32;i++){
   float f=(k?pi:0)+i*pi/32;
   points[i]=origin+(a*cos(f)+b*sin(f))*r*.794f;
  }
  g.shape(points,33,k?top:bottom,1,1,true);
 }
 g.line(origin-a*(r*.89f),origin+a*(r*.89f),stroke,1,r*.182f);
 g.dot(origin,r*.405f,stroke);
 g.dot(origin,r*.235f,White);
}
inline void arrowGlyph(Paint& g,V p,C c,float s=1){
 auto a=[&](float x,float y){return p+V{x,y}*s;};
 g.path({a(-6,-7),a(7,.9f),a(1.6f,2),a(-1.4f,7.5f),a(-6,-7)},c,1,1.65f*s,true);
}
inline void shadow(Paint& g,V p,float w,float h,C c,float a){
 for(int i=0;i<5;i++){
  float k=1-.117f*i;g.rt->FillEllipse({p,w*k,h*k},g.ink(c,a*.22f));
 }
}
struct Studio{
 Settings cfg;Pet pet;Mannerisms idleLife;IdleGestures showcase;
 bool login=false,replacing=false,active=false,hotkeyWorks=true,keyboard=false,leftHeld=false,rightHeld=false,midHeld=false,nativePin=false;
 int hover=None,pressed=None,focus=None;
 V mouse{-999,-999};
 wstring hotkey=L"Ctrl + Alt + F10",toast;
 wstring newer;
 bool checking=false;
 int download=-1;
 // Use monotonic time rather than frame counts. The notice must expire
 // even if the panel is minimized or the computer has a low refresh rate.
 static constexpr double confirmationSeconds=2.6;
 double latestUntil=0;
 void confirmLatest(double now){latestUntil=now+confirmationSeconds;}
 bool latestVisible(double now)const{return !checking&&download<0&&newer.empty()&&now<latestUntil;}
 wstring updateLabel(double now=seconds())const{
  if(download>100)return L"准备重启…";
  if(download==100)return L"校验中…";
  if(download>=0)return L"下载中 "+std::to_wstring(download)+L"%";
  if(checking)return L"检查中…";
  if(latestVisible(now))return L"已是最新版本";
  return newer.empty()?L"检查并更新":L"一键更新 "+newer;
 }
 std::function<void()> onSwitch,onChange,onLogin,onUpdate;
 std::function<void(int)> ui;
 float toastAge=0,time=0,selectAge=3,arrival=0,liveEase=0,heroTime=0,bounce=0;
 int heroId=-1;
 float lastScale=0;
 bool previous=false;
 PartnerStrip pages;
 std::array<Body,Total> thumbs;
 std::array<bool,Total> stamped{};
 std::array<float,Total> pop{};
 std::array<float,5> switches{};
 Body hero;int cachedHero=-1;
 wstring shownState,pendingState;float candidateAge=0;
 R box(int id)const{
  if(id>=First&&id<=Last){
   int i=id-First;
   return rect(60.f+102.f*(i%Count)+612.f*pages.offset(i),330,90,97);
  }
  if(id>=Quick&&id<=QuickEnd){
   R card=box(First+Count+id-Quick);return rect(card.right-28,card.top,28,28);
  }
  switch(id){
  case PrevPage:return rect(15,330,42,97);
  case NextPage:return rect(663,330,42,97);
  case GetPack:return placeholder()?rect(58,233,150,44):rect(151,90,103,29);
  case RemovePack:return placeholder()?rect(221,241,62,29):rect(620,74,58,29);
  case CheckUpdate:return rect(newer.empty()?336.f:282.f,12,newer.empty()?91.f:145.f,32);
  case ShowDizzy:return rect(438,11,116,34);
  case ThemeMode:return rect(566,10,38,36);
  case Minimize:return rect(616,9,38,37);
  case Close:return rect(660,9,38,37);
  case Stage:return rect(24,56,672,258);
  case SizeBar:return rect(24,469,204,31);
  case StrengthBar:return rect(258,469,204,31);
  case DistanceBar:return rect(492,469,204,31);
  case ToggleOutline:return rect(24,507,115,40);
  case ToggleEffects:return rect(151,507,115,40);
  case ToggleAutoFade:return rect(277,507,115,40);
  case ToggleKeep:return rect(403,507,136,40);
  case ToggleLogin:return rect(549,507,147,40);
  case Apply:return rect(492,573,204,46);
  case TitleBar:return rect(0,0,W,55);
  default:return rect(0,0,W,H);
  }
 }
 int which(V p)const{
  if(!contains(box(Backdrop),p))return None;
  for(int op:{GetPack,RemovePack})if(allow(op)&&contains(box(op),p))return op;
  if(placeholder()&&contains(box(ShowDizzy),p))return Backdrop;
  if(placeholder()&&contains(box(Stage),p))return Backdrop;
  if(PartnerStrip::total>1){
   for(int op:{PrevPage,NextPage})if(contains(box(op),p))return op;
  }
  if(!pages.moving())for(int i=max(Count,pages.first());i<pages.end();i++){
   int action=Quick+i-Count;
   if(!packs.occupied(i)&&(!packs.present(i)||packs.update(i))&&contains(box(action),p))return action;
  }
  for(int i:{Close,Minimize,ThemeMode,ShowDizzy,CheckUpdate,TitleBar,Stage,SizeBar,StrengthBar,DistanceBar,ToggleOutline,ToggleEffects,ToggleKeep,ToggleAutoFade,ToggleLogin,Apply})
   if(contains(box(i),p))return i;
  if(!pages.moving())for(int i=pages.first();i<pages.end();i++)
   if(contains(box(First+i),p))return First+i;
  return Backdrop;
 }
 bool inside()const{return contains(box(Backdrop),mouse);}
 // Preview playback feeds a path to this panel's ordinary Pet. It has
 // no connection to Desktop, the system cursor or the user's preferences.
 bool playing=false;
 float demoTime=0,away=0,caughtAt=0,playUntil=0;
 static constexpr float demoLength=7.22f;
 static V demoPoint(float t,V mid,float size){
  // The marker starts and ends near the pet's left paw. Ease the wrist
  // into five continuous turns and leave enough time to see it stand up.
  float u=sat((t-.22f)/2.42f);
  float theta=pi-5*tau*(u-.056f*sin(tau*u));
  V v=dir(theta);v.y*=.89f;
  return mid+v*(size*.566f);
 }
 void demo(bool start){
  if(start&&placeholder()){tell(L"下载资源后即可体验转晕彩蛋");return;}
  playing=start;demoTime=away=caughtAt=0;previous=false;arrival=0;
  playUntil=demoLength;
  if(!start)return;
  pet.cfg=cfg;pet.cfg.keep=false;pet.cfg.size=119;
  pet.screen=box(Stage);
  pet.reset(demoPoint(0,{360,197},float(pet.cfg.size)));
  shownState=pendingState=L"快速绕圈";candidateAge=0;
 }
 bool live()const{return !placeholder()&&!playing&&(pressed==Stage||(hover==Stage&&pressed==None));}
 bool pointerArea()const{return inside()&&contains(box(Stage),mouse);}
 bool link()const{return false;}
 // The text sample also gives all four sizing directions a real
 // draggable edge. Its bounds are kept in this session only.
 R sample=rect(512,273,156,32),startSample{};
 V gripCorner{},startDrag{};
 bool resizing()const{return gripCorner.len2()>0;}
 V edgeAt(V p)const{
  if(!contains(inset(sample,-4.6f),p))return {};
  float x=abs(p.x-sample.left)<5.0f?-1.f:abs(p.x-sample.right)<5.f?1.f:0;
  float y=abs(p.y-sample.top)<5.0f?-1.f:abs(p.y-sample.bottom)<5.f?1.f:0;
  if(x||y){
   if(abs(p.x-sample.left)<9)x=-1;if(abs(p.x-sample.right)<9)x=1;
   if(abs(p.y-sample.top)<9)y=-1;if(abs(p.y-sample.bottom)<9)y=1;
  }
  return {x,y};
 }
 Pin edgeKind()const{
  if(!live())return Pin::Dot;
  V v=resizing()?gripCorner:edgeAt(mouse);
  if(v.x&&v.y)return v.x==v.y?Pin::Backslash:Pin::Slash;
  return v.x?Pin::Horizontal:v.y?Pin::Vertical:Pin::Dot;
 }
 bool onText()const{return live()&&edgeKind()==Pin::Dot&&contains(sample,mouse);}
 // While the desktop companion is on, the panel participates in the
 // same shared cursor roles as any other window. The system role is
 // also the renderer's input, so do not substitute a private arrow.
 int panelRole()const{
  if(pressed==SizeBar||pressed==StrengthBar||pressed==DistanceBar)return 3;
  if(live()){
   Pin edge=edgeKind();
   if(resizePin(edge))return 3+edgeIndex(edge);
   return onText()?2:0;
  }
  if(hover==SizeBar||hover==StrengthBar||hover==DistanceBar)return 3;
  return hover!=None&&hover!=TitleBar&&hover!=Backdrop&&hover!=Stage?1:0;
 }
 bool drawLocalPet()const{return playing||!active;}
 void sizeSample(V p){
  V d=p-startDrag;
  if(gripCorner.x<0)sample.left=clamp(startSample.left+d.x,418.f,sample.right-144);
  if(gripCorner.x>0)sample.right=clamp(startSample.right+d.x,sample.left+144,681.f);
  if(gripCorner.y<0)sample.top=clamp(startSample.top+d.y,193.f,sample.bottom-29);
  if(gripCorner.y>0)sample.bottom=clamp(startSample.bottom+d.y,sample.top+29,306.f);
 }
 void tell(wstring s,float duration=2.35f){toast=move(s);toastAge=duration;}
 void change(){if(onChange)onChange();}
 void dragValue(){
  if(pressed!=SizeBar&&pressed!=StrengthBar&&pressed!=DistanceBar)return;
  auto r=box(pressed);
  float v=sat((mouse.x-r.left-7)/(width(r)-14));
  int& val=pressed==SizeBar?cfg.size:pressed==DistanceBar?cfg.distance:cfg.power;
  int goal=int(round(pressed==SizeBar?mix(float(Smallest),float(Biggest),v):(pressed==DistanceBar?MaxDistance:100)*v));
  if(val!=goal){val=goal;change();}
 }
 // Browsing a missing pack never changes the desktop selection.
 catalog::Status packs;
 std::function<void(int,catalog::Task)> onPack;
 std::function<void()> onSelection;
 int browse=-1,pressedPack=-1;
 // A click belongs to the card that was under the mouse on press.
 // In particular a delayed download must not retarget an uninstall.
 void changePackTarget(int next){
  if(next!=selected()&&keyboard&&(focus==GetPack||focus==RemovePack))focus=First+next;
 }
 int selected()const{return optional(browse)?browse:cfg.theme;}
 bool placeholder()const{return selected()!=cfg.theme||!packs.present(cfg.theme);}
 bool working(int id)const{return packs.occupied(id);}
 bool allow(int control)const{
  int id=selected();
  if(!optional(id)||playing||(placeholder()&&packs.present(id)&&!packs.queued(id)&&packs.busy!=id))return false;
  if(control==GetPack)return !packs.present(id)||packs.update(id);
  return control==RemovePack&&packs.removable(id);
 }
 void browseOnly(int i){
  changePackTarget(i);browse=i;playing=false;previous=false;liveEase=0;arrival=0;
  selectAge=0;heroTime=0;bounce=0;gripCorner={};
 }
 void setCurrent(int i,bool reload=false){
  if(!known(i)||!packs.present(i))return;
  changePackTarget(i);bool back=browse!=-1;browse=-1;
  if(cfg.theme==i&&!reload&&!back){if(playing){demo(true);return;}bounce=.52f;heroTime=0;return;}
  cfg.theme=i;selectAge=0;heroTime=0;bounce=0;idleLife={};showcase.restart();cachedHero=-1;
  if(playing)demo(true);
  else{pet.cfg=cfg;pet.screen=box(Stage);pet.reset(mouse);}
  change();
 }
 void turnPage(int step){
  pages.turn(step);
  if(keyboard&&focus>=First&&focus<=Last)
   focus=First+min(pages.end()-1,pages.first()+(focus-First)%Count);
  if((pressed>=First&&pressed<=Last)||(pressed>=Quick&&pressed<=QuickEnd))pressed=None;
  hover=which(mouse);
 }
 void stepSelection(int step){
  int base=selected();
  if(!pages.includes(base))base=step<0?pages.end():pages.first()-1;
  int next=(base+step+Total)%Total;
  select(next,step);
  if(keyboard)focus=First+selected();
 }
 void select(int i,int step=0){
  if(!known(i))return;
  pages.reveal(i,step);
  if(optional(i)&&(cfg.theme!=i||!packs.present(i))){
   browseOnly(i);if(onSelection)onSelection();
   if(packs.present(i)&&onPack)onPack(i,catalog::Task::Load);
   return;
  }
  if(valid(i))library.active.reset();
  setCurrent(i);if(onSelection)onSelection();
 }
 void catalogAction(int op){
  if(!allow(op)||working(selected())||!onPack)return;
  onPack(selected(),op==GetPack?catalog::Task::Install:catalog::Task::Remove);
 }
 void readPortraits(){
  ComPtr<IWICImagingFactory> f;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)));
  for(int i=Count;i<Total;i++){
   Reader data(100+i-Count);RawImage image;
   image.decode(f.Get(),data.pos,UINT(data.left));
   auto& art=thumbs[i];
   art.W=image.w;art.H=image.h;
   art.pixels=move(image.values);
   for(auto& c:art.pixels)c=pixel(c&0xffffff,(c>>24)*(1.f/255));
   art.bounds=around(V{},art.W/6.f,art.H/6.f);
  }
 }
 void act(int id){
  if(id>=First&&id<=Last){select(id-First);return;}
  if(id>=Quick&&id<=QuickEnd){
   int i=Count+id-Quick;
   if(!working(i)&&onPack&&(!packs.present(i)||packs.update(i))){
    if(cfg.theme!=i||!packs.present(i))browseOnly(i);else browse=-1;
    if(onSelection)onSelection();
    onPack(i,catalog::Task::Install);
   }
   return;
  }
  switch(id){
  case PrevPage:case NextPage:turnPage(id==PrevPage?-1:1);return;
  case GetPack:case RemovePack:catalogAction(id);return;
  case CheckUpdate:if(onUpdate)onUpdate();return;
  case ShowDizzy:if(pressed!=Stage)demo(true);return;
  case Minimize:case Close:if(ui)ui(id);return;
  case ToggleLogin:if(onLogin)onLogin();return;
  case Apply:if(onSwitch)onSwitch();return;
  case ThemeMode:cfg.night=!cfg.night;break;
  case ToggleOutline:cfg.outline=!cfg.outline;break;
  case ToggleKeep:cfg.keep=!cfg.keep;break;
  case ToggleEffects:cfg.effects=!cfg.effects;break;
  case ToggleAutoFade:cfg.autoFade=!cfg.autoFade;break;
  default:return;
  }
  change();
 }
 void point(V p){
  mouse=p;hover=which(p);
  if(resizing()&&leftHeld)sizeSample(p);
  if(pressed==SizeBar||pressed==StrengthBar||pressed==DistanceBar)dragValue();
 }
 void press(V p,int b,bool dbl){
  keyboard=false;point(p);
  if(playing&&hover==Stage)demo(false);
  if(b==1)leftHeld=true;if(b==2)rightHeld=true;if(b==3)midHeld=true;
  if(live()){
   if(!previous||!pet.initial){pet.cfg=cfg;pet.screen=box(Stage);pet.reset(p);}
   if(b==1){gripCorner=edgeAt(p);startDrag=p;startSample=sample;}
   if(dbl&&b==1){pet.previousDown=p;pet.previousAge=.15f;}
   pet.eventAt(b==1?Event::Down:b==2?Event::Right:Event::Middle,0,p);pressed=Stage;
   previous=true;arrival=.11f;return;
  }
  if(b!=1)return;pressed=hover;
  pressedPack=(pressed==GetPack||pressed==RemovePack)&&!working(selected())?selected():-1;
  dragValue();
 }
 void release(V p,int b){
  point(p);
  if(b==1){leftHeld=false;gripCorner={};}if(b==2)rightHeld=false;if(b==3)midHeld=false;
  int old=pressed;
  if(pressed==Stage){
   pet.eventAt(b==1?Event::Up:b==2?Event::RightUp:Event::MiddleUp,0,p);
   if(!leftHeld&&!rightHeld&&!midHeld)pressed=None;
   return;
  }
  if(b==1){
   pressed=None;
   if((old==GetPack||old==RemovePack)&&pressedPack!=selected())return;
   if(hover==old&&old!=None&&old!=SizeBar&&old!=StrengthBar&&old!=DistanceBar)act(old);
  }
 }
 void wheel(float v){
  if(playing&&hover==Stage)demo(false);
  if(live()){
   if(!previous){pet.cfg=cfg;pet.screen=box(Stage);pet.reset(mouse);previous=true;}
   pet.event(Event::Wheel,v);
  }else if(hover==PrevPage||hover==NextPage)turnPage(v>0?-1:1);
  else if((hover>=First&&hover<=Last)||(hover>=Quick&&hover<=QuickEnd))stepSelection(v>0?-1:1);
  else if(hover==SizeBar||hover==StrengthBar||hover==DistanceBar){
   int changeBy=v>0?2:-2;
   if(hover==SizeBar)cfg.size=clamp(cfg.size+changeBy,Smallest,Biggest);
   else if(hover==DistanceBar)cfg.distance=clamp(cfg.distance+changeBy,0,MaxDistance);
   else cfg.power=clamp(cfg.power+changeBy,0,100);
   change();
  }
 }
 void cancel(){
  keyboard=false;pressed=None;leftHeld=rightHeld=midHeld=false;gripCorner={};
  point({-999,-999});previous=false;
 }
 void keyboardStep(bool reverse){
  vector<int> list;
  if(PartnerStrip::total>1)list.push_back(PrevPage);
  for(int i=pages.first();i<pages.end();i++)list.push_back(First+i);
  if(PartnerStrip::total>1)list.push_back(NextPage);
  for(int op:{GetPack,RemovePack})if(allow(op)&&!working(selected()))list.push_back(op);
  for(int op:{SizeBar,StrengthBar,DistanceBar,ToggleOutline,ToggleEffects,ToggleAutoFade,ToggleKeep,ToggleLogin,Apply,CheckUpdate,ShowDizzy,ThemeMode,Minimize,Close})list.push_back(op);
  int n=int(list.size()),idx=0;
  if(keyboard){
   for(int i=0;i<n;++i)if(list[i]==focus)idx=i;
   idx=(idx+(reverse?-1:1)+n)%n;
  }else idx=int(PartnerStrip::total>1)+(pages.includes(selected())?selected()%Count:0);
  focus=list[idx];keyboard=true;
 }
 void tick(float dt){
  time+=dt;selectAge+=dt;toastAge-=dt;bounce=max(0.f,bounce-dt);
  bool start=heroId<0;heroId=cfg.theme;
  if(!pages.ready)pages.reset(selected());
  if(pages.moving()){
   pages.advance(dt);
   hover=which(mouse);
  }
  int cur=cfg.theme;
  for(int i=0;i<Total;++i)pop[i]=follow(pop[i],(hover==First+i||(optional(i)&&hover==Quick+i-Count))?1.f:0.f,19,dt);
  bool flags[]={cfg.outline,cfg.effects,cfg.autoFade,cfg.keep,login};
  for(int i=0;i<5;++i)switches[i]=start?float(flags[i]):follow(switches[i],float(flags[i]),24,dt);
  if(placeholder()){playing=previous=false;liveEase=0;return;}
  if(playing){
   demoTime+=dt;
   if(demoTime>=playUntil)demo(false);
   else{
    pet.cfg.night=cfg.night;pet.cfg.outline=cfg.outline;pet.cfg.effects=cfg.effects;
    float wrist=caughtAt>0?caughtAt+.046f*(1-exp(-(demoTime-caughtAt)/.046f)):demoTime;
    V target=demoPoint(wrist,{360,197},float(pet.cfg.size));
    pet.advance(target,dt);
    if(!caughtAt&&pet.dizzy.active()){
     caughtAt=demoTime;
     playUntil=caughtAt+pet.dizzy.leadTime+Dizzy::duration+.86f;
    }
    shownState=pet.dizzy.active()?state():caughtAt>0?L"回过神":L"快速绕圈";
   }
  }
  bool testing=live();
  away=testing?0:min(1.f,away+dt);
  // A large loop may brush the title or the row of thumbnails. Let
  // the live pose continue briefly at the rim, without capturing input
  // from any controls. Finish a tumble even after leaving the stage.
  bool rim=!playing&&!testing&&previous&&pressed==None&&
    (pet.dizzy.active()||(away<.17f&&pet.path.activity>1.15f));
  // A hidden portrait must not use up the next idle variation.
  if(!testing&&!rim&&!playing&&!placeholder()){
   heroTime+=dt;
   idleLife.tick(cfg.theme,heroTime,dt,0);
   showcase.tick(cfg.theme,fmod(heroTime,IdleGestures::period),dt,bounce==0,true);
  }
  if(testing||rim){
   R area=box(Stage);pet.screen=area;pet.cfg=cfg;
   V p{clamp(mouse.x,area.left,area.right),clamp(mouse.y,area.top,area.bottom)};
   if(rim&&!inside())p=pet.tip;
   if(!previous||!pet.initial||pet.id!=cur){pet.reset(p);arrival=0;}
   arrival+=dt;
   bool text=onText();Pin edge=edgeKind();
   pet.advance(p,dt,false,text||resizePin(edge),false,text,edge);
   // Motion is continuous. Avoid flickering captions on a short
   // transition through walk speed or a momentary change in heading.
   auto next=state();
   if(next!=pendingState){pendingState=next;candidateAge=0;}
   candidateAge+=dt;
   if(!previous||shownState.empty()||candidateAge>.102f||pet.anim.type!=Act::None||pet.dragging)
    shownState=pendingState;
  }else arrival=0;
  previous=testing||rim;
  bool visible=previous||(playing&&demoTime<playUntil-.298f);
  liveEase=follow(liveEase,visible?1.f:0.f,visible?23.f:14.f,dt);
 }
 void title(Paint& g,const Palette& c){
  ball(g,{37,28},12.6f,c.ink,0xff5347,cfg.night?0x383c44:White);
  g.text(L"PokéTrail",{60,27.5f},19.3f,c.ink,1,Paint::Roman);
  g.text(L"3.0.0",{151,29.1f},12,c.muted,1,Paint::Number);
#ifdef TRAIL_LOCAL
  g.text(L"本地版",{195,28.9f},11,c.muted,.9f,Paint::Medium);
#endif
  {
   R r=box(CheckUpdate);V b=middle(r);bool hot=hover==CheckUpdate;
   double now=seconds();
   bool latest=latestVisible(now);
   float remaining=float(latestUntil-now);
   float glow=latest?smooth(0.f,.14f,float(confirmationSeconds)-remaining)*smooth(0.f,.22f,remaining):0;
   if(hot||!newer.empty()||latest){
    C base=hot?c.track:latest?c.bg:c.cell;
    g.fill(r,blend(base,cfg.night?0x193f35:0xe1f6eb,glow),1,16);
   }
   if(!newer.empty()&&download<0)g.dot({r.left+14,b.y},3.5f,0x2bb778);
   if(download>=0&&download<=100){
    g.fill(rect(r.left+17,r.bottom-5,111,2),c.track,1,1);
    if(download)g.fill(rect(r.left+17,r.bottom-5,1.11f*download,2),0x2bb778,1,1);
   }
   wstring label=updateLabel(now);
   C ink=hot||!newer.empty()?c.ink:c.gray;
   if(latest)ink=blend(ink,cfg.night?0x9fe8c2:0x157349,glow);
   g.text(label,{b.x+(newer.empty()||download>=0?0.f:4.f),b.y-(download>=0?1.8f:0.f)},12.4f,ink,1,Paint::Medium,.5f);
  }
  {
   float priorOpacity=g.opacity;if(placeholder())g.opacity*=.48f;
   R r=box(ShowDizzy);V b=middle(r);
   bool hot=hover==ShowDizzy;
   if(hot&&pressed==ShowDizzy)r=inset(r,1.f);
   g.fill(r,hot?blend(c.paper,c.accent,.28f):c.paper,1,17);
   V a=b+V{-34.f,0.f};
   g.poly({a+V{-3.7f,-5.15f},a+V{4.6f,0},a+V{-3.7f,5.15f}},c.deep,1);
   g.text(playing?L"再看一次":L"转晕彩蛋",{b.x+8.f,b.y-.6f},13.4f,c.deep,1,Paint::Title,.5f);
   g.opacity=priorOpacity;
  }
  for(auto k:{ThemeMode,Minimize,Close}){
   V p=middle(box(k));
   if(hover==k)g.fill(around(p,17,16),k==Close?0xe64d40:c.track,1,9);
   C ink=(k==Close&&hover==k)?0xffffff:c.ink;
   if(k==ThemeMode){
    if(cfg.night){
     g.circle(p,4.3f,ink,1,1.5f);
     for(int i=0;i<8;++i){V v=dir(i*pi/4);g.line(p+v*7,p+v*8.7f,ink,1,1.5f,true);}
    }else{
     g.bez(p+V{-.8f,-7.6f},p+V{-10,-6.3f},p+V{-9.6f,7.8f},p+V{.2f,7.8f},ink,1,1.54f);
     g.bez(p+V{.2f,7.8f},p+V{4.1f,7.8f},p+V{6.8f,5.2f},p+V{7.45f,2.45f},ink,1,1.54f);
     g.bez(p+V{7.45f,2.45f},p+V{1.9f,3.1f},p+V{-3.6f,-2.6f},p+V{-.8f,-7.6f},ink,1,1.54f);
     g.star(p+V{4.8f,-4.9f},3.68f,ink,1,0,.85f,.27f);
    }
   }
   if(k==Minimize)g.line(p-V{5.5f,0},p+V{5.5f,0},ink,1,1.58f,true);
   if(k==Close)for(float d:{-1.f,1.f}){
    V v{4.72f,d*4.72f};g.line(p-v,p+v,ink,1,1.56f,true);
   }
  }
  g.line({609.5f,19},{609.5f,37},c.outline);
 }
 void field(Paint& g,R area,const Palette& c){
  D2D1_GRADIENT_STOP stops[]={{0.f,ColorF(blend(c.paper,cfg.night?0x221f27:White,cfg.night?.22f:.39f))},{1.f,ColorF(c.paper)}};
  ComPtr<ID2D1GradientStopCollection> s;check(g.rt->CreateGradientStopCollection(stops,2,&s));
  ComPtr<ID2D1LinearGradientBrush> b;
  check(g.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({area.left,area.top},{area.right,area.bottom}),s.Get(),&b));
  g.rt->FillRoundedRectangle({area,21,21},b.Get());
  float old=g.opacity;
  g.opacity=old*mix(1,.19f,liveEase);
  V p{496,184};float radius=107;float a=-.31f+.037f*sin(time*.75f)+.135f*exp(-selectAge*6);
  V d=dir(a);C ink=White;float alpha=cfg.night?.057f:.39f;
  g.circle(p,radius,ink,alpha,11);
  if(placeholder())alpha*=.18f;
  g.circle(p,34,ink,alpha,10);
  g.line(p+d*39,p+d*(radius-5.3f),ink,alpha,11);
  g.line(p-d*39,p-d*(radius-5.3f),ink,alpha,11);
  g.dot(p,18.f,ink,alpha*.74f);
  g.star({345,134+sin(time*2)*2},9.3f,c.deep,.76f,0,.72f,.18f);
  g.star({612,97+cos(time*2)*2},12,White,.97f,0,.73f,.17f);
  g.star({632,111+cos(time*2)*2},4.5f,c.deep,.72f,0,.79f,.2f);
  g.star({629,256+cos(time*2)},6.1f,c.deep,.69f,0,.8f,.175f);
  g.opacity=old;
 }
 V heroView(Paint& g,const Palette& c){
  int i=cfg.theme;auto& t=themes[i];auto& m=model(i);
  float incoming=1-smooth(.0f,.24f,selectAge);
  C ink=cfg.night?c.ink:0x252329;
  float titleX=58+incoming*5;
  wchar_t num[32];swprintf_s(num,L"No. %04d",t.dex);
  g.text(num,{titleX+1,105},15.f,c.deep,.92f,Paint::Number,0,.7f);
  g.text(t.cn,{titleX-1,150},38.f,ink,1,Paint::Title);
  g.text(t.en,{titleX,192},22.f,ink,.73f,Paint::Number);
  arrowGlyph(g,{titleX+8,266},ink,.97f);
  g.text(hover==ShowDizzy?L"松开按键，同向快速画 3～5 圈":L"移入这里，试试跟随",{titleX+26,265.4f},13.6f,ink,.84f,Paint::Medium);
  const float heights[]={198,187,201,199,196,215,208,215,215,213,224,226};
  const float heroX[]={471,488,498,487,489,500,493,486,496,474,486,495};
  const float angle[]={31,31,30,39,19,52,23,33,18,23,35,19};
  bool fish=i==Karp;
  float size=heights[i]*(1-.113f*incoming);
  // Keep the tips inside the portrait at the crest of the glide.
  float floorOffset=i==Emolga?20.f:0.f;
  V p{heroX[i]+incoming*17,184+floorOffset};
  p.y+=i==Bulb?6.f:fish?4.f:0.f;
  float floating=hovering(i)?9.f:0.f;
  p.y+=floating*(sin(heroTime*2.37f)-.82f);
  Pose q;int base=0;float u=cycle(heroTime/max(.7f,m.clip(base).duration));
  m.sample(q,base,u);showcase.prepare(m,q,true);
  float blink=cycle((heroTime+.45f)/3.67f);
  float blinkMix=max(showcase.blink(i),smooth(.0f,.015f,blink)*(1-smooth(.023f,.044f,blink)));
  if(i==Mew)m.sample(q,30,cycle(heroTime*.55f),.245f+.057f*sin(heroTime*1.41f));
  if(!fish&&blinkMix>.0001f)m.sample(q,281,.35f,blinkMix,2);
  if(i==Pika||i==Turtle||i==Bulb)m.sample(q,550,i==Turtle?.45f:.65f,.64f+.07f*sin(time*3.25f),3);
  float play=cycle(heroTime/IdleGestures::period);
  if(!fish&&showcase.pick(i,1)==IdleGestures::Glance&&play>.36f&&play<.59f){
   float f=(play-.36f)/.23f;
   m.sample(q,base+560,f,smooth(0,.16f,f)*(1-smooth(.74f,.99f,f))*(i==Mew?.212f:.88f));
  }
  if(!fish&&bounce>0){
   float f=1-bounce/.52f;
   constexpr float bounceWeight[]={.52f,.225f,.30f,.54f,.141f,0,.105f,.54f,.23f,.30f,.49f,.202f};
   m.sample(q,base+550,f,bounceWeight[i]*sq(sin(pi*f)));
   p.y-=sq(sin(pi*f))*5.5f;
  }
  View v;v.yaw=(-angle[i]+5.f*sin(heroTime*1.19f)-incoming*16)*rad;
  v.pitch=(i==Mew?.005f:.069f)+.019f*cos(heroTime);
  if(i==Emolga)v.eyeClosure=blinkMix;
  v.fire=heroTime;v.rim=cfg.outline?3.52f:0;v.roll=i==Mew?.05f*cos(heroTime*2):fish?.061f*sin(heroTime*2.22f):0;
  if(fish){fishView(v);v.yaw=-1.04f+.09f*sin(heroTime*1.76f);}
  idleLife.apply(v,i,.71f);
  if(i==Eevee)v.tailYaw+=.205f*sin(heroTime*4.8f);
  if(i==Jirachi)for(int j=0;j<6;j++)v.detail.lift[j]+=.034f*sin(heroTime*2.61f-j*.384f);
  if(i==Rowlet)v.headYaw+=.36f*sin(heroTime*1.28f);
  if(i==Snivy)v.tailYaw+=.161f*sin(heroTime*2.79f);
  float glideHeight=i==Emolga?showcase.glidePreview(m,q):0.f;
  p.y-=size*(glideHeight+showcase.apply(v,i,cfg.effects,showcase.previewWeight(i,.69f))*.63f);
  shadow(g,{490,274+floorOffset},80-floating*.47f-91.f*glideHeight,9.5f,cfg.night?0x060609:c.deep,cfg.night?.52f:.22f);
  if(!live()||cachedHero!=i||!hero.W){
   hero.render(i,q,v,size,min(g.scale,1.55f));
   cachedHero=i;
  }
  idleAccents(g,hero,v,p,size,i,false,true);
  hero.draw(g,p,8);
  idleAccents(g,hero,v,p,size,i,true,true);
  if(v.charge>.001f)cheekArcs(g,hero,v,p,size*(i==Emolga?.8f:1.f));
  return p;
 }
 wstring state()const{
  if(pet.wheel.active())return cfg.theme==Turtle?L"缩壳":cfg.theme==Karp?L"翻身":cfg.theme==Rowlet?L"旋转":L"滚动";
  if(pet.dizzy.active())return pet.dizzy.age>1.54f?L"回过神":pet.dizzy.down>.55f?L"转晕了":L"晕乎乎地打转";
  if(resizePin(edgeKind()))return L"调整大小";
  if(onText())return L"文本选择";
  if(pet.nap>0)return L"打盹";
  if(pet.breath.active()&&!pet.breath.cancelled)return L"喷火";
  if(pet.down&&pet.held>.27f){
   if(cfg.theme==Piplup||cfg.theme==Rowlet)return L"轻轻叼住";
   if(cfg.theme==Eevee)return L"俯身叼住";
   if(cfg.theme==Snivy)return L"藤鞭抓住";
   if(cfg.theme==Emolga&&cfg.effects)return L"蓄电";
   if(cfg.theme==Ember||cfg.theme==Jirachi)return L"双手抓住";
   if(cfg.theme==Bulb)return L"藤鞭抓住";
   if(cfg.theme==Pika&&cfg.effects)return L"脸颊放电";
  }
  if(pet.dragging)return L"拖动";
  if(pet.down&&pet.held>.28f)return L"按住";
  switch(pet.anim.type){
  case Act::Dizzy:return L"晕乎乎";
  case Act::Happy:return cfg.theme==Mew?L"连踢两下":cfg.theme==Snivy?L"左右连鞭":L"双击";
  case Act::Glance:return L"张望";
  case Act::Look:return cfg.theme==Snivy?L"双藤齐击":L"右键";
  case Act::Press:return cfg.theme==Mew?L"踢一脚":cfg.theme==Snivy?L"藤鞭":L"点击";
  case Act::Jump:return cfg.theme==Karp?L"拍尾":L"跳跃";
  case Act::Drop:return L"落地";
  case Act::Wake:return L"醒来";
  default:break;
  }
  if(pet.path.chasing && pet.path.travelling<.35f && abs(pet.path.yaw.v)>1.55f)return L"转身";
  if(pet.path.movingHome)return !stepsOnGround(cfg.theme)?L"转身":L"挪步";
  if(cfg.theme==Karp)return L"扑腾";
  if(pet.pace<.13f)return hovering(cfg.theme)?L"悬停":L"待机";
  if(hovering(cfg.theme)||(cfg.theme==Rowlet&&pet.fast>.55f))return L"飞行";
  if(cfg.theme==Piplup&&pet.sprint.x>.76f)return L"滑行";
  if(cfg.theme==Emolga&&pet.glide.height.x>.42f)return L"滑翔";
  if(pet.sprint.x>.46f)return L"冲刺";
  return pet.fast<.42f?L"散步":L"奔跑";
 }
 static void downloadSymbol(Paint& g,V p,float u,C ink,float alpha=1){
  g.line(p-V{0,6*u},p+V{0,2*u},ink,alpha,1.6f*u,true);
  g.path({p+V{-3.5f,-1.f}*u,p+V{0,2.5f}*u,p+V{3.5f,-1.f}*u},ink,alpha,1.6f*u);
  g.path({p+V{-5.f,3.6f}*u,p+V{-5.f,5.7f}*u,p+V{5.f,5.7f}*u,p+V{5.f,3.6f}*u},ink,alpha,1.45f*u);
 }
 void manage(Paint& g,const Palette& c){
  int id=selected();
  for(int op:{GetPack,RemovePack}){
   if(!allow(op))continue;
   bool request=op==GetPack,hot=hover==op;
   R r=box(op);if(pressed==op&&hot)r=inset(r,1);
   V at=middle(r);bool primary=request&&placeholder();
   bool busy=working(id);
   C fill=primary?c.ink:c.bg,fg=primary?c.bg:c.deep;
   if(hot&&!busy)fill=blend(fill,c.accent,.13f);
   g.fill(r,fill,busy?.55f:primary?1.f:hot?.95f:.65f,primary?12.f:14.f);
   wstring label;
   if(packs.queued(id))label=L"排队中…";
   else if(!request)label=packs.busy==id&&packs.task==catalog::Task::Remove?L"卸载中…":L"卸载";
   else if(busy&&packs.fromDisk(id))label=L"导入中…";
   else if(busy)label=packs.progress==100?L"校验中…":packs.progress<0?L"准备中…":L"下载中 "+std::to_wstring(packs.progress)+L"%";
   else if(packs.fromDisk(id))label=packs.update(id)?L"离线更新":L"离线安装";
   else label=packs.update(id)?L"更新资源":packs.broken[id]?L"重新下载":L"下载并使用";
   if(primary&&!busy)downloadSymbol(g,{at.x-44,at.y},1.05f,fg);
   g.text(label,{at.x+(primary&&!busy?11.f:0.f),at.y-.25f},primary?14.5f:12.8f,fg,1,Paint::Medium,.5f);
   if(request&&packs.busy==id&&packs.progress>0)
    g.fill(rect(r.left+10,r.bottom-5,(width(r)-20)*sat(packs.progress*.01f),2),c.accent,1,1);
  }
 }
 void missingView(Paint& g,const Palette& c){
  int id=selected();auto& t=themes[id];C ink=cfg.night?c.ink:0x252329;
  wchar_t num[48];swprintf_s(num,L"No. %04d",t.dex);
  float x=58+5*(1-smooth(.0f,.24f,selectAge));
  g.text(num,{x+1,105},15.f,c.deep,.92f,Paint::Number,0,.7f);
  g.text(t.cn,{x-1,150},38.f,ink,1,Paint::Title);
  g.text(t.en,{x,192},22.f,ink,.73f,Paint::Number);
  bool busy=working(id),loading=packs.present(id);
  // A short local decode should not flash a spinner or an uninstall
  // button between two full-size models. No portrait ever enters here.
  if(loading&&selectAge<.13f&&packs.busy!=id&&!packs.queued(id))return;
  V mid{496,181};
  if(busy||loading){
   for(int k=0;k<10;k++){
    float angle=time*5+k*.31f;
    g.dot(mid+V{0,-26}+dir(angle)*13,2.4f,c.deep,.13f+.084f*k);
   }
  }else downloadSymbol(g,mid+V{0,-26},2.0f,c.deep,.81f);
  auto status=packs.queued(id)?L"等待安装":packs.busy==id&&packs.task==catalog::Task::Remove?L"正在卸载资源":loading?L"加载模型中":busy?(packs.fromDisk(id)?L"正在导入资源":L"正在下载资源"):packs.fromDisk(id)?L"已找到离线资源":packs.broken[id]?L"资源需要修复":L"尚未下载资源";
  g.text(status,{mid.x,193},16.f,c.deep,.95f,Paint::Title,.5f);
  if(!loading&&!busy){
   auto length=packs.available[id].body.size;
   wstring details=L"下载后即可预览";
   if(packs.fromDisk(id))details=L"无需联网";
   else if(length){
    wchar_t s[50];swprintf_s(s,L"%.1f MB  ·  按需安装",length/1000000.);details=s;
   }
   g.text(details,{mid.x,217},12.8f,c.deep,.74f,Paint::Medium,.5f);
  }
  manage(g,c);
 }
 void preview(Paint& g,const Palette& c){
  auto stage=box(Stage);field(g,stage,c);g.clip(stage);
  if(placeholder()){missingView(g,c);g.unclip();return;}
  float old=g.opacity;
  if(liveEase<.995f){
   g.opacity=old*(1-smooth(0,.725f,liveEase));
   if(g.opacity>.003f)heroView(g,c);
  }
  if(liveEase>.01f&&pet.initial){
   g.opacity=old*smooth(.22f,.91f,liveEase);
   g.dot({50,82},4,c.accent);g.circle({50,82},4.6f,c.deep,.66f,1);
   g.text(wstring(cfg.colors().cn)+L"   /   "+shownState,{63,82},13,c.deep,1,Paint::Medium);
   if(playing){
    g.text(L"松开按键，同向快速画圈，随机在第 3～5 圈转晕",{360,288},13.4f,c.deep,.94f,Paint::Medium,.5f);
   }else{
    g.text(L"单击    双击    长按拖动    右键    滚轮    晃动    快绕 3～5 圈",{48,289},12.5f,c.deep,.83f,Paint::Medium);
    R r=sample;float u=pet.letter.u;
    float y=middle(r).y;
    g.fill(r,c.bg,.59f,9.f);
    g.frame(inset(r,.5f),c.deep,.26f+.45f*u,1.f,9.f);
    g.text(L"Aa",{r.left+13,y},13,c.deep,.94f,Paint::Title);
    g.line({r.left+38,y-7},{r.left+38,y+7},c.deep,.25f,1);
    g.text(L"文本与边缘体验",{(r.left+r.right+29)*.5f,y},12.1f,c.deep,.89f,Paint::Medium,.5f);
    for(float length:{4.f,7.25f})
     g.line({r.right-4.5f-length,r.bottom-4.5f},{r.right-4.5f,r.bottom-4.5f-length},c.deep,.44f,1,true);
   }
   // The desktop layer crosses the stage without a second body, a
   // clipped ghost or a reset at the gallery. A demo has its own actor.
   if(drawLocalPet()){
    g.opacity=old*smooth(.0f,.82f,liveEase);
    pet.paint(g,!playing&&(nativePin||!live()),7);
   }
  }
  g.opacity=old;
  if(!playing)manage(g,c);
  g.unclip();
 }
 void gallery(Paint& g,const Palette& c){
  bool redo=abs(g.scale-lastScale)>.001f;lastScale=g.scale;
  if(!pages.ready)pages.reset(selected());
  if(!thumbs[Count].W)readPortraits();
  if(redo)stamped.fill(false);
  g.clip(rect(57,326,606,105));
  for(int i=0;i<Total;++i){
   R r=box(First+i);V mid=middle(r);auto& t=themes[i];bool selected=this->selected()==i;
   float a=pop[i];auto& art=thumbs[i];
   bool cached=!redo&&art.W!=0;
   if(!cached&&valid(i)){
    Pose q;model(i).sample(q,0,.15f);
    if(i==Pika||i==Turtle)model(i).sample(q,550,i==Pika?.65f:.42f,.8f,3);
    View v;v.pitch=i==Mew?.02f:.094f;
    const float yaw[]={28,28,31,32,18,51};
    const float lengths[]={54,52,56,55,56,61};
    v.yaw=-yaw[i]*rad;v.rim=1.4f;
    if(i==Karp){fishView(v);v.yaw=-1.11f;}
    art.render(i,q,v,lengths[i],g.scale);
   }
   // Warm the six built-in renders on startup even when the saved
   // selection is on a later page. Defer only the GPU upload until seen.
   if(r.left>=663||r.right<=57)continue;
   C bg=selected?blend(c.bg,c.paper,cfg.night?.85f:.67f):blend(c.cell,cfg.night?0x393c44:0xe6e8eb,a);
   g.fill(r,bg,1,14);
   if(selected)g.frame(inset(r,.95f),c.ink,1,1.88f,13.2f);
   float offset[]={-5,-1,0,-3,-3,0,0,0,0,0,0,0};
   V at{mid.x+offset[i],mid.y-12+float(i==Bulb||i==Karp)*1.5f-2.0f*a};
   art.draw(g,at,valid(i)?i:i+3,1.f,cached&&stamped[i]);
   stamped[i]=true;
   g.text(t.cn,{mid.x,r.bottom-19.5f},13.5f,c.ink,selected?1.f:.86f,selected?Paint::Title:Paint::Sans,.5f);
   if(optional(i)&&(!packs.present(i)||packs.update(i)||working(i))){
    V corner{r.right-14,r.top+14};
    if(hover==Quick+i-Count)g.dot(corner,pressed==hover?9.f:11.f,c.bg,.96f);
    if(working(i)){
     for(int n=0;n<8;n++)g.dot(corner+dir(n*tau/8+4*time)*4.f,1.03f,c.deep,.22f+.097f*n);
    }else if(packs.update(i)){
     g.dot(corner,7,cfg.night?0x58e9b1:0x24ac7b);
     g.line(corner+V{0,3},corner-V{0,3},c.bg,1,1.45f,true);
     g.path({corner+V{-3,0},corner-V{0,3},corner+V{3,0}},c.bg,1,1.4f);
    }else downloadSymbol(g,corner,.98f,selected?c.deep:c.muted,.9f);
   }else if(selected){
    V p{r.right-14,r.top+14};g.dot(p,7.25f,c.ink);
    g.path({p+V{-3.f,-.1f},p+V{-.65f,2.33f},p+V{3.42f,-2.03f}},c.bg,1,1.36f);
   }
  }
  g.unclip();
  if(PartnerStrip::total<2)return;
  for(int op:{PrevPage,NextPage}){
   bool hot=hover==op,down=hot&&pressed==op;
   V p=middle(box(op));float sign=op==NextPage?1.f:-1.f;
   g.dot(p,down?13.f:15.f,hot?c.track:c.cell);
   float x=sign*(down?1.99f:2.36f),y=down?4.f:4.85f;
   g.path({p+V{-x,-y},p+V{x,0},p+V{-x,y}},hot?c.ink:c.gray,1,2.12f);
  }
  if(PartnerStrip::total<=8){
   for(int i=0;i<PartnerStrip::total;i++){
    float u=(i==pages.page?pages.travel():i==pages.from?1-pages.travel():0.f);
    V p{W*.5f+(i-(PartnerStrip::total-1)*.5f)*15,438.f};
    g.fill(around(p,2.15f+u*3.46f,2.15f),blend(c.off,c.gray,u),1,2.15f);
   }
  }
 }
 void slider(Paint& g,int key,const wchar_t* title,const wstring& label,float v,const Palette& c){
  R r=box(key);g.text(title,{r.left,458},14.3f,c.ink,1,Paint::Medium);
  g.text(label,{r.right,458},14.f,c.gray,1,Paint::Number,1);
  float x=mix(r.left+7,r.right-7,v),y=middle(r).y;
  g.fill(rect(r.left,y-2.5f,width(r),5),c.track,1,2.5f);
  g.fill(rect(r.left,y-2.5f,x-r.left,5),c.ink,1,2.5f);
  V p{x,y};if(hover==key||pressed==key)g.dot(p,13,c.ink,.095f);
  g.dot(p+V{0,1.0f},8.7f,Black,.13f);g.dot(p,8.5f,c.ink);
  g.dot(p,5.8f,c.accent);
 }
 void toggle(Paint& g,int key,int idx,const wchar_t* text,const Palette& c){
  R r=box(key);float u=switches[idx],y=middle(r).y;
  auto b=rect(r.left,y-9,32,18);if(hover==key)g.fill(inset(b,-3.3f),c.ink,.065f,12);
  g.fill(b,blend(c.off,c.ink,u),1,9);
  V pin{mix(r.left+9,r.left+23,u),y};
  g.dot(pin,6.35f,blend(White,c.bg,u));
  g.text(text,{r.left+43,y-.25f},13.35f,c.ink,1,Paint::Medium);
 }
 void footer(Paint& g,const Palette& c){
  g.line({24,557.5f},{696,557.5f},c.outline);
  bool hovering=hover==Apply;
  R r=box(Apply);if(pressed==Apply&&hovering)r=inset(r,1.05f);
  V b=middle(r);C fill=c.ink;
  g.fill(r,hovering?blend(fill,c.accent,.12f):fill,1,13);
  V pos=b-V{62,0};
  if(active){for(float d:{-1.f,1.f})g.line(pos+V{3.f*d,-5.3f},pos+V{3.f*d,5.3f},c.bg,1,2.38f,true);}
  else arrowGlyph(g,pos,c.bg,1.12f);
  g.text(active?L"暂停桌面指针":replacing?L"退出旧版并启用":L"启用桌面指针",{b.x+12,b.y-.5f},15.5f,c.bg,1,Paint::Title,.5f);
  if(hover>=Quick&&hover<=QuickEnd){
   int i=Count+hover-Quick;
   g.text(wstring(packs.update(i)?L"点击更新  ·  ":L"下载并使用  ·  ")+themes[i].cn,{25,596},13.8f,c.ink,1,Paint::Medium);return;
  }
  if(toastAge>0){g.text(toast,{25,596},13.8f,c.ink,min(1.f,toastAge*6),Paint::Medium);return;}
  g.dot({31,596},4.1f,active?0x2bb778:c.muted);
  float x=45;
  if(placeholder()&&!replacing){
   g.text(wstring(active?L"桌面伙伴  ·  ":L"当前伙伴  ·  ")+themes[cfg.theme].cn,{x,596},13.35f,c.gray,1,Paint::Medium);
   return;
  }
  g.text(active?L"桌面已启用":L"仅在此处预览",{x,596},13.35f,c.gray,1,Paint::Medium);
  if(replacing){
   g.line({152.5f,588},{152.5f,604},c.outline);
   g.text(L"旧版正在运行，切换后沿用当前设置",{170,596},13.35f,c.gray,1,Paint::Medium);
  }else if(hotkeyWorks){
   g.line({152.5f,588},{152.5f,604},c.outline);
   g.text(L"快捷开关",{174,596},13.35f,c.gray,1,Paint::Medium);
   g.fill(rect(241,583,124,26),c.cell,1,7);
   g.text(hotkey,{303,595.5f},13,c.gray,1,Paint::Number,.5f);
  }
 }
 void render(Paint& g){
  const auto c=palette(selected(),cfg.night);
  g.clear(c.bg,1);title(g,c);preview(g,c);gallery(g,c);
  slider(g,SizeBar,L"伙伴大小",std::to_wstring(cfg.size)+L" px",float(cfg.size-Smallest)/(Biggest-Smallest),c);
  slider(g,StrengthBar,L"跟随速度",std::to_wstring(cfg.power)+L"%",cfg.strength(),c);
  slider(g,DistanceBar,L"指针间距",L"+"+std::to_wstring(cfg.distance)+L" px",float(cfg.distance)/MaxDistance,c);
  toggle(g,ToggleOutline,0,L"白色描边",c);toggle(g,ToggleEffects,1,L"互动特效",c);
  toggle(g,ToggleAutoFade,2,L"自动透明",c);toggle(g,ToggleKeep,3,L"保留系统指针",c);
  toggle(g,ToggleLogin,4,L"登录时自动启用",c);
  footer(g,c);
  bool hidden=focus>=First&&focus<=Last&&(!pages.includes(focus-First)||pages.moving());
  if(keyboard&&focus&&!hidden&&((focus!=GetPack&&focus!=RemovePack)||allow(focus)))g.frame(inset(box(focus),-3.5f),0x468cf5,1,1.7f,12);
 }
};
}
