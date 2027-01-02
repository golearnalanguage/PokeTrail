#include "sandbox.hpp"
#include "tracking.hpp"
#include "reel.hpp"
#include "study.hpp"
#include "trials.hpp"
#include "studio.hpp"
#include "check.hpp"
#include <fcntl.h>
#include <io.h>
#include "strokes.hpp"
#include "realtime.hpp"
#include "vertical.hpp"
#include "flow.hpp"
#include "scenes.hpp"
#include "exercise.hpp"
#include "settlecheck.hpp"
#include "gesturescheck.hpp"
#include "freehand.hpp"
#include "inkcheck.hpp"
#include "releasecheck.hpp"
#include "readingcheck.hpp"
#include "layercheck.hpp"
#include "taskbarcheck.hpp"
#include "menucheck.hpp"
#include "busycheck.hpp"
#include "phasecheck.hpp"
#include "revision.hpp"
#include "highlights.hpp"
#include "polish.hpp"
#include "continuity.hpp"
using namespace trail;
// Test model-space eyelids under diagonal held turns. The fish texture
// has no eyelid joints, so only the five articulated faces are measured.
inline void faceQA(){
 for(int id=0;id<Karp;id++){
  int overlap=0,worst=0,total=0;
  float nearest=100,when=0,below=0,farAway=0,yaw=0;
  auto& rig=model(id);
  for(int sign:{-1,1})for(int test=0;test<2;test++){
   Pet m;m.cfg.theme=id;m.cfg.size=83;m.reset({540,440});m.event(Event::Down);
   for(int k=1;k<301;k++){
    float f=k/300.f,a=tau*f;
    V offset{cos(a)*142,sin(a)*98*sign};
    V goal=V{398,440}+offset;
    if(test)goal=V{398,440}+dir(a*sign)*47;
    m.advance(goal,1/120.f);
    if(k<36)continue;
    Mat bones[maxBones];
    auto& v=m.view;
    rig.skin(m.rig.pose,bones,v.headYaw,v.tailYaw,v.tailLift,v.detail);
    float dist=1000;int n=0;
    for(auto& vert:rig.vertices){
     if(rig.bones[vert.bone[0]].tag!=2)continue;
     Vec val{};
     for(int j=0;j<4&&vert.w[j];j++)val+=bones[vert.bone[j]].point(vert.pos)*vert.w[j];
     dist=min(dist,(projected(val,m)-m.tip).len());n++;
    }
    if(dist<nearest){nearest=dist;when=f;yaw=v.yaw;below=(m.tip.y-m.anchor.y)/83;farAway=(m.tip.x-m.anchor.x)/83;}
    if(dist<5&&cos(v.yaw)>-.47f)overlap++;
    worst=n;total++;
   }
  }
  require(worst>0&&overlap*50<total,"marker repeatedly over a visible eyelid");
  printf("eyelids #%d verts %d, close %d/%d min %.2f phase %.2f yaw %.1f offset %.2f / %.2f\n",id,worst,overlap,total,nearest,when,yaw/rad,farAway,below);
 }
}
inline void seamQA(){
 for(int id=0;id<Count;id++){
  Pet m;m.cfg.theme=id;m.cfg.size=92;m.screen=rect(5,31,290,214);
  float hz=2*loopRate;
  Trim phase=alignLoop(m,hz);vector<V> pts,pre,last;vector<int> tags;
  auto dist=[](const vector<V>& a,const vector<V>& b){
   float worst=0,norm=0;
   for(int i=0;i<int(a.size());i++){
    float l=(a[i]-b[i]).len();worst=max(worst,l);norm+=l*l;
   }
   return sqrt(norm/a.size());
  };
  for(int n=0;n<=2*loopFrames;n++){
   reelStep(m,n,hz,0,true,phase);
   if(n==0||n==2*loopFrames){
    if(n==0)landmarks(m,pts,tags);else landmarks(m,last,tags);
    printf("seam #%d n%d t%.3f idle%.3f act%d flip%d life%d yaw%.4f pos%.1f/%.1f g%.3f fly%.3f age%.3f\n",
       id,n,m.time,m.idle,int(m.anim.type),int(m.life.side),m.life.turn,m.view.yaw,m.anchor.x,m.anchor.y,m.gait,m.fly,m.nap);
   }
   if(n==2*loopFrames-2)landmarks(m,pre,tags);
  }
  require(dist(pts,last)<.04f,"loop pose mismatch");
  printf("   match %.5f vs adjacent %.3f transition %.3f\n",dist(pts,last),dist(pre,last),dist(pre,pts));
 }
}
void study(int code,float stamp,const wchar_t* path){
 Paint g;Surface s;s.create(g,1260,730);
 g.begin();g.clear(0xffffff,1);
 Body body;
 for(int i=0;i<6;i++){
  int row=i/3,col=i%3;
  V c{210.f+420*col,165.f+365*row};auto& t=themes[i];
  g.fill(around(c+V{0,17.5f},210,182.5f),t.paper);
  Pose pose;model(i).sample(pose,code,stamp);
  View v;v.yaw=-t.standYaw*rad;v.rim=4;
  body.render(i,pose,v,242);body.draw(g,c,0);
  g.fill(rect(c.x-210,c.y+115,420,85),0x22232a);
  for(int q=0;q<3;q++){
   v.rim=1.75f;v.yaw=(q-1)*rad*t.movingYaw;
   body.render(i,pose,v,63);body.draw(g,{c.x+(q-1)*130,c.y+158},q+1);
  }
  printf("%03d %d x %d\n",t.dex,body.W,body.H);
 }
 check(g.end());snap(path,s);
}
int wmain(int argc,wchar_t** argv){
 if(argc==4&&!wcscmp(argv[1],L"--restore-on-exit"))return watchCursor(wcstoul(argv[2],nullptr,10),wcstoul(argv[3],nullptr,10));
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);int rc=0;
 try{
  double t=seconds();library.load();fprintf(stderr,"Load %.1fms\n",(seconds()-t)*1000);
  if(argc>1&&wstring(argv[1])==L"shell")shellCheck();
  else if(argc>1&&wstring(argv[1])==L"continuity")continuityQA();
  else if(argc>1&&wstring(argv[1])==L"release"){thresholdQA();sustainedQA();parkingQA();spacingQA();transientQA();versionQA();}
  else if(argc>1&&wstring(argv[1])==L"parking")parkingQA();
  else if(argc>1&&wstring(argv[1])==L"gap")spacingQA();
  else if(argc>1&&wstring(argv[1])==L"waiting")waitingQA();
  else if(argc>1&&wstring(argv[1])==L"updates")versionQA();
  else if(argc>1&&wstring(argv[1])==L"feed"){int latest=releases::fetch();printf("version feed %d\n",latest);require(latest==releases::current,"production update feed");}
  else if(argc>1&&wstring(argv[1])==L"sides"){angleSheet();vineCheck();}
  else if(argc>1&&wstring(argv[1])==L"sparks"){flashSheet();arcCheck();}
  else if(argc>1&&wstring(argv[1])==L"recovery")recoveryQA();
  else if(argc>1&&wstring(argv[1])==L"pins")edgeShapeQA();
  else if(argc>1&&wstring(argv[1])==L"boundary")edgeLatch();
  else if(argc>1&&wstring(argv[1])==L"latch")latchQA();
  else if(argc>1&&wstring(argv[1])==L"floor")floorQA();
  else if(argc>1&&wstring(argv[1])==L"focus")focusLoop(argc>2);
  else if(argc>1&&wstring(argv[1])==L"feature")featureFilm(false,argc>2);
  else if(argc>1&&wstring(argv[1])==L"featuregif")featureFilm(true,argc>2);
  else if(argc>1&&wstring(argv[1])==L"resize"){sizeStudioQA();edgeRolesQA();}
  else if(argc>1&&wstring(argv[1])==L"held"){heldAngles();gripSheet();}
  else if(argc>1&&wstring(argv[1])==L"explorer")explorerQA();
  else if(argc>1&&wstring(argv[1])==L"planes")planecheck::routeQA();
  else if(argc>1&&wstring(argv[1])==L"menu")menucheck::run();
  else if(argc>1&&wstring(argv[1])==L"interframe")taskbarcheck::travel();
  else if(argc>1&&wstring(argv[1])==L"hoverdpi")taskbarcheck::sweep();
  else if(argc>1&&wstring(argv[1])==L"taskbar")taskbarcheck::run();
  else if(argc>1&&wstring(argv[1])==L"cards")taskbarcheck::siblings();
  else if(argc>1&&wstring(argv[1])==L"thumbnail")thumbnailQA();
  else if(argc>1&&wstring(argv[1])==L"stream")streamQA();
  else if(argc>1&&wstring(argv[1])==L"flicker"){flickerReport();readingQA();trayQA();}
  else if(argc>1&&wstring(argv[1])==L"morph")morphPixelsQA();
  else if(argc>1&&wstring(argv[1])==L"panel")panelOrbitQA();
  else if(argc>1&&wstring(argv[1])==L"tumble")tumbleReel(argc>2);
  else if(argc>1&&wstring(argv[1])==L"overlay")tumbleOverlayQA();
  else if(argc>1&&wstring(argv[1])==L"compare"){twoWaysQA();landingSheet();}
  else if(argc>1&&wstring(argv[1])==L"other")unrelatedQA();
  else if(argc>1&&wstring(argv[1])==L"demo")demoQA();
  else if(argc>1&&wstring(argv[1])==L"winding")windingQA();
  else if(argc>1&&wstring(argv[1])==L"hand")freehandQA();
  else if(argc>1&&wstring(argv[1])==L"seam"){seamQA();faceQA();}
  else if(argc>1&&wstring(argv[1])==L"quiet")quietQA();
  else if(argc>1&&wstring(argv[1])==L"steps"){shellQA();stepQA();}
  else if(argc>1&&wstring(argv[1])==L"play")playQA();
  else if(argc>1&&wstring(argv[1])==L"interrupt")interruptQA();
  else if(argc>1&&wstring(argv[1])==L"orbit")orbitQA();
  else if(argc>1&&wstring(argv[1])==L"hold")holdQA();
  else if(argc>1&&wstring(argv[1])==L"stop")settlingQA();
  else if(argc>1&&wstring(argv[1])==L"phase")phaseQA();
  else if(argc>1&&wstring(argv[1])==L"hero")heroQA();
  else if(argc>1&&wstring(argv[1])==L"kicks")kicksQA();
  else if(argc>1&&wstring(argv[1])==L"ink"){inkBoard();inkQA();}
  else if(argc>1&&wstring(argv[1])==L"board")board14(argc>2?_wtoi(argv[2]):0);
  else if(argc>1&&wstring(argv[1])==L"motor")wheelQA();
  else if(argc>1&&wstring(argv[1])==L"race")sprintQA();
  else if(argc>1&&wstring(argv[1])==L"mixed")switchingQA();
  else if(argc>1&&wstring(argv[1])==L"poses")poses14(argc>2?_wtoi(argv[2]):0);
  else if(argc>1&&wstring(argv[1])==L"circle")circleReport();
  else if(argc>1&&wstring(argv[1])==L"vertical"){verticalQA();dragQA();}
  else if(argc>1&&wstring(argv[1])==L"daily")everydayRuntime();
  else if(argc>1&&wstring(argv[1])==L"realtime")realtime();
  else if(argc>1&&wstring(argv[1])==L"strokes")strokes();
  else if(argc>1&&wstring(argv[1])==L"day")dailyFilm(argc>2&&wstring(argv[2])==L"old",argc>2&&wstring(argv[2])==L"snaps");
  else if(argc>1&&wstring(argv[1])==L"flow")flowQA(argc>2?_wtoi(argv[2]):2);
  else if(argc>5&&wstring(argv[1])==L"trace")describe(_wtoi(argv[2]),_wtoi(argv[3]),float(_wtof(argv[4])),float(_wtof(argv[5])),argc>6?_wtoi(argv[6]):120);
  else if(argc>1&&wstring(argv[1])==L"cadence")cadenceTest();
  else if(argc>1&&wstring(argv[1])==L"handoff")handoff();
  else if(argc>1&&wstring(argv[1])==L"joints")boneReport();
  else if(argc>1&&wstring(argv[1])==L"first")startQA();
  else if(argc>1&&wstring(argv[1])==L"precision"){pivotQA();exits();circleSheet();}
  else if(argc>1&&wstring(argv[1])==L"audit")media(argc<=2,false,true);
  else if(argc>1&&wstring(argv[1])==L"media"){media(true,true);media(false,true);}
  else if(argc>1&&wstring(argv[1])==L"loop")media(true,false);
  else if(argc>1&&wstring(argv[1])==L"film")media(false,false);
  else if(argc>1&&wstring(argv[1])==L"qa"){motionQA();cursorQA();windowQA();}
  else if(argc>1&&wstring(argv[1])==L"edges")edgeQA();
  else if(argc>1&&wstring(argv[1])==L"drive")driveReport();
  else if(argc>1&&wstring(argv[1])==L"tracking")trackingQA();
  else if(argc>1&&wstring(argv[1])==L"bearings")bearings();
  else if(argc>1&&wstring(argv[1])==L"physics")motionQA();
  else if(argc>1&&wstring(argv[1])==L"studio"){
   gestures();
   Paint g;Surface surf;Studio u;
   float size=argc>2?float(_wtof(argv[2])):1.f;
   surf.create(g,int(W*size),int(H*size));
   for(int i=0;i<9;i++){
    u.replacing=i==8;
    u.cfg.theme=i%6;u.cfg.night=i==7||i%2==1;
    if(i>=6&&i!=8){u.point({332,184});u.tick(.22f);}
    u.tick(.08f);g.begin(size);u.render(g);check(g.end());
    snap((L"../checks/ui"+std::to_wstring(i)+L".png").c_str(),surf);
   }
  }else if(argc>1&&wstring(argv[1])==L"trial")trial();
  else if(argc>1&&wstring(argv[1])==L"gallery")gallery();else study(argc>1?_wtoi(argv[1]):0,argc>2?float(_wtof(argv[2])):0,argc>3?argv[3]:L"../checks/study.png");
 }catch(const std::exception& e){fprintf(stderr,"FAIL %s\n",e.what());rc=1;}
 CoUninitialize();return rc;
}
