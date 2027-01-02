#pragma once
#include "rig.hpp"
#include "canvas.hpp"
#include "wish_light.hpp"
#include "pixel_shader.hpp"
namespace trail {
// The webbed feet, ruff and tail tips are soft. After the bones fold,
// compress the outermost layer radially in the plane of the somersault.
// Use the inverse derivative for normals so light travels with the fur.
struct TuckSurface {
 float start=0,span=0,weight=0;
 void fold(Vec& p,Vec& n,Vec centre)const{
  if(weight<=0)return;
  float y=p.y-centre.y,z=p.z-centre.z,r2=y*y+z*z;
  if(r2<=start*start)return;
  float radius=sqrt(r2),height=radius-start;
  float k=span/(span+height);
  float side=1-weight*height*(1-k)/radius;
  float radial=1-weight*(1-k*k);
  float correction=(n.y*y+n.z*z)*(1/radial-1/side)/r2;
  p.y=centre.y+y*side;p.z=centre.z+z*side;
  n.y=n.y/side+y*correction;n.z=n.z/side+z*correction;
 }
};
// Orthographic camera. The camera sees the model's -Y face with Z up.
struct View{
 TuckSurface rounded;
 Articulation detail;
 Vec pivot{};float tumble=0,flip=0,zoom=1;
 float yaw=-.62f,pitch=.145f,roll=0,stretch=0;
 float rim=1.85f; // logical pixels of white edging
 float vines=0,snare=0,charge=0,chargeAge=0,crownLight=0;
 struct Play {float weight=0,phase=0,side=1;bool wish=false;float lift=0;} play;
 struct Strike { float length=0,sweep=0,follow=0,guide=0;V target{}; } strike[2];
 float dazed=0;bool closed=false;
 // Signed 3D tumble about a horizontal axis, measured before camera tilt.
 Vec axle{1,0,0};
 float fall=0,contact=0,floorZ=0,shadow=0,span=0;
 V shade{};
 float eyeClosure=0,smile=0;
 float fire=0,headYaw=0,tailYaw=0,tailLift=0;
};
// The strips brighten as the eyes close. A second, shorter pulse
// releases the star. Play weight also fades the glow on interruption.
inline float wishLight(View::Play p){
 if(!p.wish)return 0;
 float t=p.phase;
 return p.weight*smooth(.107f,.228f,t)*(1-smooth(.47f,.697f,t))*
        (.767f+.177f*at(t,.248f,.042f)+.233f*at(t,.426f,.047f));
}
// Local 3D rotations precede the camera. The animations, normals,
// projected grip, outline and regression probes all use this same basis.
struct Projection {
 Vec x,y,z,center,up,back;float cr,sr;
 Projection(const View& v,int id){
  float c=cos(v.yaw),s=sin(v.yaw),cp=cos(v.pitch),sp=sin(v.pitch);
  cr=cos(v.roll);sr=sin(v.roll);
  center=Vec{0,0,themes[id].center}+v.pivot;
  Mat b=Mat::local({{}, {0,0,0,1}, {1,1,1}});
  b.orient(0,v.tumble,v.flip);
  auto row=[&](Vec a){
   return Vec{a.dot(b.normal({1,0,0})),a.dot(b.normal({0,1,0})),a.dot(b.normal({0,0,1}))};
  };
  // Rotate model space against the world floor. The light, eyelids
  // and depth buffer all see the same oblique axis as the skeleton.
  Vec right{c,-s,0},away{s,c,0},vertical{0,0,1};
  if(abs(v.fall)>.000001f){
   float a=cos(v.fall),d=sin(v.fall);
   auto inverse=[&](Vec n){
    return n*a+LegChain::cross(n,v.axle)*d+v.axle*((1-a)*n.dot(v.axle));
   };
   right=inverse(right);away=inverse(away);vertical=inverse(vertical);
  }
  x=row(right);back=row(away);up=row(vertical);
  y=back*(-sp)-up*cp;z=back*(-cp)+up*sp;
 }
 Vec grounded(Vec p,const View& view)const{
  if(view.contact<=.0001f)return p;
  float d=view.floorZ-up.dot(p-center);
  return p+up*(max(0.f,d)*view.contact);
 }
 V apply(Vec p,const View& view)const{
  p=grounded(p,view)-center;
  float u=x.dot(p)*(1-view.stretch*.42f)*view.zoom,w=y.dot(p)*(1+view.stretch)*view.zoom;
  return {u*cr-w*sr,u*sr+w*cr};
 }
};
// Both whips are authored in the bind frame of the bulb. Animate only
// the amount of exposed mesh. Parent every ring, including the end cap,
// to the bulb joint, exactly like the surrounding leaves. The camera,
// desktop boundaries and cursor never enter the deformation.
struct Vine {
 static constexpr int bulb=27,collar=4;
 bool leaf=false;
 static constexpr float knot=.406f;
 Vec root,c1,c2,joint,d1,d2,finish;
 float sign;
 static Vec palm(){return {0,.228f,.617f};}
 static Vec clasp(){return {0,.149f,.409f};}
 static const Vine& leafSide(int k){
  static const Vine pair[]={Vine(-1,true),Vine(1,true)};
  return pair[k];
 }
 static const Vine& side(int k){
  static const Vine pair[]={Vine(-1),Vine(1)};
  return pair[k];
 }
 Vine()=default;
 explicit Vine(float s,bool snivy=false):leaf(snivy),sign(s){
  root={s*.1196f,.3426f,-.02205f};
  c1={s*.293f,.431f,-.009f};
  joint={s*.358f,.438f,.184f};
  Vec slope={s*.004f,-.043f,.098f};
  c2=joint-slope;d1=joint+slope*((1-knot)/knot);
  d2={s*.184f,.136f,.393f};
  finish=palm()+Vec{s*.027f,0,0};
  if(leaf){
   root={s*.028f,.344f,.00775f};
   c1={s*.135f,.343f,-.058f};
   joint={s*.212f,.224f,.090f};
   Vec flow={s*.002f,-.054f,.089f};
   c2=joint-flow;d1=joint+flow*((1-knot)/knot);
   d2={s*.124f,.128f,.376f};finish=clasp()+Vec{s*.022f,0,0};
  }
  rebuild();
 }
 // One continuous cubic on each side of the elbow. The shoulder
 // accelerates first, then the end lashes down and curls outward.
 // Everything, including the recoil, lives in the collar's bind frame.
 void lash(int side,const View::Strike& action,float strength,
           const Projection& camera,const View& view,const Mat& owner){
  *this=leafSide(side);
  float s=sign,t=action.sweep,f=action.follow;
  c1=mix(c1,{s*(.166f-.033f*t),.382f-.06f*t,-.068f+.079f*t},strength);
  joint=mix(joint,{s*(.248f-.06f*t+.042f*f),.414f-.172f*t-.063f*f,
                   .078f+.126f*t},strength);
  Vec direction={s*(.028f-.071f*t),.037f-.117f*t-.014f*f,.102f+.015f*t};
  Vec slope=mix(joint-c2,direction,strength);
  c2=joint-slope;d1=joint+slope*((1-knot)/knot);
  d2=mix(d2,{s*(.348f-.218f*t+.13f*f),.389f-.348f*t,.308f+.132f*t},strength);
  finish=mix(finish,{s*(.132f-.056f*t+.091f*f),.235f-.223f*t+.027f*f,
                     .326f+.25f*t-.096f*f},strength);
  if(action.guide>.001f){
   // Lift the desired contact into the collar frame. The other control
   // points remain on the original 3D curve, independent of the mouse.
   V projected=camera.apply(owner.point(finish),view);
   V d=action.target-projected;
   float same=action.target.unit().dot(projected.unit());
   float reach=action.guide*strength*smooth(.47f,.92f,same);
   float length=d.len();
   if(length>.23f){
    float over=length-.23f;reach*=(.23f+over/(1+15*over))/length;
   }
   Vec change=camera.x*((d.x*camera.cr+d.y*camera.sr)/(view.zoom*(1-.42f*view.stretch)))+
              camera.y*((d.y*camera.cr-d.x*camera.sr)/(view.zoom*(1+view.stretch)));
   auto component=[&](Vec axis){
    Vec b=owner.normal(axis);return b.dot(change)/max(.000001f,b.dot(b));
   };
   Vec hit=Vec{component({1,0,0}),component({0,1,0}),component({0,0,1})}*reach;
   finish+=hit;d2+=hit*.62f;
  }
  rebuild();
 }
 void rebuild(){
  // Cache arc length and parallel-transported normals. Turning the body
  // cannot twist the UV seam. Only attacks need a fresh table.
  Vec tangent;eval(0,&tangent);
  normal[0]=LegChain::cross(Vec{0,0,1},tangent).unit();
  Vec prev=root;distance[0]=0;
  for(int j=1;j<=steps;j++){
   Vec t;
   Vec next=eval(j/float(steps),&t);
   distance[j]=distance[j-1]+(next-prev).len();
   Vec axis=tangent+t;
   Vec n=normal[j-1]-axis*(normal[j-1].dot(t)/max(.00001f,1+tangent.dot(t)));
   normal[j]=(n-t*t.dot(n)).unit();
   tangent=t;prev=next;
  }
 }
 static Vec bez(Vec a,Vec b,Vec c,Vec d,float t,Vec* tangent){
  float u=1-t;
  if(tangent)*tangent=((b-a)*(u*u)+(c-b)*(2*u*t)+(d-c)*(t*t)).unit();
  return a*(u*u*u)+b*(3*u*u*t)+c*(3*u*t*t)+d*(t*t*t);
 }
 static constexpr int steps=32;
 float distance[steps+1]{};
 Vec normal[steps+1]{};
 float parameter(float u)const{
  float d=distance[steps]*u;
  int a=0,b=steps;
  while(b>a+1){int i=(a+b)/2;if(d<distance[i])b=i;else a=i;}
  float t=(d-distance[a])/(distance[b]-distance[a]);
  return (a+sat(t))/steps;
 }
 Vec along(float u,Vec* tangent=nullptr)const{return eval(parameter(u),tangent);}
 Vec eval(float t,Vec* tangent=nullptr)const{
  return t<knot?bez(root,c1,c2,joint,t/knot,tangent)
               :bez(joint,d1,d2,finish,(t-knot)/(1-knot),tangent);
 }
 void skin(const Vertex& v,const Mat& owner,float length,Vec& p,Vec& n)const{
  float u=leaf?sat((v.pos.y-.34392f)/.95665f):sat((v.pos.y-.343f)/1.145f);
  // The rounded knuckle stays on the leading edge as the vine grows.
  float cap=clamp(.098f/distance[steps],.057f,.135f);
  float t=length*(u<.885f?u*((1-cap)/.885f):1-cap*((1-u)/.115f));
  float u0=parameter(t);
  Vec T,center=eval(u0,&T);
  float f=u0*steps;int i=min(steps-1,int(f));
  Vec n0=mix(normal[i],normal[i+1],f-i);
  Vec B=(n0-T*n0.dot(T)).unit(),N=LegChain::cross(T,B);
  float radius=(1.51f-.267f*smooth(.876f,.968f,u))*smooth(0,.32f,length);
  if(leaf){
   radius*=1.39f;
   p=owner.point(center+(B*(v.pos.x-sign*.028f)+N*(v.pos.z-.00775f))*radius);
  }else p=owner.point(center+(B*(v.pos.x-sign*.1196f)+N*(v.pos.z+.02205f))*radius);
  n=owner.normal(B*v.norm.x+T*v.norm.y+N*v.norm.z);
 }
};
struct Part{
 float x,y,z,u,v,key,edge;
};
class Body{
 vector<Part> verts;
 vector<float> depth;
 vector<int> distance;
 vector<C> lit,outline;
 int w=0,h=0;
 float px=1;
 WishLighting wish;
 template<bool wishing=false>
 void triangle(const Part& a,const Part& b,const Part& c,const Material& mat,float faceRow=-1,BYTE emitter=0){
  float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
  float area=bx*cy-by*cx;
  if(abs(area)<.003f)return;
  int x0=max(0,int(min(a.x,min(b.x,c.x))+.5f)),x1=min(w-1,int(max(a.x,max(b.x,c.x))-.5f));
  int y0=max(0,int(min(a.y,min(b.y,c.y))+.5f)),y1=min(h-1,int(max(a.y,max(b.y,c.y))-.5f));
  if(x1<x0||y1<y0)return;
  float r=1.f/area;
  float bd=cy*r,cd=-by*r,bh=-cx*r,ch=bx*r;
  float dz=b.z-a.z,ez=c.z-a.z;
  float du=b.u-a.u,eu=c.u-a.u,dv=b.v-a.v,ev=c.v-a.v;
  // A small mip bias retains facial markings even at pointer sizes.
  float d2=max(sq(bd*du+cd*eu)+sq(bd*dv+cd*ev),sq(bh*du+ch*eu)+sq(bh*dv+ch*ev));
  float size0=float(mat.levels[0].w);d2*=size0*size0;
  int level=0;
  float threshold=mat.kind==1||faceRow>=0?8.f:4.8f;
  while(d2>threshold&&level+1<(int)mat.levels.size()){d2*=.25f;++level;}
  const auto& tex=mat.levels[level];
  // Emolga's atlas replaces patches of the skinned face. Light its white
  // ground with the very same normals and shader as the adjoining cheeks.
  // Keep bilinear taps inside the chosen expression, even on tiny mips.
  const bool skin=mat.kind==0||faceRow>=0;
  float padU=faceRow>=0?.5f/tex.w:0,padV=faceRow>=0?.5f/tex.h:0;
  for(int y=y0;y<=y1;++y){
   int index=y*w+x0;float p=bd*(x0+.5f-a.x)+bh*(y+.5f-a.y),q=cd*(x0+.5f-a.x)+ch*(y+.5f-a.y);
   for(int x=x0;x<=x1;++x,++index,p+=bd,q+=cd){
    if(p<-.00004f||q<-.00004f||p+q>1.00004f)continue;
    float z=a.z+dz*p+ez*q;if(z<=depth[index])continue;
    depth[index]=z;
    float u=a.u+du*p+eu*q,v=a.v+dv*p+ev*q;
    if(faceRow>=0){
     u=clamp(u,padU,.5f-padU);
     v=faceRow+clamp(v,padV,.25f-padV);
    }
    auto col=tex.filter(u,v,RasterRGB::filtered);
    if(skin){
     float key=a.key+(b.key-a.key)*p+(c.key-a.key)*q;
     float edge=a.edge+(b.edge-a.edge)*p+(c.edge-a.edge)*q;
     col.light(key,edge);
    }else if(mat.kind==1)col.eyes();
    lit[index]=col.color();
    if constexpr(wishing)wish.visible[index]=emitter;
   }
  }
 }
 void borders(float stroke){
  // A two-pass chamfer field makes a constant-width, round cutout, independent
  // of model scale. The dark keyline remains visible on light content.
  const int N=w*h,big=30000;
  distance.resize(N);
  int* t=distance.data();
  for(int j=0;j<N;++j)t[j]=lit[j]?0:big;
  for(int y=1;y<h-1;y++)for(int i=y*w+1,last=i+w-2;i<last;i++)if(t[i]){
   t[i]=min(min(t[i-1],t[i-w])+3,min(t[i-w-1],t[i-w+1])+4);
  }
  for(int y=h-2;y>0;--y)for(int i=y*w+w-2,last=i-w+2;i>last;--i)if(t[i]){
   t[i]=min(t[i],min(min(t[i+1],t[i+w])+3,min(t[i+w-1],t[i+w+1])+4));
  }
  const float dark=clamp(.012f*px,max(1.f,.795f*res),max(max(1.f,.795f*res),min(stroke*.96f,1.52f*res)));
  float r0=dark+stroke,edgeLimit=max(1.5f,px*.064f);
  // All pixels at the same integer chamfer distance have the same
  // premultiplied edge colour. Convert it once for this width and DPI.
  int extent=int((r0+1)*3);
  outline.resize(extent+1);
  for(int j=1;j<=extent;j++){
   float d=j*(1.f/3.f)-.5f;
   float alpha=sat(r0+.5f-d);
   float inside=sat(dark+.5f-d);
   outline[j]=pixel(blend(0xffffff,0x342231,stroke>.001f?inside:1.f),alpha);
  }
  for(int y=1;y<h-1;y++)for(int j=y*w+1,last=j+w-2;j<last;++j){
   if(!t[j]){
    float farDepth=min(min(depth[j-1],depth[j+1]),min(depth[j-w],depth[j+w]));
    float bias=depth[j]-farDepth;
    if(bias>edgeLimit){
     float shade=farDepth<-1e5f?.20f:.22f*smooth(edgeLimit,edgeLimit*2.3f,bias);
     lit[j]=0xff000000u|blend(lit[j]&0xffffff,0x211726,shade);
    }
   }else if(t[j]<=extent)lit[j]=outline[t[j]];
  }
 }
public:
 bool reducedSamples=false;
 bool fromRig()const{return !verts.empty();}
 vector<C> pixels;
 float offX=0,offY=0,res=1;
 R bounds={},outlineBox={},fitBox={};int W=0,H=0;
 float muzzleFacing=0;
 V muzzleAxis{},mouth{},eye[2]{},cheek[2]{},emit[2]{},sparkAcross[2]{},tendril[2]{};
 float visible[2]{};
 void render(int id,const Pose& pose,View view,float size,float scale=1,V shift={}){
  auto& rig=model(id);auto& theme=themes[id];
  Mat bones[maxBones];rig.skin(pose,bones,view.headYaw,view.tailYaw,view.tailLift,view.detail);
  bool economy=reducedSamples&&optional(id);
  int ss=(size*scale<=328.f?2:1);
  if(size*scale<=46)ss=economy?2:3;
  if(economy&&size*scale>=136)ss=1;
  res=scale*ss;
  px=size*res;
  float unit=px/theme.unit;
  Projection camera(view,id);
  if(id==Ember){
   // Matched points on the upper lip and lower jaw in bind space.
   Vec top=bones[6].point({0,.403378f,.177700f});
   Vec bottom=bones[7].point({0,.379471f,.148629f});
   mouth=camera.apply(mix(top,bottom,.35f),view)*(size/theme.unit);
   Vec forward=bones[6].normal({0,0,1}).unit();
   muzzleAxis=camera.apply(top+forward,view)-camera.apply(top,view);
   muzzleFacing=camera.z.dot(forward);
  }
  if(view.play.weight>0&&(id==Turtle||id==Piplup||id==Karp)){
   // Authored on the animated lower beak / lip, never the cursor.
   int joint=id==Turtle?3:id==Piplup?13:4;
   Vec lip=id==Turtle?Vec{0,.289f,.217f}:id==Piplup?Vec{0,.219f,.147f}:Vec{0,.390f,.391f};
   Vec p=bones[joint].point(lip);
   mouth=camera.apply(p,view)*(size/theme.unit);
  }
  Vec normalX=camera.x*camera.cr-camera.y*camera.sr,normalY=camera.x*camera.sr+camera.y*camera.cr,axisZ=camera.z;
  float paper=id==Jirachi?wishLight(view.play):0.f;
  float glow=max(paper,view.crownLight);
  Vec key=Vec{-.42f,-.76f,.57f}.unit();
  float l=1e6f,t=1e6f,r=-1e6f,b=-1e6f;
  verts.resize(rig.vertices.size());
  float grip=view.snare+(1-view.snare)*view.vines;
  float exposure[2]={grip,grip};
  const Vine* curves[2]={};
  Vine animated[2];
  int stalk=id==Snivy?Vine::collar:Vine::bulb;
  bool lashing=false;
  R support={1e6f,1e6f,-1e6f,-1e6f};
  if(id==Bulb||id==Snivy)for(int k=0;k<2;k++){
   tendril[k]={};
   float attack=(1-grip)*view.strike[k].length;
   exposure[k]+=attack;
   if(exposure[k]<=.0001f)continue;
   if(id==Snivy&&attack>.0001f){
    animated[k].lash(k,view.strike[k],attack/exposure[k],camera,view,bones[stalk]);
    curves[k]=&animated[k];lashing=true;
   }else curves[k]=id==Snivy?&Vine::leafSide(k):&Vine::side(k);
   Vec end=bones[stalk].point(curves[k]->along(exposure[k]));
   tendril[k]=camera.apply(end,view)*(size/theme.unit);
  }
  int j=0;
  for(auto& v:rig.vertices){
   int part=rig.parts[j];
   Vec p{},n{};
   if(part==3||part==4){
    int side=part-3;
    if(!curves[side]){++j;continue;}
    curves[side]->skin(v,bones[stalk],exposure[side],p,n);
   }else for(int k=0;k<4&&v.w[k];++k){
    const Mat& a=bones[v.bone[k]];
    p+=a.point(v.pos)*v.w[k];n+=a.normal(v.norm)*v.w[k];
   }
   if(part==2){
    // The packed tail flame has an authored root-to-tip texture coordinate.
    float k=sq(sat(1-v.v)),phase=view.fire;
    p.x+=k*(.011f*sin(phase*14+v.v*7)+.006f*sin(phase*19.3f-v.v*3));
    p.y+=k*.006f*cos(phase*12.5f+v.v*8);
    p.z+=k*(.013f*cos(phase*16.7f)+.008f*sin(phase*23.f));
   }
   view.rounded.fold(p,n,camera.center);
   auto xy=camera.apply(p,view);
   Part& a=verts[j++];
   a.x=xy.x*unit+shift.x*ss;a.y=xy.y*unit+shift.y*ss;
   a.z=camera.z.dot(camera.grounded(p,view)-camera.center)*view.zoom*unit;
   if(abs(a.x)>px*3||abs(a.y)>px*3){a.x=0;a.y=0;}
   a.u=v.u;a.v=v.v;
   if(id==Emolga){
    if(part==1){
     // Compress the open cell on the way to a closed eye. Use the
     // closed cell on the authored face atlas during sleep and tumbling.
     float close=sat(view.eyeClosure);
     a.v=close>.749f?v.v+1.f:.12f+(v.v+.88f)*(1+.45f*close);
    }else if(part==5)a.v=v.v+2.f;
   }
   if(part==1&&id==Karp&&view.closed){a.u+=.5f;}
   if(part==2)a.v+=.048f*sin(view.fire*13.f+v.u*9.1f+v.v*3.9f)*sin(pi*v.v);
   n=n.unit();Vec nn{normalX.dot(n),normalY.dot(n),axisZ.dot(n)};
   float k=nn.dot(key),rim=sq(1-sat(abs(nn.z)));
   a.key=.777f+.115f*smooth(-.16f,.115f,k)+.161f*sat(.55f+k*.66f)+.058f*rim;
   a.edge=.27f+.18f*rim+.95f*smooth(.72f,1.f,k);
   if(lashing&&part!=3&&part!=4){
    support.left=min(support.left,a.x);support.right=max(support.right,a.x);
    support.top=min(support.top,a.y);support.bottom=max(support.bottom,a.y);
   }
   l=min(l,a.x);r=max(r,a.x);t=min(t,a.y);b=max(b,a.y);
  }
  // Project the centres of the skinned eyelids before viewport rounding.
  // The little closed-eye expression follows the actual head and its roll.
  if(view.dazed>.001f){
   for(int k=0;k<2;k++){
    V sum{};
    for(int i:rig.lids[k])sum+=V{verts[i].x-shift.x*ss,verts[i].y-shift.y*ss};
    eye[k]=sum/(res*float(max(size_t(1),rig.lids[k].size())));
   }
  }
  float stroke=view.rim*res,margin=stroke+max(5.f,.02f*px+3);
  // A stable border for the soft light. Its alpha can change without
  // cropping the top point or moving the portrait as a wish begins.
  if(id==Jirachi)margin=max(margin,.115f*px+2*res);
  outlineBox=inset({(l-ss*shift.x)/res,(t-ss*shift.y)/res,(r-ss*shift.x)/res,(b-ss*shift.y)/res},-view.rim-1.4f);
  // At an edge let only the tip of a passing strike clip. Moving the
  // feet to make room for a whip snapped the pet away from the pointer.
  fitBox=lashing?inset({(support.left-ss*shift.x)/res,(support.top-ss*shift.y)/res,
                         (support.right-ss*shift.x)/res,(support.bottom-ss*shift.y)/res},-view.rim-1.4f):outlineBox;
  int ox=int(floor((l-margin)/ss))*ss,oy=int(floor((t-margin)/ss))*ss;
  int block=ss*8;
  w=(int(r+margin-ox)/block+1)*block;
  h=(int(b+margin-oy)/block+1)*block;
  if(w<2||h<2||w>4096||h>4096)invalidData("Invalid 3D bounds");
  offX=(ox-ss*shift.x)/res;offY=(oy-ss*shift.y)/res;
  for(auto& v:verts){v.x-=ox;v.y-=oy;}
  lit.assign(w*h,0);depth.assign(w*h,-1e7f);
  if(glow>0)wish.begin(w*h);
  for(auto& f:rig.faces){
   if(f.flags){
    int part=rig.parts[f.v[0]];
    if(part<3||part>4||!curves[part-3])continue;
   }
   const auto& material=rig.surfaces[f.mat];
   float row=-1;
   if(id==Emolga){
    if(material.kind==1)row=view.eyeClosure>.749f?.5f:0.f;
    if(material.kind==6)row=view.smile>.45f?.25f:0.f;
   }
   if(glow>0){
    BYTE emitter=BYTE(WishLighting::emitter(rig.vertices[f.v[0]].bone[0],view.crownLight>0&&material.kind==0));
    if(emitter)for(auto k:f.v)include(wish.box[emitter-1],{verts[k].x,verts[k].y},0);
    triangle<true>(verts[f.v[0]],verts[f.v[1]],verts[f.v[2]],material,row,emitter);
   }else triangle(verts[f.v[0]],verts[f.v[1]],verts[f.v[2]],material,row);
  }
  // Cull the far cheek against both its own normal and the front
  // surface. The arc must never shine through the other side of the head.
  visible[0]=visible[1]=0;
  if((id==Pika||id==Emolga)&&view.charge>.001f)for(int k=0;k<2;k++){
   int face=id==Emolga?6:5;
   float s=k?1.f:-1.f;
   Vec p=bones[face].point(id==Emolga?Vec{s*7.f,17.50f,6.76f}:rig.cheek[k]);
   Vec normal=bones[face].normal(id==Emolga?Vec{s*.645f,-.437f,.579f}:rig.facing[k]).unit();
   V q=camera.apply(p,view)*unit;
   cheek[k]=q/res;
   // Build a small electric zigzag in the head's bind frame. Both
   // axes use the cheek's parent bone and the same 3D projection.
   // No screen-facing bias or time-dependent rotation.
   Vec ray{k?.91f:-.91f,-.657f,-.355f};
   Vec up{0,-.43f,.90f};
   if(id==Emolga){ray={s*98.f,-46.f,23.f};up={0,31.f,-95.f};}
   up=(up-ray*(up.dot(ray)/ray.dot(ray))).unit();
   // The Emolga bind frame uses centimetres, including its transverse
   // axis. Normalising that vector alone would flatten the lightning.
   if(id==Emolga)up=up*100.f;
   auto axis=[&](Vec local){
    return (camera.apply(p+bones[face].normal(local),view)-camera.apply(p,view));
   };
   emit[k]=axis(ray);sparkAcross[k]=axis(up);
   int a=int(q.x-ox+shift.x*ss),b=int(q.y-oy+shift.y*ss);
   if(a<0||a>=w||b<0||b>=h)continue;
   float gap=(depth[b*w+a]-camera.z.dot(p-camera.center)*view.zoom*unit)/px;
   visible[k]=smooth(-.035f,id==Emolga?.246f:.318f,camera.z.dot(normal))*(1-smooth(.041f,.103f,gap));
  }
  borders(stroke);
  if(glow>0)wish.illuminate(lit,w,h,px,paper,view.play.phase,view.crownLight);
  W=w/ss;H=h/ss;
  float dpi=res/ss;
  pixels.resize(W*H);
  if(ss==1)std::copy(lit.begin(),lit.end(),pixels.begin());
  else if(ss==2){
   // Keep all four subpixels. The two 16-bit lanes in each sum have
   // room for 4*255, so there is no cross-channel carry or rounding.
   constexpr C lanes=0x00ff00ff;
   for(int y=0;y<H;y++){
    const C* src=lit.data()+2*y*w;
    for(int x=0;x<W;x++,src+=2){
     C a=src[0],b=src[1],c=src[w],d=src[w+1];
     C rb=(a&lanes)+(b&lanes)+(c&lanes)+(d&lanes);
     C ag=((a>>8)&lanes)+((b>>8)&lanes)+((c>>8)&lanes)+((d>>8)&lanes);
     pixels[y*W+x]=((rb>>2)&lanes)|(((ag>>2)&lanes)<<8);
    }
   }
  }else{
   int count=ss*ss;
   for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    int a=0,r0=0,g=0,b0=0;
    for(int v=0;v<ss;++v)for(int u=0;u<ss;++u){
     C c=lit[(y*ss+v)*w+x*ss+u];
     a+=c>>24;r0+=(c>>16)&255;g+=(c>>8)&255;b0+=c&255;
    }
    pixels[y*W+x]=((a/count)<<24)|((r0/count)<<16)|((g/count)<<8)|(b0/count);
   }
  }
  bounds=rect(offX,offY,W/dpi,H/dpi);
 }
 V grip(int id,float side)const{
  V result;float best=-1e9f;
  // Project the moving paw (snout for the quadruped, flyer and fish).
  for(int index:model(id).grips){
   auto& a=verts[index];V p{offX+a.x/res,offY+a.y/res};
   float distance=p.x*side-p.y*.11f;
   if(distance>best){best=distance;result=p;}
  }
  return result;
 }
 R at(V p)const{return {bounds.left+p.x,bounds.top+p.y,bounds.right+p.x,bounds.bottom+p.y};}
 void draw(Paint& g,V point,int slot=0,float alpha=1,bool reuse=false)const{
  if(!W||alpha<=.001f)return;
  g.stamp(slot,pixels.data(),W,H,at(point),alpha,reuse);
 }
};
}
