#pragma once
#include "pointer.hpp"
namespace trail {
struct Earlier{
 const wchar_t *type,*mutex,*exe;
};
constexpr Earlier editions[]={
 {L"PokeTrail.Desktop.2.4.0",L"Local\\PokeTrail.Desktop.2.4.0",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.8",L"Local\\PokeTrail.Desktop.2.3.8",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.7",L"Local\\PokeTrail.Desktop.2.3.7",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.6",L"Local\\PokeTrail.Desktop.2.3.6",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.5",L"Local\\PokeTrail.Desktop.2.3.5",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.4",L"Local\\PokeTrail.Desktop.2.3.4",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.3",L"Local\\PokeTrail.Desktop.2.3.3",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.2",L"Local\\PokeTrail.Desktop.2.3.2",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.1",L"Local\\PokeTrail.Desktop.2.3.1",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.3.0",L"Local\\PokeTrail.Desktop.2.3.0",L"PokeTrail.exe"},
 {L"PokeTrail.Desktop.2.2.1",L"Local\\PokeTrail.Desktop.2.2.1",L"PokeTrail-2.2.1.exe"},
 {L"PokeTrail.Desktop.2.2.0",L"Local\\PokeTrail.Desktop.2.2.0",L"PokeTrail-2.2.0.exe"},
 {L"PokeTrail.Desktop.2.1.1",L"Local\\PokeTrail.Desktop.2.1.1",L"PokeTrail-2.1.1.exe"},
 {L"PokeTrail.Desktop.2.1.0",L"Local\\PokeTrail.Desktop.2.1.0",L"PokeTrail-2.1.0.exe"},
 {L"PokeTrail.Desktop.2.0.1",L"Local\\PokeTrail.Desktop.2.0.1",L"PokeTrail-2.0.1.exe"},
 {L"PokeTrail.Desktop.2.0",L"Local\\PokeTrail.Desktop.2.0",L"PokeTrail-2.0.exe"},
 {L"PokeTrail.Desktop.1.9",L"Local\\PokeTrail.Desktop.1.9",L"PokeTrail-1.9.exe"},
 {L"PokeTrail.Desktop.1.8",L"Local\\PokeTrail.Desktop.1.8",L"PokeTrail-1.8.exe"},
 {L"PokeTrail.Desktop.1.7",L"Local\\PokeTrail.Desktop.1.7",L"PokeTrail-1.7.exe"},
 {L"PokeTrail.Desktop.1.6",L"Local\\PokeTrail.Desktop.1.6",L"PokeTrail-1.6.exe"},
 {L"PokeTrail.Desktop.1.5",L"Local\\PokeTrail.Desktop.1.5",L"PokeTrail-1.5.exe"},
 {L"PokeTrail.Desktop.1.4",L"Local\\PokeTrail.Desktop.1.4",L"PokeTrail-1.4.exe"},
 {L"PokeTrail.Desktop.1.3",L"Local\\PokeTrail.Desktop.1.3",L"PokeTrail-1.3.exe"},
 {L"PokeTrail.Desktop.1.2",L"Local\\PokeTrail.Desktop.1.2",L"PokeTrail-1.2.exe"},
 {L"PokeTrail.Desktop.1.1",L"Local\\PokeTrail.Desktop.1.1",L"PokeTrail-1.1.exe"},
 {L"PokeTrail.Desktop.1",  L"Local\\PokeTrail.Desktop.1",  L"PokeTrail.exe"}
};
inline const Earlier* earlier(const wchar_t* type){
 for(auto& e:editions)if(!wcscmp(e.type,type))return &e;
 return nullptr;
}
inline HWND earlierWindow(){
 for(auto& e:editions)if(HWND w=FindWindowW(e.type,nullptr))return w;
 return nullptr;
}
inline bool reserveEarlier(Handle& lock,const wchar_t* name){
 HANDLE token=CreateMutexW(nullptr,FALSE,name);
 DWORD error=GetLastError();
 if(!token||error==ERROR_ALREADY_EXISTS){
  if(token)CloseHandle(token);
  return false;
 }
 lock.reset(token);
 return true;
}

enum class OldExit{Other,Waiting,Done};
inline OldExit leaveEarlierVersion(HWND previous){
 wchar_t name[120]{};
 if(!GetClassNameW(previous,name,120))return OldExit::Other;
 const Earlier* e=earlier(name);
 if(!e)return OldExit::Other;
 DWORD pid=0;GetWindowThreadProcessId(previous,&pid);
 Handle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid));
 wstring oldPath(32768,0),path=module();DWORD len=DWORD(oldPath.size());
 wstring expected=path.substr(0,path.find_last_of(L"\\/")+1)+e->exe;
 DWORD current=0;
 if(!proc.h||pid==GetCurrentProcessId()||
    !QueryFullProcessImageNameW(proc.h,0,oldPath.data(),&len)||
    _wcsicmp(oldPath.c_str(),expected.c_str())!=0){
  return OldExit::Other;
 }
 GetWindowThreadProcessId(previous,&current);
 if(current!=pid)return OldExit::Other;
 if(!PostMessageW(previous,WM_CLOSE,0,0)||WaitForSingleObject(proc.h,2200)!=WAIT_OBJECT_0){
  return OldExit::Waiting;
 }
 return OldExit::Done;
}
}
