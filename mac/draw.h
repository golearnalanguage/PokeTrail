#pragma once
#include "../portable/hero.hpp"
#import "platform.h"
#include <cstdlib>
#include <ctime>
namespace pt {
using namespace trail;
static double now(){
 timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);
 return t.tv_sec+t.tv_nsec*1e-9;
}
static NSString* resource(NSString* name){
 return [[[NSBundle mainBundle] resourcePath] stringByAppendingPathComponent:name];
}
static bool load(int i){
 if(!valid(i))return false;
 if(model(i).nb)return true;
 NSData* data=[NSData dataWithContentsOfFile:resource([NSString stringWithFormat:@"%d.ptm",i])];
 if(!data||[data length]<8)return false;
 const BYTE* p=(const BYTE*)[data bytes];
 unsigned n;memcpy(&n,p,4);
 if(n!=assetChecks[i][0])return false;
 vector<BYTE> raw(n);
 unsigned long decoded=n;
 if(uncompress(raw.data(),&decoded,p+4,[data length]-4)||decoded!=n)return false;
 return readModel(i,raw.data(),n);
}
static V pointer(){
 NSPoint p=[NSEvent mouseLocation];return {float(p.x),-float(p.y)};
}
static R screenFor(V p,float& dpi,int& rate){
 NSArray* screens=[NSScreen screens];
 NSScreen* display=[NSScreen mainScreen];
 for(NSUInteger j=0;j<[screens count];++j){
  NSScreen* s=[screens objectAtIndex:j];NSRect f=[s frame];
  if(p.x>=f.origin.x&&p.x<f.origin.x+f.size.width&&-p.y>=f.origin.y&&-p.y<f.origin.y+f.size.height){display=s;break;}
 }
 NSRect f=[display frame];dpi=clamp(float([display backingScaleFactor]),1.f,2.f);
 rate=clamp(int([display maximumFramesPerSecond]),60,120);
 return rect(float(f.origin.x),float(-f.origin.y-f.size.height),float(f.size.width),float(f.size.height));
}
static void releaseFrame(void*,const void* p,size_t){free((void*)p);}
static CGImageRef picture(const Paint& list){
 if(!list.image||list.w<=0||list.h<=0)return nullptr;
 // CG may defer copying a frame until after drawRect has returned.
 size_t n=size_t(list.w)*list.h*4;
 auto dest=malloc(n);if(!dest)return nullptr;
 memcpy(dest,list.image,n);
 auto src=CGDataProviderCreateWithData(nullptr,dest,n,releaseFrame);
 if(!src){free(dest);return nullptr;}
 auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
 CGImageRef result=space?CGImageCreate(list.w,list.h,8,32,list.w*4,space,
    kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little,src,nullptr,false,kCGRenderingIntentDefault):nullptr;
 CGDataProviderRelease(src);
 if(space)CGColorSpaceRelease(space);
 return result;
}
static void render(CGContextRef ctx,const Paint& list,double ox,double oy,double factor=1){
 CGContextSaveGState(ctx);
 CGContextTranslateCTM(ctx,ox,oy);
 CGContextScaleCTM(ctx,factor,factor);
 CGContextSetLineCap(ctx,kCGLineCapRound);CGContextSetMiterLimit(ctx,3.65);
 for(auto& op:list.ops){
  if(op.code==Sprite){
   auto image=picture(list);if(!image)continue;
   CGContextSaveGState(ctx);
   CGContextTranslateCTM(ctx,op.x,op.y+op.h);CGContextScaleCTM(ctx,1,-1);
   CGContextSetAlpha(ctx,op.alpha);
   CGContextDrawImage(ctx,CGRectMake(0,0,op.w,op.h),image);CGImageRelease(image);
   CGContextRestoreGState(ctx);continue;
  }
  C c=op.color;
  double r=((c>>16)&255)/255.,g=((c>>8)&255)/255.,b=(c&255)/255.;
  CGContextSetRGBFillColor(ctx,r,g,b,op.alpha);CGContextSetRGBStrokeColor(ctx,r,g,b,op.alpha);
  CGContextSetLineWidth(ctx,op.pen>0?op.pen:1);
  if(op.code==Ellipse||op.code==Ring){
   auto f=CGRectMake(op.x-op.w,op.y-op.h,op.w*2,op.h*2);
   if(op.code==Ellipse)CGContextFillEllipseInRect(ctx,f);else CGContextStrokeEllipseInRect(ctx,f);
   continue;
  }
  if(!op.count)continue;
  CGContextSetLineJoin(ctx,op.code==Bolt?kCGLineJoinMiter:kCGLineJoinRound);
  CGContextBeginPath(ctx);
  for(int j=0;j<op.count;j++){
   auto p=list.vertices[op.offset+j];
   if(j)CGContextAddLineToPoint(ctx,p.x,p.y);else CGContextMoveToPoint(ctx,p.x,p.y);
  }
  if(op.code==Closed||op.code==Fill)CGContextClosePath(ctx);
  if(op.code==Fill)CGContextFillPath(ctx);else CGContextStrokePath(ctx);
 }
 CGContextRestoreGState(ctx);
}
static NSString* species(int i){
 switch(i){
 case Pika:return @"皮卡丘";
 case Turtle:return @"杰尼龟";
 case Bulb:return @"妙蛙种子";
 case Ember:return @"小火龙";
 case Mew:return @"梦幻";
 case Piplup:return @"波加曼";
 case Eevee:return @"伊布";
 case Jirachi:return @"基拉祈";
 case Emolga:return @"电飞鼠";
 case Snivy:return @"藤藤蛇";
 case Rowlet:return @"木木枭";
 default:return @"鲤鱼王";
 }
}
static NSImage* portrait(int i,double size){
 NSImage* im=nil;
 if(valid(i)){
  // Build menu and panel artwork from the resident rigs, including Retina.
  Pose pose;const auto& m=model(i);m.sample(pose,0,.15f);
  if(i==Pika||i==Turtle)m.sample(pose,550,i==Pika?.65f:.42f,.8f,3);
  View v;v.pitch=i==Mew?.02f:.094f;
  const float yaw[]={28,28,31,32,18,51};
  v.yaw=-yaw[i]*rad;v.rim=2.85f;
  if(i==Karp){fishView(v);v.yaw=-1.11f;}
  Body body;body.render(i,pose,v,110);
  Paint canvas;canvas.begin();body.draw(canvas,{0,0});
  auto image=picture(canvas);
  if(!image)return nil;
  im=[[NSImage alloc]initWithCGImage:image size:NSMakeSize(canvas.w,canvas.h)];
  CGImageRelease(image);
 }else im=[[NSImage alloc]initWithContentsOfFile:resource([NSString stringWithFormat:@"mini%d.png",i])];
 auto dim=[im size];double k=size/std::max(1.,std::max(dim.width,dim.height));
 [im setSize:NSMakeSize(dim.width*k,dim.height*k)];return im;
}
static void notify(NSString* message,NSString* details){
 NSAlert* info=[NSAlert new];[info setMessageText:message];[info setInformativeText:details];[info addButtonWithTitle:@"好"];[info runModal];
}
}
