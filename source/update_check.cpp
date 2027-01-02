// Exercise real same-folder replacement and rollback using only expendable
// copies of this inert console program. Never open a desktop cursor or edit prefs.
#include "../engine/install.hpp"
#include <fstream>
using namespace trail;
using namespace trail::releases;
namespace {
Bytes read(const wstring& path){
 std::ifstream stream(path,std::ios::binary);
 return Bytes(std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>());
}
bool write(const wstring& file,const Bytes& bytes){
 std::ofstream f(file,std::ios::binary);f.write((const char*)bytes.data(),bytes.size());return f.good();
}
int host(int mode){
 auto bytes=read(module());
 if(bytes.empty())return 30;
 bytes.push_back(uint8_t(mode)); // new and old have visibly different hashes
 Package pkg{};pkg.size=uint32_t(bytes.size());
 if(!hashBytes(bytes.data(),bytes.size(),pkg.hash)||!matches(bytes,pkg))return 31;
 bytes[0]^=1;
 if(matches(bytes,pkg))return 32;
 bytes[0]^=1;
 Progress progress;
 Handoff tx;
 if(mode==3)pkg.hash[1]^=1;
 auto status=tx.prepare(bytes,pkg,progress);
 if(mode==3)return status==Result::Untrusted?0:33;
 if(status!=Result::Prepared)return 40+int(status);
 if(mode==2){
  SetEvent(tx.cancel);
  if(WaitForSingleObject(tx.child,10000)!=WAIT_OBJECT_0)return 34;
  DeleteFileW(tx.worker.c_str());return 0;
 }
 if(!tx.accept(mode==4||mode==5||mode==6,mode==0||mode==4||mode==6||mode==7,mode==6||mode==7))return 35;
 return 0;
}
int resumed(DWORD pid,const wstring& token,bool restored){
 Handoff tx;
 if(!tx.resume(pid,token))return 50;
 auto self=read(module());
 if(self.empty())return 51;
 if(!restored&&self.back()==1)return 52; // simulate a candidate which cannot initialize
 int flags=int(WaitForSingleObject(tx.active,0)==WAIT_OBJECT_0)+
           2*int(WaitForSingleObject(tx.visible,0)==WAIT_OBJECT_0)+4*int(tx.wasMinimized());
 if(!SetEvent(tx.started))return 53;
 for(int i=0;i<400&&regular(tx.worker);i++)Sleep(20);
 if(regular(tx.worker))return 54;
 return write(directory(module())+L"result",{uint8_t(restored),uint8_t(flags)})?0:55;
}
int test(int mode,const Bytes& self){
 auto dir=directory(module())+L"update-test-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(mode);
 if(!CreateDirectoryW(dir.c_str(),nullptr))return 60;
 auto exe=dir+L"\\PokeTrail.exe",report=dir+L"\\result";
 if(!CopyFileW(module().c_str(),exe.c_str(),TRUE))return 61;
 Handle child;
 if(!startProcess(exe,L"--fixture "+std::to_wstring(mode),child))return 62;
 DWORD code=0;
 if(WaitForSingleObject(child,40000)!=WAIT_OBJECT_0||!GetExitCodeProcess(child,&code))return 63;
 if(code)return int(code);
 bool cancelled=mode==2||mode==3;
 if(!cancelled){
  for(int i=0;i<750&&read(report).size()!=2;i++)Sleep(20);
  int flags=mode==0?2:mode==4?3:mode==5?1:mode==6?7:mode==7?6:0;
  if(read(report)!=Bytes{uint8_t(mode==1),uint8_t(flags)})return 64;
  DeleteFileW(report.c_str());
 }
 auto expected=self;
 if(!cancelled&&mode!=1)expected.push_back(uint8_t(mode));
 if(read(exe)!=expected)return 65;
 for(int i=0;i<200&&!DeleteFileW(exe.c_str());i++)Sleep(20);
 if(!RemoveDirectoryW(dir.c_str()))return 66;
 return 0;
}
}
int wmain(int argc,wchar_t** argv){
 if(argc==3&&!wcscmp(argv[1],L"--fixture"))return host(_wtoi(argv[2]));
 if(argc==4){
  DWORD pid=wcstoul(argv[2],nullptr,10);
  if(!wcscmp(argv[1],L"--apply-update")){Handoff t;return t.apply(pid,argv[3]);}
  return resumed(pid,argv[3],!wcscmp(argv[1],L"--update-restored"));
 }
 auto bytes=read(module());
 if(bytes.empty()||tokenOK(L"..\\bad")||tokenOK(L"0000"))return 70;
 {
  Handoff previous,candidate;
  wchar_t token[33];swprintf_s(token,L"%032lx",GetCurrentProcessId());
  if(!previous.init(token,true))return 76;
  // A pre-3.0 updater holds the original events, without .minimized.
  previous.minimized.reset();
  if(!SetEvent(previous.visible)||!candidate.init(token,false)||candidate.wasMinimized()||
     WaitForSingleObject(candidate.visible,0)!=WAIT_OBJECT_0)return 77;
  printf("PASS legacy upgrade without a taskbar-state event\n");
 }
 for(int mode=0;mode<=7;mode++){
  int error=test(mode,bytes);
  printf("case %d: %d\n",mode,error);
  if(error)return error;
 }
 printf("PASS replace, rollback, cancel, reject modified file, active/paused and hidden/visible/minimized flags\n");
 if(argc==2){
  auto data=read(argv[1]);Release r;
  if(!readFeed(data.data(),data.size(),r,authentic)||r.version!=current)return 71;
  if(!matches(read(L"../release/PokeTrail.exe"),r.windows))return 72;
  if(!matches(read(L"../site/dist/download/PokeTrail-"+label(current)+L"-macOS.zip"),r.mac))return 73;
  for(size_t i=0;i<data.size();i++){
   if(readFeed(data.data(),i,r,authentic))return 74;
   data[i]^=1;
   if(readFeed(data.data(),data.size(),r,authentic)||r.version!=0)return 75;
   data[i]^=1;
  }
  data.push_back(0);if(readFeed(data.data(),data.size(),r,authentic))return 76;
  printf("PASS signed release, both package hashes, all truncations and %zu mutations rejected\n",data.size()-1);
 }
 return 0;
}
