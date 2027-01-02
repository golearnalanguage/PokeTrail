#pragma once
#include "motion.hpp"
#include "idle_accents.hpp"
namespace trail {
inline void puff(Paint& g,const Mark& mark,int id,C accent){
 float t=sat(mark.age/.35f),u=out3(t),size=mark.scale;
 float alpha=(1-smooth(.23f,.97f,t))*.98f*mark.visibility,s=(.7f+.3f*at(t,.16f,.21f))*(1-.64f*t);
 if(alpha<.008f)return;
 V origin=mark.p;
 float r=(6+12*u)*size;
 if(mark.type==1)r+=3*u;
 g.circle(origin,5.f+u*8.2f,accent,alpha*.64f,(1-t)*1.5f);
 int n=mark.type==2?2:3;
 for(int j=0;j<n;++j){
  float angle=-1.24f+j*tau/n+(.1f+.24f*id)+.22f*t;
  V x=dir(angle),y=x.perp(),c=origin+x*r+V{0,(6*t-4)*t},l=x*(3.9f*s),d=y*(1.76f*s);
  auto dot=[&](V p,float b,C ink){g.dot(p,b+.79f,White,alpha*.94f);g.dot(p,b,ink,alpha);};
  if(id==Pika||id==Emolga){
   V b=c-l-d*.55f,e=c+l+d*.5f;
   g.path({b,c-d*.65f,c+d*.6f,e},White,alpha,3*s);
   g.path({b,c-d*.65f,c+d*.6f,e},accent,alpha,1.75f*s);
  }else if(id==Turtle||id==Piplup){
   float w=(j==1?1.42f:2.38f)*s;
   dot(c,w,accent);g.dot(c-V{.5f,.66f},w*.38f,White,alpha*.94f);
  }else if(id==Bulb||id==Snivy||id==Rowlet){
   V a=c-l*.78f,b=c+l;
   g.path({a,c-d,b,c+d},White,alpha,1.68f*s,true);
   g.poly({a,c-d,b,c+d},id==Bulb?0x35c286:accent,alpha);
   g.line(a,c,0x147a57,alpha,.7f);
  }else if(id==Ember){
   dot(c,2.05f*s,accent);g.poly({c-d,c+d,c+l*1.24f},accent,alpha);g.dot(c,1.04f*s,0xffcf46,alpha);
  }else if(id==Eevee){
   // A tiny paw-print instead of a full-screen particle effect.
   dot(c-l*.23f,1.78f*s,accent);
   for(int i=-1;i<=1;++i)dot(c+l*(.52f-.19f*abs(i))+d*(.89f*i),.70f*s,accent);
  }else if(id==Mew||id==Jirachi){
   g.star(c,5.2f*s,White,alpha,.31f+1.2f*t,.8f,.31f);
   g.star(c,4.33f*s,accent,alpha,.31f+1.2f*t,.8f,.27f);
  }else{
   g.line(c-l*.45f,c+l*.5f,White,alpha,4*s,true);
   g.line(c-l*.45f,c+l*.5f,j==1?0xffb44c:accent,alpha,2.48f*s,true);
  }
 }
}
// Keep the light on the local ray. Only its intensity, length and two
// interior knots change. The contact and emission angle belong to the rig.
struct CheekFlash {
 float alpha=0,reach=0,bend=0,kink=0;
 CheekFlash(const View& v,const Body& b,int k){
  float weight=v.charge*b.visible[k],t=v.chargeAge-.205f;
  if(weight<.003f||t<0)return;
  float sign=k?1.f:-1.f;
  constexpr float period=.512f;
  float beat=floor(t/period),phase=t-beat*period;
  float seed=beat*2.39996f+sign*1.209f;
  phase-=.014f+.014f*sin(seed);
  float span=.161f+.008f*cos(seed*2.34f);
  bool second=phase>span;
  float u=second?(phase-span-.044f)/.112f:phase/span;
  if(u<0||u>=1)return;
  float key=seed+(second?2.19f:0.f);
  float pulse=sin(6.4f*u+key),fold=sin(9.65f*u+key*2.75f);
  alpha=weight*smooth(0,.123f,u)*(1-smooth(.68f,1,u))*(.984f+.016f*fold);
  reach=(second?.199f:.227f)*(1+.071f*pulse+.055f*sin(key))*(.79f+.21f*out3(u*3.f));
  bend=.175f+.044f*fold;
  kink=.063f*sin(7.1f*u-1.4f*key);
 }
 void stroke(const Body& body,int k,V origin,float size,V (&bolt)[4])const{
  V p=origin+body.cheek[k],axis=body.emit[k],side=body.sparkAcross[k];
  float l=max(8.8f,reach*size);
  bolt[0]=p;
  bolt[1]=p+(axis*(.618f+kink)+side*bend)*l;
  bolt[2]=p+(axis*(.338f+kink)-side*(bend*.92f))*l;
  bolt[3]=p+axis*l;
 }
 static float widthFor(float size){return clamp(.014f*size,1.04f,1.84f);}
 static constexpr C yellow=0xffff16;
};
inline void cheekArcs(Paint& g,const Body& body,const View& view,V origin,float size){
 for(int k=0;k<2;k++){
  CheekFlash flash(view,body,k);
  if(flash.alpha<.005f)continue;
  V bolt[4];flash.stroke(body,k,origin,size,bolt);
  float w=CheekFlash::widthFor(size);
  float light=flash.alpha*smooth(.12f,.34f,body.emit[k].len());
  // A fine lemon-yellow filament. A translucent fringe gives the
  // stroke a little light without a heavy contour or a white core.
  g.shape(bolt,4,0xffef00,.205f*light,3.08f*w);
  g.shape(bolt,4,0xd98e00,.58f*light,1.65f*w);
  g.bolt(bolt,4,CheekFlash::yellow,light,w);
 }
}
inline void Pet::paintContact(Paint& g)const{
  if(!initial||cfg.keep)return;
  if(waiting.visible())waiting.paint(g,tip,themes[id].accent);
  else if(letter.u==0&&linkAmount>.001f){
   contact(g,tip,mix(3.87f,4.55f,linkAmount),themes[id].accent);
   g.dot(tip,1.73f,0x352532,.86f*linkAmount);
  }
  else pointerShape(g,tip,themes[id].accent,letter.form,letter.u);
}
inline void Pet::paint(Paint& g,bool hardware,int slot){
 if(!initial)return;
 auto paintTip=[&](){if(!hardware)paintContact(g);};
 if(opacity<.002f){paintTip();return;}
 float old=g.opacity;g.opacity*=opacity;
 auto transform=g.transform();V dst=anchor*g.scale+V{transform._31,transform._32};
 body.render(id,rig.pose,view,drawSize(),g.scale,{dst.x-round(dst.x),dst.y-round(dst.y)});
 // Restrict only to the real monitor or the preview boundary. The native
 // cursor is the top layer; pushing the body off its pixels breaks a pivot.
 float scale=g.scale;
 auto fit=[&](V p){
  R q=body.fitBox;
  float xa=screen.left-q.left,xb=screen.right-q.right;
  float ya=screen.top-q.top,yb=screen.bottom-q.bottom;
  if(xb>xa)p.x=clamp(p.x,xa,xb);
  if(yb>ya)p.y=clamp(p.y,ya,yb);
  return anchor+V{round((p.x-anchor.x)*scale),round((p.y-anchor.y)*scale)}/scale;
 };
 placed=fit(anchor);
 if(optional(id))visibleCorrection=placed-anchor;
 if(view.shadow>.0001f){
  V at=placed+view.shade*drawSize();
  float s=drawSize();
  for(int k=0;k<10;k++){
   float u=1-k*.083f;
   g.ellipse(at,view.span*s*u,(.069f+.051f*dizzy.down)*s*u,0x301c31,view.shadow*(.03f+.022f*u));
  }
 }
 if(id==Karp){
  // A small contact shadow gives the three beats of the original floor
  // motion a stationary reference. It follows the footprint, not the fins.
  float size=drawSize(),roll=wheel.fold()*sq(sin(.5f*wheel.angle()));
  float hop=sat((fishFloor-placed.y)/(.30f*size));
  V floor=placed+V{.041f*turn.x,.293f+.061f*roll}*size;
  floor.y+=fishFloor-anchor.y;
  float span=(.366f+.085f*abs(turn.x))*(1-.14f*roll-.22f*hop)*size;
  for(int j=0;j<5;j++){
   float k=1-.143f*j;
   g.ellipse(floor,span*k,.058f*k*size,0x291820,.043f*(1-.4f*roll-.53f*hop)*(1-dizzy.hold));
  }
 }
 idleAccents(g,body,view,placed,drawSize(),id,false);
 body.draw(g,placed,slot);
 idleAccents(g,body,view,placed,drawSize(),id,true);
 if(view.dazed>.001f&&id!=Karp){
  auto& eye=body.eye;V axis=(eye[1]-eye[0]).unit();
  float span=(eye[1]-eye[0]).len();
  float len=min(span*.335f,drawSize()*.066f);
  float stroke=clamp(drawSize()*.021f,1.06f,3.1f);
  for(int j=0;j<2;j++){
   constexpr float inset[]={.089f,.182f,.103f,.115f,.161f,0,.164f,.118f,.135f,.058f,.118f,.158f};
   V p=placed+mix(eye[j],eye[1-j],inset[id]),f=axis*(j?-len:len),h=f.perp()*.49f;
   // The folded faces are foreshortened. Inset both marks toward
   // the cheek so the far eyelid stays inside the white contour.
   constexpr V insetFace[]={{.002f,.003f},{.026f,.015f},{.017f,-.033f},{.006f,.039f},{.019f,.011f},{},
    {.009f,.007f},{.005f,.018f},{.005f,.009f},{0,.008f},{.018f,.013f},{.008f,.016f}};
   p+=V{dizzy.side*insetFace[id].x,insetFace[id].y}*drawSize();
   V a=p-f*.44f-h,b=p+f*.48f,c=p-f*.44f+h;
   g.line(a,b,0x321f33,view.dazed,stroke,true);
   g.line(b,c,0x321f33,view.dazed,stroke,true);
  }
 }
 if(cfg.effects){
  if(id==Ember){
   V lip=placed+body.mouth;
   breath.paint(g,lip,drawSize());
   if(anim.type==Act::Look)
    FireBreath::puff(g,lip,body.muzzleAxis,body.muzzleFacing,drawSize(),anim.age,
                     (1-hang)*(1-wheel.fold())*(1-dizzy.hold));
  }
  if(view.charge>.001f)cheekArcs(g,body,view,placed,drawSize()*(id==Emolga?.81f:1.f));
  if(id==Jirachi&&hang>.019f){
   // A quick glint between both hands. Keep the hotspot clear.
   for(int j=0;j<2;++j){
    float u=cycle(.98f*held+.52f*j);
    float a=hang*(1-wheel.fold())*sq(sin(pi*u));
    float size=clamp(drawSize()*.061f,2.9f,6.3f);
    V pos=tip+V{j?1.f:-1.f,-.14f-u}*(6.f+size*.95f);
    g.star(pos,size+1.f,White,a,u);g.star(pos,size,0xfab631,a,u);
   }
  }
  for(auto& fx:sparks)puff(g,fx,id,themes[id].accent);
  if(anim.type==Act::Dizzy){
   float f=anim.phase();
   for(int i=0;i<3;i++){
    float a=f*10+tau*i/3;V p=placed+V{cos(a)*.24f,-.42f+.055f*sin(a)}*drawSize();
    g.star(p,4.f,White,sin(f*pi),a);g.star(p,3.f,0xffc125,sin(f*pi),a);
   }
  }
  if(dizzy.lights>.001f){
   float radius=clamp(drawSize()*.079f,3.8f,10.9f);
   for(int j=0;j<3;j++){
    float a=-dizzy.side*dizzy.age*6.65f+tau*j/3;
    float head=id==Karp?side.x*-.08f:.5f*(body.eye[0].x+body.eye[1].x)/drawSize();
    float left=head*view.dazed;
    constexpr float clearance[]={.421f,.505f,.467f,.411f,.362f,0,.368f,.483f,.371f,.464f,.417f,.34f};
    float face=id==Karp?-.561f:.5f*(body.eye[0].y+body.eye[1].y)/drawSize()-clearance[id];
        if(id==Bulb||id==Karp)face=body.outlineBox.top/drawSize()-.115f;
    float h=mix(-.56f,face,dizzy.down);
    V p=placed+V{left+cos(a)*.224f,h+.058f*sin(a)}*drawSize();
    float r=radius*(.92f+.17f*sin(a))*dizzy.lights;
    float pad=r+1.5f;
    if(width(screen)>pad*2)p.x=clamp(p.x,screen.left+pad,screen.right-pad);
    if(height(screen)>pad*2)p.y=clamp(p.y,screen.top+pad,screen.bottom-pad);
    g.star(p,r+max(1.15f,r*.20f),White,dizzy.lights,a,.90f,.303f);
    g.star(p,r,0xf5a608,dizzy.lights,a,.90f,.285f);
   }
  }
  if(nap>1.55f){
   for(int i=0;i<2;i++){
    float u=cycle(time*.45f+.5f*i),alpha=sin(pi*u)*.89f;
    V pos=placed+V{-.13f*side.x+.086f*sin(u*pi),body.outlineBox.top/drawSize()-.065f-.155f*u}*drawSize();
    V h{(1.6f+u*1.26f),-.24f},v=h.perp();
    auto z=[&](C c,float w){g.path({pos-h-v,pos+h-v,pos-h+v,pos+h+v},c,alpha,w);};
    z(White,2.72f);z(0x544e61,1.16f);
   }
  }
 }
 g.opacity=old;
 paintTip();
}
}
