#pragma once
#include "pointer.hpp"
#include "update.hpp"

namespace trail::releases {
// The panel downloads, verifies and starts a temporary *verified* copy of the
// new build. That copy prepares both files before asking the panel to quit.
// This fixed protocol must remain compatible with earlier v1 clients.
inline wstring directory(const wstring& path){return path.substr(0,path.find_last_of(L"\\/")+1);}
inline bool tokenOK(const wstring& id){
 return id.size()==32&&id.find_first_not_of(L"0123456789abcdef")==wstring::npos;
}
inline bool regular(const wstring& name){
 DWORD flags=GetFileAttributesW(name.c_str());
 return flags!=INVALID_FILE_ATTRIBUTES&&!(flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
inline bool image(HANDLE process,const wstring& expected){
 wstring path(32768,0);DWORD n=DWORD(path.size());
 return process&&QueryFullProcessImageNameW(process,0,path.data(),&n)&&!_wcsicmp(path.c_str(),expected.c_str());
}
inline bool fileHash(const wstring& path,Handle& lock,Package& package){
 lock.reset(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                       FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 if(lock.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(lock,&info)||
    (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||
    info.nFileSizeHigh||!info.nFileSizeLow||info.nFileSizeLow>packageLimit)return false;
 Bytes data(info.nFileSizeLow);DWORD count=0;
 if(!ReadFile(lock,data.data(),info.nFileSizeLow,&count,nullptr)||count!=info.nFileSizeLow)return false;
 package.size=count;
 return hashBytes(data.data(),data.size(),package.hash);
}
inline bool lockedMatch(const wstring& path,const Package& expected,Handle& lock){
 Package found{};
 return fileHash(path,lock,found)&&found.size==expected.size&&found.hash==expected.hash;
}
inline bool startProcess(const wstring& path,const wstring& args,Handle& process){
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 wstring cmd=L"\""+path+L"\" "+args;
 if(!CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;
 CloseHandle(pi.hThread);process.reset(pi.hProcess);
 AllowSetForegroundWindow(pi.dwProcessId);
 return true;
}
struct OwnedFile {
 wstring path;
 bool owned=false;
 explicit OwnedFile(wstring p):path(std::move(p)){}
 ~OwnedFile(){if(owned)DeleteFileW(path.c_str());}
 bool copy(const wstring& source){return owned=!!CopyFileW(source.c_str(),path.c_str(),TRUE);}
 bool store(const Bytes& data){
  Handle h(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
  if(h.h==INVALID_HANDLE_VALUE)return false;
  owned=true;DWORD written=0;
  return WriteFile(h,data.data(),DWORD(data.size()),&written,nullptr)&&written==data.size()&&FlushFileBuffers(h);
 }
 bool replace(const wstring& dest){
  // Retry transient locks, including the old pointer guard and antivirus scans.
  for(int i=0;i<65;++i){
   if(MoveFileExW(path.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
    owned=false;return true;
   }
   DWORD e=GetLastError();
   if(e!=ERROR_ACCESS_DENIED&&e!=ERROR_SHARING_VIOLATION&&e!=ERROR_LOCK_VIOLATION)break;
   Sleep(80);
  }
  return false;
 }
};
inline void cleanupWhenExited(DWORD pid,const wstring& worker){
 // Only an identified sibling process, never an arbitrary command-line path.
 HANDLE h=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!image(h,worker)){if(h)CloseHandle(h);return;}
 try{
  std::thread([h,worker](){
   Handle process(h);
   if(WaitForSingleObject(process,90000)==WAIT_OBJECT_0)
    for(int i=0;i<20&&!DeleteFileW(worker.c_str())&&GetLastError()!=ERROR_FILE_NOT_FOUND;i++)Sleep(100);
  }).detach();
 }catch(...){CloseHandle(h);}
}

struct Handoff {
 wstring id,base,exe,worker;
 Handle ready,commit,cancel,active,visible,minimized,started,child;
 bool committed=false;
 ~Handoff(){
  if(!committed&&child.h){
   SetEvent(cancel);
   cleanupWhenExited(GetProcessId(child),worker);
  }
 }
 bool init(const wstring& token,bool create){
  if(!tokenOK(token))return false;
  id=token;
  auto dir=directory(module());
  base=dir+L"PokeTrail-"+id;
  exe=dir+L"PokeTrail.exe";
  worker=base+L".update.exe";
  auto event=[&](Handle& h,const wchar_t* suffix){
   auto name=L"Local\\PokeTrail.Upgrade."+id+suffix;
   SetLastError(0);
   HANDLE e=create?CreateEventW(nullptr,TRUE,FALSE,name.c_str()):
                     OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,name.c_str());
   DWORD error=GetLastError();h.reset(e);
   return e&&(!create||error!=ERROR_ALREADY_EXISTS);
  };
  // Optional so a 2.x parent can still start this version or roll back.
  if(!event(minimized,L".minimized"))minimized.reset();
  return event(ready,L".ready")&&event(commit,L".commit")&&event(cancel,L".cancel")&&
         event(active,L".active")&&event(visible,L".visible")&&event(started,L".started");
 }
 bool wasMinimized()const{
  return minimized.h&&WaitForSingleObject(minimized.h,0)==WAIT_OBJECT_0;
 }
 bool accept(bool running,bool open,bool iconic=false){
  if(!child.h||WaitForSingleObject(child,0)!=WAIT_TIMEOUT||
     (running&&!SetEvent(active))||(open&&!SetEvent(visible))||
     (open&&iconic&&minimized.h&&!SetEvent(minimized)))return false;
  return committed=!!SetEvent(commit);
 }
 Result prepare(const Bytes& data,const Package& expected,Progress& progress){
  uint8_t random[16]{};
  if(BCryptGenRandom(nullptr,random,sizeof(random),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)return Result::StartFailed;
  wstring token;
  for(auto b:random){token+=L"0123456789abcdef"[b>>4];token+=L"0123456789abcdef"[b&15];}
  if(!init(token,true))return Result::StartFailed;
  if(_wcsicmp(module().c_str(),exe.c_str())||!regular(exe)||
     (GetFileAttributesW(exe.c_str())&FILE_ATTRIBUTE_READONLY))return Result::ReadOnly;
  OwnedFile stage(worker);
  if(!stage.store(data))return Result::ReadOnly;
  Handle lock;
  if(!lockedMatch(worker,expected,lock))return Result::Untrusted;
  if(progress.cancel||!startProcess(worker,L"--apply-update "+std::to_wstring(GetCurrentProcessId())+L" "+id,child))
   return Result::StartFailed;
  stage.owned=false;
  HANDLE events[]={ready,child};
  for(int i=0;i<300&&!progress.cancel;i++){
   DWORD result=WaitForMultipleObjects(2,events,FALSE,100);
   if(result==WAIT_OBJECT_0)return Result::Prepared;
   if(result!=WAIT_TIMEOUT){
    DWORD code=0;GetExitCodeProcess(child,&code);
    lock.reset();stage.owned=true;
    return code==11?Result::ReadOnly:Result::StartFailed;
   }
  }
  return Result::StartFailed;
 }
 // Executed only by the verified helper. Do not change the installed file
 // unless the original UI explicitly commits AND exits normally.
 int apply(DWORD pid,const wstring& token){
  if(!init(token,false)||_wcsicmp(module().c_str(),worker.c_str()))return 10;
  Handle parent(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid));
  if(!image(parent,exe))return 10;
  OwnedFile next(base+L".pending"),backup(base+L".previous");
  Package original{},incoming{};
  {
   Handle heldOld,heldNew,a,b;
   if(!fileHash(exe,heldOld,original)||!fileHash(worker,heldNew,incoming)||
      !next.copy(worker)||!backup.copy(exe)||!lockedMatch(next.path,incoming,a)||
      !lockedMatch(backup.path,original,b))return 11;
  }
  HANDLE gates[]={cancel,commit,parent};
  if(!SetEvent(ready)||WaitForMultipleObjects(3,gates,FALSE,60000)!=WAIT_OBJECT_0+1||
     WaitForSingleObject(parent,30000)!=WAIT_OBJECT_0)return 12;
  DWORD code=0;
  if(!GetExitCodeProcess(parent,&code)||code!=0)return 12;
  // The original may have been modified externally during shutdown.
  {
   Handle lock;
   if(!lockedMatch(exe,original,lock)){backup.owned=false;return 13;}
  }
  auto launch=[&](bool rollback){
   Handle lock,app;
   if(!lockedMatch(exe,rollback?original:incoming,lock))return false;
   if(!startProcess(exe,wstring(rollback?L"--update-restored ":L"--update-complete ")+
                    std::to_wstring(GetCurrentProcessId())+L" "+id,app))return false;
   HANDLE events[]={started,app};
   DWORD state=WaitForMultipleObjects(2,events,FALSE,45000);
   if(state==WAIT_OBJECT_0+1)return false;
   // Never replace or terminate a slow, still-running instance.
   if(state!=WAIT_OBJECT_0)backup.owned=false;
   return true;
  };
  if(next.replace(exe)){
   if(launch(false))return 0;
   Handle verified;
   if(!lockedMatch(backup.path,original,verified)){backup.owned=false;return 14;}
   verified.reset();
   if(!backup.replace(exe)){backup.owned=false;return 14;}
  }
  ResetEvent(started);
  return launch(true)?0:15;
 }
 bool resume(DWORD pid,const wstring& token){
  if(!init(token,false)||_wcsicmp(module().c_str(),exe.c_str()))return false;
  Handle owner(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid));
  if(!image(owner,worker)||WaitForSingleObject(commit,0)!=WAIT_OBJECT_0)return false;
  cleanupWhenExited(pid,worker);
  return true;
 }
};

struct Job {
 Progress progress;
 Release release;
 Handoff transfer;
 Result result=Result::Network;
 std::atomic<bool> done{false};
 bool install=false;
 Result work(){
  if(!install)return checkFeed(release,progress);
  if(release.version<=current)return Result::Untrusted;
  Bytes bytes;
  progress.percent=0;
  if(!get(L"/download/PokeTrail-"+label(release.version)+L".exe",bytes,release.windows.size,progress))
   return Result::Network;
  progress.percent=100;
  if(!matches(bytes,release.windows))return Result::Untrusted;
  if(progress.cancel)return Result::StartFailed;
  progress.percent=101;
  return transfer.prepare(bytes,release.windows,progress);
 }
 void run(){
  try{result=work();}catch(...){result=Result::StartFailed;}
  done=true;
 }
};
}
