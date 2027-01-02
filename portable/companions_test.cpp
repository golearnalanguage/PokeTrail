// Headless test for the same portable rendering path used by AppKit.
// Arguments are pre-validated, decompressed original .ptm files and
// optional .rig build outputs, in species order. No macOS UI is needed.
#include "hero.hpp"
#include <cstdio>
#include <cstdlib>
using namespace trail;
static void verify(bool ok){
 if(!ok){std::fprintf(stderr,"invalid portable scene\n");std::exit(3);}
}
static vector<BYTE> read(const char* name){
 FILE* f=fopen(name,"rb");verify(f!=nullptr);fseek(f,0,SEEK_END);
 long n=ftell(f);verify(n>0&&n<12000000);rewind(f);
 vector<BYTE> items(n);verify(fread(items.data(),1,n,f)==size_t(n));
 fclose(f);return items;
}
static int inspected=0;
// A single five-pointed star has one outer contour and one inset
// fill, both with ten alternating vertices and the same centre.
static bool meteor(const Paint& canvas){
 int layers=0;V first{};
 for(auto& op:canvas.ops)if(op.code==Fill&&op.count==10&&op.alpha>.1f){
  V p{};const V* v=canvas.vertices.data()+op.offset;
  for(int j=0;j<10;j++)p+=v[j]*.1f;
  for(int j=0;j<10;j+=2)verify((v[j]-p).len()>1.8f*(v[j+1]-p).len());
  if(layers++)verify((p-first).len()<.01f);
  first=p;
 }
 verify(layers==0||layers==2);return layers==2;
}
static void inspect(const Paint& canvas){
 verify(canvas.w>10&&canvas.h>10&&canvas.w<1600&&canvas.h<1600&&canvas.image);
 bool seen=false;
 for(auto& op:canvas.ops){
  if(op.code==Sprite)seen=true;
  verify(abs(op.x)<8000&&abs(op.y)<8000&&op.alpha>=0&&op.alpha<=1);
  verify(op.offset+op.count<=canvas.vertices.size());
 }
 verify(seen);inspected++;
}
int main(int argc,char** argv){
 if(argc!=Total+1)return 1;
 for(int i=0;i<Count;i++){
  auto raw=read(argv[i+1]);verify(readModel(i,raw.data(),unsigned(raw.size())));
 }
 Showcase stage;LiveScene live;
 std::weak_ptr<const Rig> last;
 for(int i=0;i<Total;i++){
  library.active.reset();verify(last.expired());
  if(optional(i)){
   auto raw=read(argv[i+1]);auto item=std::make_shared<Rig>();
   item->load(i,raw.data(),raw.size());library.active=item;last=item;
  }
  for(float dpi:{1.f,2.f}){
   constexpr float step=1.f/60;
   stage.id=-1;
   for(int j=0;j<158;j++){
    int state=j==3?1:j>10&&j<55?2:j>=60&&j<105&&j%4==0?4:0;
    stage.show(i,136*dpi,step,sin(j*.05f),cos(j*.03f),state);
    if(!(j%3))inspect(stage.canvas);
    verify(stage.id==i);
   }
   // Exercise long idle effects in the actual portrait path. At both
   // backing scales, the play gesture must survive a previous scroll.
   bool seenPlay=false,seat=false,star=false;
   for(int j=0;j<108;++j){
    stage.show(i,136*dpi,1.f/24,0,0,0);
    if(stage.gestures.active()&&stage.gestures.kind==IdleGestures::Play)seenPlay=true;
    inspect(stage.canvas);
    if(i==Eevee&&stage.gestures.seated()>.999f)seat=true;
    if(i==Jirachi&&meteor(stage.canvas))star=true;
   }
   if(IdleGestures::pairedPlay(i)){
    verify(i==Eevee?seat:star);
    // Reset only the displayed portrait. The next beat must still be
    // the original bow / sparkle, including on a Retina backing scale.
    stage.id=-1;bool old=false;
    for(int j=0;j<150;++j){
     stage.show(i,136*dpi,1.f/24,0,0,0);
     const auto& g=stage.gestures;
     if(g.active()&&g.kind==IdleGestures::Play){
      verify(!g.sitting&&!g.wishing);
      if(i==Jirachi)verify(!meteor(stage.canvas));
      old=true;
     }
     if(j%6==0)inspect(stage.canvas);
    }
    verify(old);
   }
   verify(seenPlay&&!stage.rotation.active());
   if(i==Snivy){
    for(int mode=0;mode<3;mode++){
     int peak[]={-1,-1};
     for(int frame=0;frame<57;frame++){
      int state=frame==0?(mode==2?16:1):(mode==1&&frame==7?1:0);
      stage.show(i,136*dpi,step,0,0,state);
      inspect(stage.canvas);
      for(int k=0;k<2;k++)
       if(stage.attack.side[k].reach.x>.95f&&peak[k]<0)peak[k]=frame;
     }
     verify(peak[0]>=0&&!stage.attack.active());
     verify(mode==0?peak[1]<0:mode==1?peak[1]>peak[0]+9:peak[0]==peak[1]);
    }
   }
   R desktop=rect(-1400,-900,1400,900);
   live.pet.screen=desktop;live.pet.cfg.distance=MaxDistance;live.reset(i,-400,-310,62);
   for(int j=0;j<278;j++){
    V at{-650+205*sin(j*.033f),-360+133*cos(j*.02f)};
    if(j==10||j==30||j==115||j==125)live.input(0,0,at.x,at.y);
    if(j==13||j==95||j==118||j==129)live.input(1,0,at.x,at.y);
    if(j==202||j==205||j==211)live.input(6,1,at.x,at.y);
    int pin=j>=141&&j<175?8:j>=250?1:0;
    live.frame(at,step,desktop,7,pin,62,56,dpi);
    verify(live.pet.id==i&&(live.pet.tip-at).len2()==0);inspect(live.canvas);
   }
   V stop{-500,-430};
   live.reset(i,stop.x,stop.y,50);
   bool skill=false;seat=star=false;
   for(int j=0;j<258;j++){
    live.frame(stop,1.f/24,desktop,7,0,50,56,dpi);
    verify((live.pet.tip-stop).len2()==0);inspect(live.canvas);
    if(live.pet.view.play.weight>.5f||live.pet.breath.active())skill=true;
    if(i==Eevee&&live.pet.gestures.seated()>.999f)seat=true;
    if(i==Jirachi&&meteor(live.canvas))star=true;
   }
   verify(skill&&live.pet.nap>0);
   if(IdleGestures::pairedPlay(i)){
    verify(i==Eevee?seat:star);
    // Move out of a seated nap, then wait long enough for a second
    // gesture. A second wish or sit is a broken rotation.
    bool old=false;
    stop+=V{-161,23};
    for(int j=0;j<170;j++){
     live.frame(stop,1.f/24,desktop,7,0,50,56,dpi);
     const auto& g=live.pet.gestures;
     if(j>34&&live.pet.view.play.weight>.7f){
      verify(!g.sitting&&!g.wishing);
      if(i==Jirachi)verify(!meteor(live.canvas));
      old=true;
     }
     if(j%6==0)inspect(live.canvas);
    }
    verify(old);
   }
  }
  printf("Portable %d OK\n",themes[i].dex);fflush(stdout);
 }
 library.active.reset();verify(last.expired());
 printf("PASS %d validated frames at 1x and 2x\n",inspected);
}
