#pragma once
#include "core.hpp"
namespace trail {
// Per-fragment emitter indices follow the skin and depth test. The five
// small lights are used during a wish, the star hood during a spin.
// Index zero belongs to an occluder and can never supply a halo.
struct WishLighting {
 static constexpr int papers=3,crown=papers+2,sources=crown+1;
 static int emitter(int joint,bool spinning){
  if(spinning&&((joint>=5&&joint<=7)||joint==15||joint==16||joint==20||joint==21))return crown+1;
  if(joint==41||joint==47)return joint==41?4:5;
  return joint>=8&&joint<=10?1:joint>=17&&joint<=19?2:joint>=22&&joint<=24?3:0;
 }
 vector<BYTE> visible;
 vector<float> signal,tmp;
 R box[sources]{};
 void begin(int count){
  visible.assign(count,0);
  for(auto& b:box)b={1e6f,1e6f,-1e6f,-1e6f};
 }
 // Two separable box passes make a small tent filter. Cost depends on
 // the projected emitters, not on the blur diameter or the whole actor.
 static void blur(const float* src,float* dst,int w,int h,int r){
  float norm=1.f/(2*r+1);
  for(int y=0;y<h;y++){
   const float* line=src+y*w;
   float sum=0;
   for(int x=-r;x<w;x++){
    if(x+r<w)sum+=line[x+r];
    if(x>r)sum-=line[x-r-1];
    if(x>=0)dst[x*h+y]=sum*norm;
   }
  }
 }
 void illuminate(vector<C>& lit,int w,int h,float px,float light,float phase,float spin){
  for(int i=0;i<sources;i++){
   bool head=i==crown,palm=i>=papers&&!head;
   float level=head?spin:palm?light*(1-smooth(.432f,.561f,phase)):light;
   if(level<.0001f)continue;
   float reach=palm?min(.042f*px,.034f*px+1.f):px*(head?.062f:.047f);
   int radius=max(2,int(reach+.5f)),pad=2*radius+1;
   const R& b=box[i];if(b.left>b.right)continue;
   int x0=max(0,int(b.left)-pad),x1=min(w,int(b.right)+pad+1);
   int y0=max(0,int(b.top)-pad),y1=min(h,int(b.bottom)+pad+1);
   int cols=x1-x0,rows=y1-y0;
   if(cols<=0||rows<=0)continue;
   signal.assign(cols*rows,0);tmp.resize(cols*rows);
   bool exposed=false;
   // A cool white glint travels down the three hanging strips.
   // The side tags catch it a fraction later than the centre.
   float sweep=(phase-.19f)*6.5f-(i?.19f:0.f);
   V centre=middle(b);
   float invRadius=1.f/max(1.f,px*.039f);
   for(int y=y0;y<y1;y++){
    float v=(y+.5f-b.top)/max(1.f,height(b));
    float sheen=at(v,sweep,.29f);
    float a=level*(.89f+.11f*sheen);
    C white=blend(0xa5f4ff,0xffffff,.61f*light+.39f*sheen);
    for(int x=x0;x<x1;x++){
     int index=y*w+x;
     if(visible[index]!=i+1)continue;
     C color=lit[index]&0xffffff;
     float energy=a,ink=a*(2-a);
     C tint=white;
     if(head){
      // The white face and yellow hood share a bone. Use the shaded
      // fabric colour as a soft mask and leave the eyes and tags alone.
      float yellow=smooth(15,61,float(color>>16)-float(color&255));
      if(yellow<=0)continue;
      float top=1-smooth(.18f,.96f,v);
      energy=level*yellow*(.39f+.60f*top);
      tint=blend(0xffee97,0xfffffe,top);
      ink=energy*.92f;
     }else if(palm){
      // A white centre and a narrow pool of blue spill give contrast
      // where the two pale hands meet the chest.
      float d2=sq((x+.5f-centre.x)*invRadius)+sq((y+.5f-centre.y)*invRadius);
      float core=1-smooth(.021f,.64f,d2);
      tint=blend(0x97ecff,0xffffff,core);
      energy=level*(.65f+.99f*core);
      ink=level*(2-level);
     }
     exposed=true;
     lit[index]=0xff000000u|blend(color,tint,ink);
     signal[(y-y0)*cols+(x-x0)]=energy;
    }
   }
   if(!exposed)continue;
   for(int pass=0;pass<2;pass++){
    blur(signal.data(),tmp.data(),cols,rows,radius);
    blur(tmp.data(),signal.data(),rows,cols,radius);
   }
   for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
    float glow=signal[(y-y0)*cols+(x-x0)];
    if(glow<.001f)continue;
    C& dst=lit[y*w+x];
    // The halo on an opaque surface is weaker than the luminous core.
    // Preserve contrast in the eyes and the silhouette on bright pages.
    float k=sat(glow*(head?2.07f:palm?3.18f:2.28f));
    if(head&&(dst>>24)==255&&visible[y*w+x]!=crown+1)k*=.22f;
    if(palm&&visible[y*w+x]==0&&(dst>>24)==255)
     dst=0xff000000u|blend(dst&0xffffff,0x55dfff,.59f*k);
    auto shine=[&](int shift,float gain){
     int base=(dst>>shift)&255;
     return C(byte(base+(255-base)*k*gain))<<shift;
    };
    if(head)dst=shine(24,1)|shine(16,1)|shine(8,.89f)|shine(0,.39f);
    else dst=shine(24,1)|shine(16,.38f)|shine(8,.95f)|shine(0,1);
   }
  }
 }
};
}
