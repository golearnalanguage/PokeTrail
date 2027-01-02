// Build optional data and the list portraits. This tool is never linked into
// the app. Portraits are intentionally not resources for the large stage.
#include "bake.hpp"
#include "../engine/render.hpp"
#include "../engine/check.hpp"
using namespace trail;
static vector<BYTE> read(const char* name) {
 FILE* stream=fopen(name,"rb");if(!stream)throw std::runtime_error(name);
 fseek(stream,0,SEEK_END);long size=ftell(stream);rewind(stream);
 vector<BYTE> bytes(size);
 if(fread(bytes.data(),1,size,stream)!=size)throw std::runtime_error(name);
 fclose(stream);return bytes;
}
static void portrait(int id){
 const float yaw[]={26,34,18,26,39,23};
 const float lengths[]={58,60,61,59,62,63};
 Pose p;auto& r=model(id);r.sample(p,0,.154f);
 View v;v.yaw=-yaw[id-Count]*rad;v.rim=1.4f;v.pitch=.089f;
 Body b;b.render(id,p,v,lengths[id-Count],3);
 for(int i=0;i<b.W*b.H;++i) {
  C& pixel=b.pixels[i];unsigned a=pixel>>24;
  if(a&&a!=255)pixel=(a<<24)|rgb(((pixel>>16)&255)*255.f/a,((pixel>>8)&255)*255.f/a,(pixel&255)*255.f/a);
 }
 wchar_t name[96];swprintf_s(name,L"../assets/catalog/%03d.png",themes[id].dex);
 writeImage(name,b.W,b.H,(BYTE*)b.pixels.data(),true);
}
static void survey(int id){
 auto& r=model(id);Paint g;Surface s;
 int rows=int(r.clips.size());s.create(g,1200,rows*110);
 g.begin();g.clear(0xe4e5e6,1);int row=0;
 Body b;
 for(auto& pair:r.clips){
  int key=pair.first;
  g.fill(rect(0,row*110.f,1200,110),0xffffff,(row%2)?.5f:.16f);
  g.text(std::to_wstring(key),{35,55.f+row*110},14,0x151516,1,Paint::Title,.5f);
  for(int j=0;j<8;j++){
   Pose p; r.sample(p,0,.15f);r.sample(p,key,(j+.25f)/8);
   View v;v.yaw=j>3?-1.31f:-.46f;v.pitch=.11f;v.rim=1;
   b.render(id,p,v,83);V at{140.f+j*140,55.f+row*110};
   float floor=at.y+themes[id].center*83.f/themes[id].unit;
   g.line({at.x-59,floor},{at.x+59,floor},0x747a83,.32f);
   b.draw(g,at);
  }
  row++;
 }
 check(g.end());wchar_t name[92];swprintf_s(name,L"../checks/poses%03d.png",themes[id].dex);
 snap(name,s);
}
static void generate(){
 ComPtr<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
 for(int i=Count;i<Total;i++){
  int dex=themes[i].dex;
  char name[128];sprintf_s(name,"../build/optional/%03d.pet",dex);
  vector<BYTE> src=read(name);Reader rd(src.data(),src.size());
  Rig rig;rig.loadBody(i,rd,wic.Get());
  sprintf_s(name,"../build/optional/%03d.rig",dex);
  FILE* f=fopen(name,"wb");if(!f)throw std::runtime_error(name);
  bake::write(f,rig,rd);if(fclose(f))throw std::runtime_error(name);
  vector<BYTE> packed=read(name);auto active=std::make_shared<Rig>();
  active->load(i,packed.data(),packed.size());library.active=active;
  printf("grips=%zu\n",active->grips.size());
  portrait(i);survey(i);
 }
}
int main(){
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 try{generate();}catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());return 1;}
 CoUninitialize();return 0;
}
