#pragma once
#include "ink.hpp"
#include "render.hpp"
namespace trail {
// The state is owned by the pointer, not a sequence of OS cursor handles.
// A program may alternate wait, working-in-background and arrow while
// pumping events. Bridge those gaps and reverse an unfinished morph in place.
struct Waiting {
 float age=0,missing=1,streak=0,phase=0,progress=0,velocity=0;
 bool busy=false;
 bool visible()const{return progress>.00001f;}
 float amount()const{return ease(sat(progress));}
 void advance(bool signal,bool ready,float dt){
  if(signal){
   missing=0;streak=min(.15f,streak+dt);
   if(streak>=.024f)busy=true;
  }else{
   missing=min(1.f,missing+dt);streak=0;
   if(missing>.077f)busy=false;
  }
  if(!busy&&!visible()){age=velocity=0;phase=-.75f;return;}
  age+=dt;
  float velocityGoal=busy&&ready?3.52f:-3.26f;
  // Exact integral of a first-order speed ramp, also on low-refresh screens.
  float before=velocity;
  velocity=follow(velocity,velocityGoal,39.f,dt);
  progress=sat(progress+velocityGoal*dt+(before-velocity)/39.f);
  if(progress==0||progress==1)velocity=0;
  phase=wrap(phase+dt*(6.83f+1.18f*sin(age*3.65f)+1.8f*(1-amount())));
 }
 // A single rounded, variable-width strip. Its two caps initially make
 // the original disk. The belly opens out around the exact click point,
 // and a thicker leading bead pulls a thin undulating tail behind it.
 static constexpr int divisions=46,cap=12,vertices=2*(divisions+cap);
 int contour(V p,V* points)const{
  float u=amount(),flow=age*3.65f;
  float span=u*(4.93f+.22f*sin(flow+.41f));
  float R=4.3f+2.46f*u+.39f*sin(pi*u);
  V center=p-dir(phase-.50f*span)*(R*(1-smooth(0,.845f,u)));
  V middle[divisions+1],normal[divisions+1];float width[divisions+1];
  for(int j=0;j<=divisions;j++){
   float f=float(j)/divisions,a=phase-span*(1-f);
   float wave=.32f*sin(2*a-flow)+.16f*cos(3*a+flow);
   float thickness=.83f+1.34f*ease(f)+.215f*sin(7.3f*f-flow)*sq(sin(pi*f))+.11f*sin(flow+2*f);
   normal[j]=dir(a);
   middle[j]=center+normal[j]*(R+u*wave);
   width[j]=mix(3.56f,thickness,u)+.18f*sin(pi*u);
  }
  int n=0;
  for(int j=0;j<=divisions;j++)points[n++]=middle[j]+normal[j]*width[j];
  for(int k=1;k<cap;k++)points[n++]=middle[divisions]+rot(normal[divisions],pi*k/cap)*width[divisions];
  for(int j=divisions;j>=0;j--)points[n++]=middle[j]-normal[j]*width[j];
  for(int k=1;k<cap;k++)points[n++]=middle[0]-rot(normal[0],pi*k/cap)*width[0];
  return n;
 }
 void paint(Paint& g,V p,C color)const{
  float u=amount();
  if(u<.001f){contact(g,p,3.87f,color);return;}
  V path[vertices];int n=contour(p,path);
  float dark=mix(1.1f,.78f,u),white=mix(1.1f,.95f,u);
  auto stroke=[&](float r,C c,float a){g.shape(path,n,c,a,2*r,false,true);};
  stroke(dark+white+.35f,0x16141c,.16f);
  stroke(dark+white,White,1);
  stroke(dark,0x30252d,1);
  g.shape(path,n,color,1,1,true);
 }
 void look(View& view,int id,float weight,float size,float& ground)const{
  if(weight<.001f)return;
  auto& d=view.detail;
  constexpr float rhythm[]={1.06f,.90f,.86f,.96f,.83f,1.18f,1.1f,1.02f,.819f,1.17f,.925f,.808f};
  constexpr float head[]={.44f,.48f,.28f,.40f,.47f,.085f,.47f,.57f,.34f,.49f,.403f,1.01f};
  // Look, hold, then check the opposite side. Shoulders and ears trail
  // the gaze. The second cycle mirrors the first without a phase seam.
  float t=age*rhythm[id];
  auto scan=[](float t){
   float x=cycle(t/8.16f)*2.f,sign=x<1?1.f:-1.f;
   float f=(x<1?x:x-1)*4.08f;
   return sign*(smooth(.015f,.38f,f)-1.94f*smooth(.88f,1.51f,f)+
               1.13f*smooth(2.14f,2.59f,f)-.19f*smooth(2.96f,3.44f,f));
  };
  float gaze=scan(t),body=scan(t-.14f),after=scan(t-.25f);
  float k=cycle(t/4.08f)*4.08f;
  float perk=at(k,.47f,.172f)+.78f*at(k,1.61f,.22f);
  float step=at(k,1.28f,.152f)+.72f*at(k,2.68f,.139f);
  float nod=at(k,2.91f,.18f);
  view.headYaw+=weight*gaze*head[id];
  view.yaw+=weight*body*(id==Karp?.095f:id==Bulb?.22f:.155f);
  d.headPitch+=weight*(-.125f*perk+.115f*nod-.058f*abs(gaze));
  d.headRoll+=weight*(.107f*gaze+.092f*(gaze-body));
  view.roll+=weight*body*(hovering(id)?.087f:.031f);
  view.tailYaw-=.20f*weight*after;
  d.earTilt+=.165f*weight*(gaze-after);
  for(int j=0;j<2;j++){
   float a=k-.063f*j;
   float flick=(at(a,.59f,.073f)-.46f*at(a,.72f,.079f))*(j==0?1.f:.5f)+at(a,2.05f,.098f)*(j?.85f:.2f);
   d.flick[j]+=.37f*flick*weight;
   d.after[j]-=.182f*flick*weight;
  }
  if(id==Karp){
   d.fin+=weight*(.46f*perk+.28f*step);
   d.slap+=weight*.26f*step;
  }else if(hovering(id)){
   ground-=size*weight*(.045f*perk-.028f*nod);
   for(int j=0;j<7;j++)d.curl[j]+=.13f*weight*scan(t-.23f-.062f*j);
  }else{
   d.paw+=weight*(id==Turtle?.66f:.32f)*step;
   int foot=(onFourFeet(id)?2:0)+(k>2?1:0);
   d.toe[foot]+=Vec{.009f*body,-.018f,.031f}*(weight*step);
   d.flex[foot]-=.132f*weight*step;
   if(id==Ember)d.curl[3]+=.22f*weight*sin(t*5.2f);
  }
 }
};
}
