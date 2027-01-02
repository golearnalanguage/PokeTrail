#pragma once
#include "core.hpp"
namespace trail {
// Browsing is local to the strip. Neither the current desktop companion
// nor a pending install is a page number. Preserve six slots as the
// catalogue grows, including a partially filled final page.
template<int Items> struct CompanionPages {
 static constexpr int slots=Count, total=(Items+slots-1)/slots;
 static constexpr float duration=.234f;
 int page=0,from=0,direction=0,queued=0;
 float phase=1;
 bool ready=false;
 static int wrapPage(int i){return (i%total+total)%total;}
 int first()const{return page*slots;}
 int end()const{return min(Items,first()+slots);}
 bool includes(int id)const{return first()<=id&&id<end();}
 bool moving()const{return direction!=0;}
 void reset(int id){
  page=from=clamp(id,0,Items-1)/slots;
  direction=queued=0;phase=1;ready=true;
 }
 void turn(int by){
  if(total<2||!by)return;
  ready=true;by=by<0?-1:1;
  if(moving()){
   if(by==direction){queued=by;return;}
   if(queued){queued=0;return;}
   // Reverse on the same curve without replacing the visible cards.
   int previous=page;page=from;from=previous;
   direction=by;phase=1-phase;
   if(phase>=1){direction=0;from=page;}
   return;
  }
  from=page;page=wrapPage(page+by);direction=by;phase=0;
 }
 void reveal(int id,int by=0){
  if(!ready){reset(id);return;}
  queued=0;
  if(includes(id))return;
  int next=id/slots;
  if(moving()&&next==from){turn(-direction);return;}
  int step=by?by:(next>page?1:-1);
  if(!moving()&&wrapPage(page+step)==next)turn(step);
  else reset(id);
 }
 void advance(float dt){
  if(!moving())return;
  phase+=dt/duration;
  if(phase>=1){
   float left=phase-1;
   int by=queued;from=page;direction=queued=0;phase=1;
   if(by){turn(by);phase=min(left,.9999f);}
  }
 }
 float travel()const{return phase*phase*(3-2*phase);}
 float offset(int id)const{
  int row=id/slots;
  if(row==page)return direction*(1-travel());
  if(moving()&&row==from)return -direction*travel();
  return 2.f;
 }
};
using PartnerStrip=CompanionPages<Total>;
}
