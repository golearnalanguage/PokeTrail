#pragma once
#include "../engine/rig.hpp"
namespace trail::bake {
inline void write(FILE* fp,const Rig& rig, Reader r, int limit=512){
  auto put=[&](const void* p,size_t n){if(fwrite(p,1,n,fp)!=n)throw std::runtime_error("pack write error");};
  auto num=[&](int a){put(&a,4);};
  r.take(8);put("TRAIL2M1",8);auto header=r.pos;
  int dex=r.next<int>(),nb=r.next<int>(),nv=r.next<int>(),nt=r.next<int>(),nm=r.next<int>(),ni=r.next<int>(),nc=r.next<int>();
  r.take(nb*sizeof(Bone)+nv*sizeof(Vertex)+nt*sizeof(Triangle));put(header,r.pos-header);
  r.take(nm*sizeof(Shader));
  for(int t=0;t<ni;t++){auto n=r.next<UINT>();r.take(n);}
  for(auto& m:rig.surfaces){
   int n=0;while(std::max(m.levels[n].w,m.levels[n].h)>limit)++n;
   auto& p=m.levels[n];num(m.kind);num(p.w);num(p.h);put(p.pixels.data(),p.w*p.h*4);
  }
  put(r.pos,r.left);printf("%03d %d bones, %d faces, %d clips, %ld bytes\n",dex,nb,nt,nc,ftell(fp));
}
}
