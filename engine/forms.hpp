#pragma once
#include "rig.hpp"
namespace trail {
// Pose authoring for the supplied rigs. Corrections are expressed in
// model coordinates, then baked to joint-local quaternions once at startup.
// This keeps the parent-child chain intact during a partial tuck or a kick.
struct PoseEditor {
 const Rig& m;Pose q{};
 Mat w[maxBones];Quat r[maxBones];
 explicit PoseEditor(const Rig& model):m(model){
  m.sample(q,0,0);solve();
 }
 static Quat inverse(Quat a){return {-a.x,-a.y,-a.z,a.w};}
 static Quat rotor(float x,float y,float z,float theta){
  float a=rad*theta*.5f,s=sin(a);return {x*s,y*s,z*s,cos(a)};
 }
 void solve(){
  for(int j=0;j<m.nb;j++){
   int p=m.bones[j].parent;
   Mat a=Mat::local(q[j]);w[j]=p<0?a:w[p]*a;r[j]=p<0?q[j].rot:r[p]*q[j].rot;
  }
 }
 Vec pivot(int j)const{return w[j].point({});}
 void rotate(int j,Quat delta){
  int parent=m.bones[j].parent;
  if(parent>=0)delta=inverse(r[parent])*delta*r[parent];
  q[j].rot=delta*q[j].rot;solve();
 }
 void bend(int j,float pitch,float roll=0,float yaw=0){
  rotate(j,rotor(0,0,1,yaw)*rotor(0,1,0,roll)*rotor(1,0,0,pitch));
 }
 void place(int j,Vec at){
  int parent=m.bones[j].parent;
  Vec d=at-pivot(j);
  auto& p=w[parent];
  auto local=[&](Vec e){Vec b=p.normal(e);return b.dot(d)/max(1.e-12f,b.dot(b));};
  q[j].pos+=Vec{local({1,0,0}),local({0,1,0}),local({0,0,1})};solve();
 }
 void point(int j,Vec from,Vec to){
  Vec a=from.unit(),b=to.unit();
  Vec c={a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
  float half=sqrt(max(.000001f,.5f*(1+a.dot(b))));
  c=c*(.5f/half);rotate(j,{c.x,c.y,c.z,half});
 }
 void lead(int j,int child,Vec at){point(j,pivot(child)-pivot(j),at-pivot(j));}
 void shrink(int j,float amount){q[j].scale=q[j].scale*amount;solve();}
 void closed(){m.sample(q,281,.29f,1,2);solve();}
 Vec restore(Mat src,int j,Vec p){
  Vec n=(p-src.point({})).unit();
  auto k=[&](Vec axis){return src.normal(axis).unit().dot(n);};
  return w[j].normal({k({1,0,0}),k({0,1,0}),k({0,0,1})});
 }
 void pika(){
  Mat original=w[55];
  closed();
  bend(3,11);bend(4,16);bend(5,19);
  // Feet towards the belly, forepaws on the knees. Ears fold back
  // individually, leaving the black tips visible over the crown.
  bend(44,-40);bend(45,-18);bend(49,-18);
  bend(47,-8);bend(51,-8);
  bend(37,-40,0,12);bend(41,-40,0,-12);
  bend(38,-29);bend(42,-29);
  bend(6,-82,-5);bend(9,-85,5);
  bend(7,-26);bend(10,-23);bend(8,-18);bend(11,-16);
  // The zig-zag tail wraps up the back to meet the ears.
  lead(53,54,{.016f,.154f,.146f});
  lead(54,55,{.015f,.152f,.263f});
  Vec end=restore(original,55,{.244f,.271f,.304f});
  point(55,end,{-.016f,-.111f,.194f});
 }
 // Bake a two-link reach into joint space. The knees keep the original
 // ankles and sole orientations while the hips sit back; the same solve
 // keeps the two hands on opposite sides of the marker.
 void reachPair(int j,Vec target,Vec pole){
  Vec a=pivot(j),b=pivot(j+1),c=pivot(j+2),ray=(target-a).unit();
  float u=(b-a).len(),v=(c-b).len();
  float d=clamp((target-a).len(),abs(u-v)+.0001f,u+v-.0001f);
  float t=(u*u-v*v+d*d)/(.00001f+2*d);
  Vec bend=(pole-ray*pole.dot(ray)).unit();
  lead(j,j+1,a+ray*t+bend*sqrt(max(0.f,u*u-t*t)));
  lead(j+1,j+2,a+ray*d);
 }
 void grasp(float curl,bool edge=false){
  Vec foot[]={pivot(39),pivot(43)};
  Quat sole[]={r[39],r[43]};
  place(2,pivot(2)+Vec{0,.007f,-.027f});
  for(int k=0;k<2;k++){
   int j=37+4*k;
   reachPair(j,foot[k],{k?-.17f:.17f,-1,0});
   rotate(j+2,sole[k]*inverse(r[j+2]));
  }
  bend(3,edge?22.f:43.f);bend(4,edge?12.f:21.f);
  bend(5,edge?-36.f:-18.f);bend(6,edge?-26.f:-22.f);
  bend(45,12);bend(46,8);bend(48,-8);
  if(edge){
   // A higher line of sight clears the knuckles as the hands go
   // over the top or bottom edge. The flame still reads in plan view.
   lead(45,46,{.043f,.161f,.087f});
   lead(46,47,{.102f,.219f,.092f});
   lead(47,48,{.160f,.273f,.119f});
   lead(48,49,{.186f,.331f,.138f});
   lead(49,50,{.184f,.382f,.184f});
   lead(50,51,{.153f,.441f,.201f});
   lead(51,52,{.106f,.498f,.213f});
  }
  for(int j:{14,25}){
   float s=j==14?1.f:-1.f;
   lead(j,j+1,edge?Vec{s*.048f,-.131f,.230f}:Vec{s*.070f,-.143f,.157f});
   shrink(j+1,edge?1.125f:1.12f);
   reachPair(j+1,edge?Vec{s*.037f,-.238f,.197f}:Vec{s*(.084f-.036f*curl),-.176f,.064f},
             {s*.95f,.22f,0});
   Vec u=(pivot(j+6)+pivot(j+8)+pivot(j+10))*(1.f/3);
   point(j+3,u-pivot(j+3),edge?Vec{-s*.022f,-.056f,-.019f}:Vec{-s*(.003f+.020f*curl),-.036f,-.044f});
   for(int k=0;k<3;k++){
    int a=j+5+2*k;
    Vec t=pivot(a+1)-pivot(a);
    point(a,t,mix(t.unit(),Vec{-s*.64f,-.53f,-.55f},curl*.62f));
    bend(a+1,4*curl,s*7*curl,-s*13*curl);
   }
   bend(j+4,10*curl,0,-s*14*curl);
  }
 }
 void dragon(){
  closed();
  bend(3,14);bend(4,18);bend(5,16);bend(6,18);
  bend(36,-39);bend(37,-31);bend(41,-31);
  bend(39,-3);bend(43,-3);
  bend(15,-41,16,-42);bend(26,-41,-16,42);
  bend(16,-32);bend(27,-32);
  // Aim each segment separately so the root stays thick and the flame
  // sweeps over the shoulder instead of cutting across the face.
  lead(45,46,{.008f,.095f,.119f});
  lead(46,47,{.008f,.133f,.185f});
  lead(47,48,{.003f,.144f,.257f});
  lead(48,49,{0,.136f,.330f});
  lead(49,50,{0,.108f,.397f});
  lead(50,51,{-.007f,.058f,.448f});
  lead(51,52,{-.02f,-.026f,.485f});
  lead(52,53,{-.03f,-.118f,.50f});
 }
 void mew(){
  Mat original=w[41];
  closed();
  bend(3,8);bend(4,11);bend(5,8);bend(6,11);
  bend(26,-37);bend(27,-32);bend(31,-32);
  bend(29,-40,10);bend(33,-40,-10);
  bend(20,-48);bend(23,-48);
  bend(21,-34);bend(24,-34);
  // The tail is a tapered seven-link chain. Draw a halo from the back
  // towards the paws, leaving the tip outside the cheek in profile.
  shrink(35,.83f);
  lead(35,36,{-.011f,.088f,.262f});
  lead(36,37,{-.03f,.083f,.316f});
  lead(37,38,{-.04f,.044f,.374f});
  lead(38,39,{-.06f,-.018f,.416f});
  lead(39,40,{-.063f,-.08f,.43f});
  lead(40,41,{-.069f,-.148f,.41f});
  // Use the original end of the tail as a virtual final joint.
  auto tip=restore(original,41,{-.209f,.219f,.062f});
  point(41,tip,{-.047f,-.110f,-.145f});
 }
 // Resting poses in the animals' own skeleton space. One side takes
 // weight. The other folds in. Keep the weight-bearing side asymmetric
 // and lead long tails away from the floor before the hips touch it.
 void flop(int id,int sign){
  float s=float(sign);bool right=sign>0;
  auto limbs=[&](int a,int b,float first,float second,float spread){
   bend(a, right?first:second,spread);
   bend(b,!right?first:second,-spread);
  };
  if(id==Pika){
   bend(3,7,4*s);bend(4,3,-4*s);bend(5,-8,6*s,12*s);
   limbs(37,41,-16,-42,6);limbs(38,42,-15,-30,0);
   limbs(45,49,-7,-31,5);limbs(46,50,6,-5,0);limbs(47,51,4,14,0);
   bend(right?6:9,29,-21*s);bend(right?7:10,7,-12*s);
   bend(right?9:6,-15,-13*s);bend(right?10:7,8,7*s);
   Mat old=w[55];
   lead(53,54,{-s*.072f,.113f,.066f});
   lead(54,55,{-s*.155f,.130f,.101f});
   point(55,restore(old,55,{.244f,.271f,.304f}),{-s*.119f,.032f,.178f});
  }else if(id==Turtle){
   // The back of the shell carries the weight. Turn the neck toward
   // the visible cheek, let the jaw go slack, and fold both elbows in.
   bend(4,18.f);
   bend(3,2.5f,-6*s,39*s);
   int fore=right?15:21,other=right?21:15;
   lead(fore,fore+1,{s*.127f,-.110f,.199f});
   lead(fore+1,fore+2,{s*.091f,-.167f,.176f});
   lead(other,other+1,{-s*.124f,-.137f,.205f});
   lead(other+1,other+2,{-s*.065f,-.158f,.177f});
   limbs(27,31,-49,-29,-6);limbs(28,32,-7,-21,0);limbs(29,33,11,24,0);
   bend(other,0,-16*s,12*s);
   bend(right?27:31,25,-8*s,s);
   bend(right?31:27,4,0,-23*s);
   // Lay the base beside the shell. Roll the end independently so the
   // curled outer surface is visible without pressing it into the floor.
   // The first segment already leans sideways in the rest animation.
   bend(12,8,0,right?49.5f:-17.f);
   bend(13,-5,0,9*s);
   bend(14,-14,-31*s,14*s);
  }else if(id==Bulb){
   bend(3,6,0,6*s);bend(4,1,-4*s);bend(5,3,2*s,4*s);
   limbs(18,23,-51,-33,6);limbs(19,24,39,21,0);
   limbs(50,55,35,24,8);limbs(51,56,-25,-18,0);
  }else if(id==Ember){
   bend(3,8,-6*s);bend(4,6,5*s);bend(5,-4,4*s);bend(6,5,4*s,3*s);
   // Both elbows soften, one claw reaches the ground and the other
   // settles on the belly.
   for(int j:{14,25}){
    float k=j==14?1.f:-1.f;
    bool planted=k*s>0;
    lead(j,j+1,{k*.075f,-.079f,.284f});
    lead(j+1,j+2,{k*(planted?.121f:.093f),-.141f,planted?.257f:.231f});
    lead(j+2,j+3,{k*(planted?.126f:.037f),-.187f,planted?.230f:.222f});
    bend(j+3,9,0,-k*15);
   }
   limbs(37,41,-6,-39,8);limbs(38,42,5,14,0);limbs(39,43,7,27,0);
   lead(45,46,{-s*.063f,.183f,.087f});
   lead(46,47,{-s*.141f,.191f,.057f});
   lead(47,48,{-s*.215f,.182f,.066f});
   lead(48,49,{-s*.253f,.184f,.096f});
   lead(49,50,{-s*.277f,.155f,.141f});
   lead(50,51,{-s*.320f,.126f,.179f});
   lead(51,52,{-s*.371f,.136f,.255f});
  }else if(id==Mew){
   bend(3,10,4*s);bend(4,12,-4*s);bend(5,6,5*s);bend(6,-8,4*s,12*s);
   limbs(20,23,-18,-48,0);limbs(21,24,-16,-28,0);
   limbs(27,31,-39,-66,5);limbs(28,32,-17,-25,0);limbs(29,33,8,14,0);
   Mat old=w[41];
   lead(35,36,{-s*.085f,.141f,.221f});
   lead(36,37,{-s*.13f,.196f,.171f});
   lead(37,38,{-s*.183f,.196f,.114f});
   lead(38,39,{-s*.202f,.172f,.033f});
   lead(39,40,{-s*.180f,.11f,-.030f});
   lead(40,41,{-s*.121f,.043f,-.074f});
   point(41,restore(old,41,{-.209f,.219f,.062f}),{s*.08f,-.097f,.029f});
  }
  closed();
 }
 // An asymmetric tuck is a separate pose on the way up. The
 // recovering animal leads with the head and plants a forelimb.
 void rise(int id,int side){
  float s=float(side);
  if(id==Pika){
   bend(3,16,-5*s);bend(4,11,-6*s);bend(5,-14,5*s);
   bend(37,-14,-8);bend(41,-14,8);
   bend(45,-24);bend(49,-24);bend(46,29);bend(50,29);
   bend(6,-16);bend(9,-9);
  }else if(id==Turtle){
   bend(3,21,-7*s);bend(15,12);bend(21,9);
   bend(side>0?15:21,14,-12*s);
   bend(27,-32);bend(31,-32);bend(28,22);bend(32,22);
  }else if(id==Bulb){
   bend(3,4,0,6*s);bend(4,7,5*s);bend(5,-11,3*s);
   bend(18,-31);bend(23,-31);bend(19,27);bend(24,27);
   bend(50,18);bend(55,18);bend(51,-14);bend(56,-14);
  }else if(id==Ember){
   bend(3,14,-3*s);bend(4,14,-4*s);bend(5,6);bend(6,-17,6*s);
   bend(15,-9,21,-27);bend(26,-9,-21,27);
   bend(37,-34);bend(41,-34);bend(38,38);bend(42,38);
   bend(45,-9);
  }else if(id==Mew){
   bend(3,16);bend(4,9,4*s);bend(5,8);bend(6,-16);
   bend(27,-48);bend(31,-40);bend(29,-12);bend(33,-8);
   bend(20,-25);bend(23,-21);
  }
 }
 void kick(int side){
  // Two alternating kicks, with the hips moving only slightly.
  int leg=side>0?27:31;
  bend(26,-12);bend(3,-6);bend(6,6);
  bend(leg,-63,side*-12.f);bend(leg+1,-18);bend(leg+2,20);
  bend(20,15);bend(23,15);
 }
};
// Joint coordinates refer to the supplied rigs, in metres, +Z up.
// The approach, close, recovery and rollover each keep the same skeleton.
struct CompanionPosture:PoseEditor {
 using PoseEditor::PoseEditor;
 void take(int key,float phase,float weight=1){
  m.sample(q,key,phase,weight);solve();
 }
 void hold(float close){
  switch(m.id){
   case Piplup:{
    // Lean over the toes and open the flippers for balance.
    bend(3,16+9*close);bend(4,5+4*close);bend(5,5+4*close);
    bend(14,6-6*close);
    for(int i:{15,18}){
     float s=i==15?1.f:-1.f;
     lead(i,i+1,{s*.077f,.016f,.183f});
     lead(i+1,i+2,{s*.148f,.047f,.169f});
    }
    break;
   }
   case Eevee:{
    // Play bow. Reach with the front paws without lifting either heel.
    bend(3,13+7*close);bend(4,9+5*close);
    bend(5,4);bend(6,10-4*close);
    for(int i:{41,45}){
     float s=i==41?1.f:-1.f;
     reachPair(i,{.037f*s,-.111f-.021f*close,.022f},{.33f*s,1,0});
     bend(i+2,-15);
    }
    bend(8,-18,-9);bend(10,-16,9);
    bend(49,16);bend(50,9);bend(17,12-10*close);
    break;
   }
   case Jirachi:{
    take(461,.37f,.61f);bend(3,6);bend(5,4+3*close);
    for(int i:{39,45}){
     float s=i==39?1.f:-1.f;
     reachPair(i,{s*(.046f-.03f*close),-.098f,.034f},{s,0,-.38f});
    }
    for(int i:{50,56}){bend(i,17);bend(i+1,11);}
    break;
   }
   case Emolga:{
    // Each hand brings the connected edge of the membrane with it.
    take(461,.41f,.72f);bend(3,12);bend(4,6);bend(6,2+5*close);
    for(int i:{12,21}){
     float s=i==12?1.f:-1.f;
     reachPair(i,{s*(.054f-.028f*close),-.137f,.064f},{s,.13f,.23f});
    }
    bend(7,-13);bend(9,-18);bend(43,8);
    break;
   }
   case Snivy:
    take(461,.36f,.45f);bend(3,4);bend(4,-3);bend(5,6);
    bend(6,7+6*close);bend(21,-23);bend(24,-23);
    bend(58,11);bend(59,5);break;
   case Rowlet:
    // The round body tilts over two planted feet. The owl can still
    // track the marker with its face as the wings open behind it.
    bend(3,7+5*close);bend(4,18+12*close);bend(19,10-8*close);
    for(int i:{26,32}){
     float s=i==26?1.f:-1.f;
     bend(i,-17,-s*(10+8*close),s*15);
     bend(i+1,-25,-s*14);
    }
    break;
  }
 }
 // Build samples of a supported sit in the bind frame, in metres. The
 // front pads stay put while the hips tip back and each hind foot tucks
 // in turn. The reverse arc unfolds the legs before the next step.
 void sit(float t){
  const Vec origin=pivot(2);
  const Vec paw[]={pivot(43),pivot(47),pivot(55),pivot(59)};
  const Quat sole[]={r[43],r[47],r[55],r[59]};
  const Quat tail=r[49];
  float bow=sin(pi*t);
  place(2,mix(origin,{0,.016f,.0785f},t)+Vec{0,-.004f*bow,-.005f*bow});
  bend(2,-45*t);bend(3,-3*t);bend(4,6*t);
  bend(5,18*t+7*bow);bend(6,15*t+3*bow);
  bend(48,-9*t);
  for(int k=0;k<2;k++){
   float s=k?-1.f:1.f;
   int arm=41+4*k;
   reachPair(arm,paw[k],{.25f*s,1,0});
   rotate(arm+2,sole[k]*inverse(r[arm+2]));
   int leg=52+4*k;
   float step=smooth(.085f+.19f*k,.608f+.19f*k,t);
   Vec foot=mix(paw[2+k],{s*.056f,.011f,k?.0195f:.022f},step);
   foot.z+=.009f*sin(pi*step);
   Vec hock=pivot(leg+2)-pivot(leg+3);
   Vec aim=mix(Vec{0,k?.59f:.36f,1},Vec{-s*.42f,.94f,.16f},t).unit();
   Vec ankle=foot+aim*hock.len();
   reachPair(leg,ankle,{.91f*s,-1,-.34f});
   lead(leg+2,leg+3,foot);
   rotate(leg+3,sole[2+k]*inverse(r[leg+3]));
   bend(leg+3,0,0,s*19*t);
  }
  // Counter-rotate the tail so it sweeps out beside the hip.
  rotate(49,tail*inverse(r[49]));bend(49,13*t+14*bow,0,-26*t);
  bend(50,-9*t,0,-27*t);bend(51,-5*t);
 }
 // Meet just in front of the chest, palms facing in. Leave enough
 // space for the chin and the two hanging points of the headdress.
 void wish(){
  for(int j:{39,45}){
   float s=j==39?1.f:-1.f;
   reachPair(j,{s*.012f,-.043f,.071f},{.68f*s,0,-1});
   pointTip(j+2,{s*.001f,-.052f,.085f});
  }
 }
 void pointTip(int joint,Vec tip){
  Vec local{};float distance=0;
  for(const auto& v:m.vertices){
   if(v.bone[0]!=joint)continue;
   Vec p=m.bones[joint].inv.point(v.pos);
   if(p.len()>distance){local=p;distance=p.len();}
  }
  if(distance>.00001f)point(joint,w[joint].normal(local),tip-pivot(joint));
 }
 void tuck(){
  switch(m.id){
   case Piplup:{
    // Nod over the bib while keeping both eyes clear. Fold the flippers,
    // bring the webbed feet up and sweep the tail back over the rump.
    bend(3,3);bend(4,-5);bend(5,24);
    place(5,{0,-.003f,.127f});
    for(int j:{15,18}){
     float s=j==15?1.f:-1.f;
     lead(j,j+1,{s*.088f,-.015f,.119f});
     lead(j+1,j+2,{s*.087f,-.045f,.086f});
     pointTip(j+2,{s*.023f,-.104f,.089f});
    }
    for(int j:{32,37}){
     float s=j==32?1.f:-1.f;
     reachPair(j,{s*.046f,-.062f,.04f},{s*.25f,.14f,-1});
     lead(j+2,j+3,{s*.048f,-.106f,.075f});
    }
    lead(23,24,{0,.037f,.142f});lead(24,25,{0,.060f,.188f});
    pointTip(25,{0,.028f,.240f});
    return;
   }
   case Eevee:{
    // Round the spine with the neck relaxed. Paws curl under
    // the chest and the tail tip follows the backs of the ears.
    bend(3,-11);bend(4,16);bend(5,10);bend(6,11);
    place(6,{0,-.05f,.154f});
    for(int j:{8,10}){
     float s=j==8?1.f:-1.f;
     lead(j,j+1,{s*.074f,-.054f,.23f});
     pointTip(j+1,{s*.067f,.025f,.245f});
    }
    for(int j:{41,45}){
     float s=j==41?1.f:-1.f;
     reachPair(j,{s*.043f,-.074f,.054f},{s*.23f,1,.05f});
     bend(j+2,-26);
    }
    bend(48,-24);
    for(int j:{52,56}){
     float s=j==52?1.f:-1.f;
     reachPair(j,{s*.049f,.023f,.041f},{s*.17f,-1,.43f});
     lead(j+2,j+3,{s*.045f,-.031f,.022f});
    }
    lead(49,50,{0,.035f,.18f});
    lead(50,51,{0,-.012f,.235f});
    pointTip(51,{0,-.078f,.254f});
    return;
   }
   case Jirachi:
    take(461,.42f,.77f);bend(3,5);bend(5,-9);
    for(int j:{50,56}){bend(j,19);bend(j+1,10);bend(j+2,11);}
    return;
   case Emolga:
    take(100,.26f);bend(5,9);bend(7,-20);bend(9,-20);return;
   case Snivy:
    // Tail winds in from the leaf inward. Keep the leaf broad.
    take(461,.39f,.29f);
    bend(3,6);bend(4,8);bend(5,3);bend(6,-12);
    lead(58,59,{.025f,.143f,.092f});
    lead(59,60,{.108f,.147f,.11f});
    lead(60,61,{.21f,.085f,.162f});bend(61,4,-32,-73);
    return;
   case Rowlet:
    // Fan out both wings to balance an upright spin, talons tucked.
    bend(4,-5);bend(39,24);bend(48,24);
    bend(41,-28);bend(50,-28);
    bend(26,2,-15);bend(27,-12,-69);
    bend(32,2, 15);bend(33,-12, 69);
    return;
  }
 }
 void fallen(int side){
  float s=float(side);
  auto bendPair=[&](int a,int b,float first,float second,float out){
   bend(a,s>0?first:second,out);bend(b,s>0?second:first,-out);
  };
  switch(m.id){
   case Piplup:
    bend(3,8,-4*s);bend(5,-9,4*s,11*s);bend(14,7);
    bendPair(15,18,-28,15,16);bendPair(32,37,-18,-54,7);break;
   case Eevee:
    bend(3,5,7*s);bend(6,-8,-6*s,10*s);
    bendPair(8,10,-39,-13,-10);bendPair(41,45,-52,-26,6);
    bendPair(52,56,21,12,-5);bend(49,-18,-7*s,-26*s);bend(50,-15);break;
   case Jirachi:
    bend(3,11,4*s);bend(5,9,0,15*s);bendPair(39,45,-27,-55,6);
    for(int j:{50,56}){bend(j,-23,0,17*s);bend(j+1,-14,0,8*s);}
    break;
   case Emolga:
    bend(3,11);bend(6,-16,7*s,12*s);bendPair(7,9,-27,-5,-16);
    bendPair(12,21,-32,13,9);bendPair(30,36,-23,-45,8);
    bend(42,-15,0,-32*s);bend(43,-17);break;
   case Snivy:
    bend(3,12,0,7*s);bend(4,11,-8*s);bend(6,-13,9*s,14*s);
    bendPair(21,24,-24,-42,11);bendPair(52,55,-37,-11,8);
    bend(58,-8,0,-15*s);bend(59,-12,0,-12*s);bend(60,-18);break;
   case Rowlet:
    bend(4,-4,-8*s,24*s);bend(19,10);
    bendPair(26,32,18,-12,-12);bendPair(39,48,-56,-23,7);break;
  }
  closed();
 }
 void brace(int side){
  // Start the recovery with a push from the near limb.
  float s=float(side);
  switch(m.id){
   case Piplup:bend(3,21,-6*s);bend(5,-13);bend(side>0?15:18,-38);break;
   case Eevee:bend(3,17,-8*s);bend(6,-22);bend(41,-21);bend(45,-19);break;
   case Jirachi:bend(3,15);bend(5,-12);bend(side>0?39:45,-47);break;
   case Emolga:bend(3,26,-8*s);bend(6,-17);bend(12,-27);bend(21,-28);break;
   case Snivy:bend(3,22,5*s);bend(4,9);bend(6,-19);bend(59,13);break;
   case Rowlet:bend(4,19,6*s,-19*s);bend(26,5,-23);bend(32,5,23);break;
  }
 }
};
struct Forms{
 // Only the active companion owns these extra keys. They are rebuilt
 // with the other authored poses on a species or resource change.
 vector<Pose> quiet;
 void sit(Pose& q,float depth,float tail,int count)const{
  // Clamp the supports at both ends of the cubic. Ease into the
  // planted pose from any phase of the live standing/breathing loop.
  int last=int(quiet.size())-1;
  float u=(last+2)*depth-1,whole=floor(u),f=u-whole;
  float a=1-f,w[]={a*a*a/6,(4-6*f*f+3*f*f*f)/6,(1+3*f+3*f*f-3*f*f*f)/6,f*f*f/6};
  auto key=[&](int d)->const Pose&{return quiet[clamp(int(whole)+d,0,last)];};
  auto& k0=key(-1);auto& k1=key(0);auto& k2=key(1);auto& k3=key(2);
  // Keep the live tail in model space as the pelvis tilts. Mixing its
  // old local rotation directly with a folded hip makes the tip dive
  // first and whip upward just before the standing loop takes over.
  Quat swing=q[2].rot*q[48].rot*q[49].rot;
  float blend=smooth(0,.28f,depth);
  for(int j=0;j<count;j++){
   float weight=j>=49&&j<=51?tail:blend;
   if(j==49)q[49].rot=PoseEditor::inverse(q[2].rot*q[48].rot)*swing;
   q[j]=mix(q[j],periodic(k0[j],k1[j],k2[j],k3[j],w),weight);
  }
 }
 Pose ball{},kick[2]{},grasp[3]{},rest[2]{},rise[2]{},midStride{};
 // Keep each clip's forward lean and trailing pose. Damp only the
 // oscillation around that pose, independently of live steering.
 void addFlightMeans(const Rig& m){
  for(int code:{30,100}){
   Pose mean{};
   for(int k=0;k<16;k++)m.sample(mean,code,k/16.f,1.f/(k+1));
   quiet.push_back(mean);
  }
 }
 void build(int id){
  const auto& m=model(id);
  if(optional(id)){
   for(int j=0;j<2;j++){
    int side=j==0?-1:1;
    CompanionPosture reach(m);reach.hold(float(j));grasp[j]=reach.q;
    CompanionPosture restPose(m);restPose.fallen(side);rest[j]=restPose.q;
    CompanionPosture recovery(m);recovery.brace(side);rise[j]=recovery.q;
   }
   if(id==Eevee){
    constexpr int steps=10;
    quiet.resize(steps+1);
    m.sample(quiet[0],0,0);
    for(int k=1;k<=steps;k++){
     CompanionPosture seat(m);seat.sit(float(k)/steps);quiet[k]=seat.q;
    }
   }else if(id==Jirachi){
    CompanionPosture prayer(m);prayer.wish();quiet.push_back(prayer.q);
    // A relaxed reference for the ribbon chains, shared by the live
    // view and the portrait. Build it once with the active model.
    Pose calm;
    for(int k=0;k<16;k++)m.sample(calm,0,k/16.f,1.f/(k+1));
    quiet.push_back(calm);
    addFlightMeans(m);
   }else if(id==Emolga){
    for(int k=0;k<16;k++)m.sample(midStride,30,k/16.f,1.f/(k+1));
   }
   CompanionPosture roll(m);roll.tuck();ball=roll.q;
   return;
  }
  if(id!=Karp)for(int k=0;k<2;k++){
   PoseEditor p(m);p.flop(id,k?1:-1);rest[k]=p.q;
   PoseEditor a(m);a.rise(id,k?1:-1);rise[k]=a.q;
  }
  if(id<=Ember){
   for(int step=0;step<16;step++)m.sample(midStride,100,step/16.f,1.f/(step+1));
  }
  if(id==Pika||id==Ember||id==Mew){
   PoseEditor b(m);
   if(id==Pika)b.pika();
   if(id==Ember){
    b.dragon();
    for(int i=0;i<2;i++){PoseEditor a(m);a.grasp(float(i));grasp[i]=a.q;}
    PoseEditor high(m);high.grasp(1,true);grasp[2]=high.q;
   }
   if(id==Mew){
    b.mew();
    addFlightMeans(m);
   }
   ball=b.q;
   if(id==Mew)for(int j=0;j<2;j++){
    PoseEditor k(m);k.kick(j?1:-1);kick[j]=k.q;
   }
  }else m.sample(ball,0,0);
  if(id==Turtle)m.sample(ball,281,.39f,1,2);
 }
};
inline const Forms& forms(int id){
 // A single cached pose set per renderer. It never owns the rig.
#ifdef TRAIL_PORTABLE
 static
#else
 static thread_local
#endif
 struct Cache {int id=-1;uint32_t revision=0;Forms value; } cache;
 auto rev=model(id).revision;
 if(cache.id!=id||cache.revision!=rev){cache.value=Forms{};cache.value.build(id);cache.id=id;cache.revision=rev;}
 return cache.value;
}
inline void powerStride(int id,Pose& p,float effort){
 if(effort<.0001f||id>Ember)return;
 const auto& ref=forms(id).midStride;
 // Only extend the swing of the upper/lower limbs. Preserve animated
 // toes, ground contacts, the root and the proportions of the model.
 constexpr int leg[][8]={{45,46,49,50,37,38,41,42},{27,28,31,32,15,16,21,22},
                         {50,51,55,56,18,19,23,24},{37,38,41,42,15,16,26,27}};
 for(int j:leg[id])p[j].rot=mix(ref[j].rot,p[j].rot,1.f+.177f*effort);
}
}
