#pragma once
#include "render.hpp"
namespace trail {
// Sample the same soft falloff at the live render scale on both
// platforms. Small cursors use just a few ellipses, large portraits
// get finer spacing. Keep the integrated brightness independent of DPI.
inline void wishGlow(Paint& g,V p,float r,float aspect,float light){
 if(light<.004f)return;
 int layers=clamp(int(r*g.scale*.53f),9,65);
 for(int i=0;i<layers;i++){
  float u=(i+.5f)/layers;
  float a=light*(u*(3.f+4.6f*u))/layers;
  g.ellipse(p,(1-u)*r,(1-u)*r*aspect,blend(0xffb015,0xfff78b,u),a);
 }
}
// A single five-pointed meteor. The tip and the taper share a path, so
// accelerating the star lengthens the wake without leaving old particles
// behind when the next real mouse movement interrupts the wish.
struct WishStar {
 V point{},wake{};
 float alpha=0,radius=0,turn=0;
 float clock=0,light=0,scale=0,trail=0,release=0;
 bool compact=false;
 // Position along a slightly bowed fall. Sampling *past times* on the
 // same curve gives the tail its bend and stretches it as the tip falls.
 V position(float u)const{
  V from=compact?V{-.175f,-.411f}:V{.121f,-.786f};
  V to=compact?V{-.909f,.253f}:V{-.969f,.202f};
  float t=u*(.46f+.54f*u);
  V bow=compact?V{-.063f,-.045f}:V{-.101f,-.074f};
  return (mix(from,to,t)+bow*(4*t*(1-t))+V{0,release})*scale;
 }
 static WishStar sample(View::Play play,float size,bool portrait){
  WishStar star;
  if(!play.wish||play.weight<.002f)return star;
  float u=(play.phase-.458f)/.367f;
  if(u<=0||u>=1.248f)return star;
  star.compact=portrait;star.clock=u;star.scale=size;
  // The star has left the hands. Do not pull it back up with the bow.
  star.release=(play.lift-.067f)*(portrait?.66f:1.f);
  float fade=smooth(0,.138f,u)*(1-smooth(.744f,1.f,u));
  star.alpha=play.weight*fade;
  star.light=play.weight*smooth(0,.153f,u)*(1-smooth(.766f,1.248f,u));
  star.trail=clamp(.095f*size,3.25f,16.1f);
  star.point=star.position(min(1.f,u));
  star.wake=star.point-star.position(max(0.f,u-.314f));
  star.radius=star.trail*(.43f+.57f*fade)*(.953f+.091f*at(u,.219f,.14f)+.067f*at(u,.649f,.105f));
  star.turn=-.43f+.98f*smooth(.025f,.96f,u)+.082f*sin(tau*u);
  return star;
 }
 void draw(Paint& g,V origin)const{
  if(light<.003f)return;
  constexpr int samples=14;
  V spine[samples],sides[samples];
  float head=min(clock,1.f),tail=max(0.f,clock-.314f);
  for(int i=0;i<samples;i++){
   float w=float(i)/(samples-1);
   float at=mix(tail,head,w);
   spine[i]=origin+position(at);
   V tangent=position(at+.001f)-position(at-.001f);
   // The warm core narrows to a wisp. Let the afterglow breathe out
   // along the last part of the path when the star itself has faded.
   float width=w*(.48f+.52f*w)*smooth(0,.223f,clock)*(1-smooth(.82f,1.25f,clock));
   sides[i]=tangent.unit().perp()*(width*trail);
  }
  V pts[samples*2];
  auto band=[&](float width,C tint,float strength){
   for(int i=0;i<samples;i++){
    pts[i]=spine[i]+sides[i]*width;
    pts[2*samples-1-i]=spine[i]-sides[i]*width;
   }
   g.shape(pts,samples*2,tint,light*strength,1,true);
  };
  band(1.23f,0xffcc44,.064f);
  band(.91f,0xffbc20,.113f);
  band(.68f,0xffbe24,.187f);
  band(.455f,0xffcb36,.342f);
  band(.283f,0xffe665,.523f);
  band(.143f,0xfffcd6,.87f);
  V p=origin+point;
  wishGlow(g,p,2.39f*radius,1,.585f*light);
  if(alpha<.004f)return;
  V rim[10],core[10];
  for(int j=0;j<10;j++){
   V axis=dir(turn-pi*.5f+j*tau/10.f);
   V tip=axis*(radius*((j&1)?.485f:1.f));
   rim[j]=p+tip;core[j]=p+tip*.766f;
  }
  // No ink stroke. The same honey and ivory as the streak carry
  // through all five soft points, down to the smallest cursor size.
  g.shape(rim,10,0xffb91b,alpha,1,true);
  g.shape(core,10,0xfff49a,alpha,1,true);
  // Blend the centre into the streak, without a separate white bead.
  for(int j=0;j<6;j++)g.dot(p,radius*(.451f-.061f*j),0xffffee,(.112f+.043f*j)*alpha);
 }
};
// Tiny, short-lived accents. Everything is expressed in fractions of
// the rendered size. None of these paths contributes to the actor bounds.
inline void idleAccents(Paint& g,const Body& body,const View& v,V origin,float size,int id,bool front,bool portrait=false){
 auto effect=v.play;
 if(effect.weight<.002f)return;
 if(id==Jirachi&&effect.wish){
  if(front)WishStar::sample(effect,size,portrait).draw(g,origin);
  return;
 }
 const float t=effect.phase,sign=effect.side;
 if(id==Bulb||id==Rowlet||id==Snivy){
  // The ellipse is the projection of a tilted circle in the model's
  // local frame. A leaf passes behind the head, then in front of the
  // feet. Swap depth only at the outer tangents, clear of the silhouette.
  const int count=id==Rowlet?2:3;
  for(int j=0;j<count;j++){
   float u=sat((t-.134f-.045f*j)/.724f);
   float alpha=effect.weight*smooth(.003f,.147f,u)*(1-smooth(.77f,.996f,u));
   if(alpha<.005f)continue;
   float sweep=.39f*u+.61f*ease(u);
   float a=v.yaw+sign*(1.13f+j*tau/count+tau*sweep*(id==Rowlet?.88f:1.059f));
   float x=cos(a),z=sin(a);
   if(front!=(z<0))continue;
   float radius=(id==Rowlet?.485f:.546f)+.037f*sin(tau*u+j);
   float height=.215f+.55f*sin(v.pitch);
   float y=.015f-height*z+.046f*cos(2.f*a+j);
   float slope=-height*x-.092f*sin(2.f*a+j);
   if(id==Rowlet)y+=.21f*(u-.58f);
   if(id==Bulb){
    // A low-slung face needs more clearance on the near half.
    float bend=sat(-z/.60f);
    radius+=.022f;y+=.136f*ease(bend);
    slope-=1.36f*x*bend*(1-bend);
   }
   V p=origin+V{radius*x,y}*size;
   V axis=V{-radius*z,slope}.unit()*sign;
   float spin=.47f*sin(2.7f*a+.7f*j);
   axis=axis*cos(spin)+axis.perp()*sin(spin);
   float len=clamp(size*(.066f-.011f*z),2.77f,13.5f)*(.53f+.47f*alpha);
   float turn=.23f+.289f*abs(sin(a*1.9f+j+.573f));
   V l=axis*len,d=axis.perp()*(len*turn);
   V tail=p-l,tip=p+l,mid=p-l*.149f;
   C dark=id==Rowlet?0x138657:id==Bulb?0x198451:0x398925;
   C bright=(j==1?0xb7e444:id==Rowlet?0x6eda84:0x78d83c);
   float rim=clamp(.017f*size,1.24f,2.55f);
   V line[]={tail,p-l*.55f-d*.856f,p+l*.13f-d,tip,p+l*.21f+d*.63f,p-l*.46f+d*.77f};
   g.shape(line,6,White,.92f*alpha,rim,false,true);
   g.shape(line,6,dark,alpha,1,true);
   g.poly({tail,line[1],line[2],tip,mid},bright,alpha);
   g.line(tail,mid,0x216830,alpha*.88f,.47f*rim,true);
  }
 }else if(id==Turtle||id==Piplup||id==Karp){
  if(!front)return;
  const int count=id==Piplup?1:2;
  for(int j=0;j<count;j++){
   float u=sat((t-.266f-.136f*j)/.506f);
   float alpha=effect.weight*smooth(0,.091f,u)*(1-smooth(.861f,1,u));
   if(alpha<.004f)continue;
   float out=1-sq(1-u),side=sin(v.yaw);
   float away=side/sqrt(.14f+side*side);
   V d={away*(.058f+(id==Karp?.182f:.293f)*out)+.044f*sin(tau*u+j)*u,-.021f-.347f*u*u};
   V p=origin+body.mouth+d*size;
   float r=clamp(size*(j?.041f:id==Piplup?.066f:.061f),2.31f,10.86f);
   r*=smooth(0,.20f,u)*(.97f+.083f*sin(13.2f*u+j));
   float rim=clamp(size*.012f,.91f,1.95f);
   float whole=alpha*(1-smooth(.75f,.836f,u));
   g.dot(p,r+.64f*rim,White,.78f*whole);
   g.dot(p,r,0x73dcff,.75f*whole);
   g.circle(p,r,0x2e9ed7,.86f*whole,.73f*rim);
   g.dot(p-V{.29f,.32f}*r,.31f*r,White,whole);
   if(u>.751f){
    float pop=smooth(.754f,.974f,u);
    for(int i=0;i<4;i++){
     V edge=dir(i*.5f*pi+.36f+j*.42f);
     g.dot(p+edge*((1.f+.81f*pop)*r),rim*.91f,0x48b9fc,alpha*.93f*sq(sin(pop*pi)));
    }
   }
  }
 }else if(id==Jirachi||id==Mew){
  int count=id==Jirachi?3:2;
  for(int j=0;j<count;j++){
   float u=sat((t-.116f-.086f*j)/.661f);
   float alpha=effect.weight*smooth(0,.18f,u)*(1-smooth(.704f,.99f,u));
   if(alpha<.004f)continue;
   float turn=sign*(tau*.76f*ease(u)+j*2.29f+.31f);
   float z=sin(turn);
   if(front!=(z<0))continue;
   V p=origin+V{.555f*cos(turn),-.337f*z+.043f*cos(2*turn)+.051f-.139f*u}*size;
   float r=clamp(.075f*size,2.89f,12.f)*(.79f-.17f*z+.147f*sin(u*tau*1.76f+j));
   C color=id==Jirachi?0xffba24:0xf485bf;
   g.dot(p,1.32f*r,color,.125f*alpha);
   g.star(p,r+1.09f,White,alpha,.39f*turn,.804f,.39f);
   g.star(p,r,color,alpha,.39f*turn,.82f,.272f);
   g.dot(p,.181f*r,White,alpha);
  }
 }
}
}
