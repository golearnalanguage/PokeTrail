// One-time material bake. The native Windows version decodes the source
// PNGs with WIC. Ship those same resolved materials to macOS and WebAssembly.
#include "bake.hpp"
using namespace trail;
int main(){
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 library.load();
 for(int i=0;i<Count;i++){
  auto& rig=model(i);Reader r(i);
  char target[80];sprintf_s(target,"../bin/model%d.bin",i);fp=fopen(target,"wb");if(!fp)return 2;
  bake::write(fp,rig,r);
  if(fclose(fp))return 3;
 }
 CoUninitialize();
}
