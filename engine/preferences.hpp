#pragma once
#include "core.hpp"
namespace trail {
inline wstring folder(){
 PWSTR tmp=nullptr;
 if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&tmp)))return L"";
 auto r=wstring(tmp)+L"\\PokeTrail";CoTaskMemFree(tmp);return r;
}
struct PreferencesFile {
 wstring dir;
 bool saved=false;
 PreferencesFile():dir(folder()){}
 Settings load()const{
  Settings cfg;
  FILE* f=dir.empty()?nullptr:_wfopen((dir+L"\\settings.ini").c_str(),L"rb");
  if(!f)return cfg;
  // Pre-2.2.1 files still carry nap. Never use it to opt out of fading or sleep.
  int size,speed,theme,outline,effects,legacyNap,keep,night;
  if(fscanf(f,"PokeTrail 1\nsize=%d\nspeed=%d\nspecies=%d\noutline=%d\neffects=%d\nnap=%d\nkeep=%d\nnight=%d",
       &size,&speed,&theme,&outline,&effects,&legacyNap,&keep,&night)==8){
   cfg.size=clamp(size,Smallest,Biggest);cfg.power=clamp(speed,0,100);cfg.theme=known(theme)?theme:Pika;
   cfg.outline=outline!=0;cfg.keep=keep!=0;cfg.effects=effects!=0;cfg.night=night!=0;
   int distance=0,autoFade=1;
   if(fscanf(f,"\ndistance=%d",&distance)==1)cfg.distance=clamp(distance,0,MaxDistance);
   if(fscanf(f,"\nautoFade=%d",&autoFade)==1)cfg.autoFade=autoFade!=0;
  }
  fclose(f);return cfg;
 }
 bool write(const Settings& s)const{
  if(dir.empty())return false;
  CreateDirectoryW(dir.c_str(),nullptr);
  auto temp=dir+L"\\settings.tmp",file=dir+L"\\settings.ini";
  auto f=_wfopen(temp.c_str(),L"wb");if(!f)return false;
  auto n=fprintf(f,"PokeTrail 1\nsize=%d\nspeed=%d\nspecies=%d\noutline=%d\neffects=%d\nnap=%d\nkeep=%d\nnight=%d\ndistance=%d\nautoFade=%d\n",
   s.size,s.power,s.theme,int(s.outline),int(s.effects),1,int(s.keep),int(s.night),s.distance,int(s.autoFade));
  return !fclose(f)&&n>0&&MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
 }
};
}
