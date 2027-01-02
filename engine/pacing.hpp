#pragma once
#include "core.hpp"
namespace trail {
// Sample CPU composition only, never time spent asleep or waiting for the OS.
// Cap the influence of any one frame. Use two slow windows to engage, and
// several light windows to recover, so dragging across a UI can't toggle it.
struct CompanionPacing {
 int id=-1,hz=0,group=0,divisor=1,count=0,slow=0,light=0,recovery=0;
 bool reduced=false;
 double used=0,window=0;
 bool prepare(int next,int rate,float physicalSize){
  int band=physicalSize<=46?1:physicalSize>=136&&physicalSize<=328?2:0;
  if(next!=id||rate!=hz||band!=group){
   *this={};id=next;hz=rate;group=band;
  }
  return optional(id)&&reduced;
 }
 int target()const{return divisor>1?max(60,hz/divisor):hz;}
 void sample(double cost,bool moving){
  if(!optional(id)||!moving||hz<=0||cost<=0)return;
  used+=min(4.25,cost*hz);count++;
  window+=1./target();
  if(window<.50||count<16)return;
  double load=used/count;
  used=window=0;count=0;
  // Never change the physical dimensions, hotspot, or simulation rate.
  // For 47..135 px protect 2x AA even when CPU time is scarce.
  double ratio=double(target())/hz;
  slow=load*ratio>(group&&!reduced?.78:.95)?slow+1:0;
  light=load<(group==2?.17:.29)?light+1:0;
  if(slow>=2){
   if(group&&!reduced)reduced=true;
   else if(target()>60)++divisor;
   slow=light=recovery=0;
  }else if(light>=10){
   divisor=1;reduced=false;light=slow=0;
  }else if(divisor>1&&load<.66){
   // Restore the monitor rate before increasing the sample count.
   if(++recovery>=6){divisor=1;recovery=0;}
  }else recovery=0;
 }
};
}
