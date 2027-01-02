#pragma once
#include "catalog.hpp"
#include "rig.hpp"
#include "preferences.hpp"
#include "update.hpp"

namespace trail::catalog {
using releases::Bytes;
using releases::Progress;
struct LocalFile {
 HANDLE handle=INVALID_HANDLE_VALUE;
 LocalFile(const wstring& path,DWORD mode,DWORD disposition){
  handle=CreateFileW(path.c_str(),mode,mode==GENERIC_READ?FILE_SHARE_READ:0,nullptr,disposition,
   FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
 }
 LocalFile(const LocalFile&)=delete;
 ~LocalFile(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
 bool read(Bytes& out,size_t limit,bool prefix=false){
  if(handle==INVALID_HANDLE_VALUE)return false;
  BY_HANDLE_FILE_INFORMATION info{};
  if(!GetFileInformationByHandle(handle,&info)||info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)
     ||info.nFileSizeHigh||!info.nFileSizeLow||info.nFileSizeLow>limit)return false;
  auto n=prefix?min(DWORD(headerSize),info.nFileSizeLow):info.nFileSizeLow;
  DWORD got=0;out.resize(n);
  return ReadFile(handle,out.data(),n,&got,nullptr)&&got==n;
 }
};
inline bool directory(const wstring& path,bool create=false){
 if(path.empty())return false;
 if(create&&!CreateDirectoryW(path.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
 auto flags=GetFileAttributesW(path.c_str());
 return flags!=INVALID_FILE_ATTRIBUTES&&(flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))==FILE_ATTRIBUTE_DIRECTORY;
}
struct Store {
 wstring base;
 wstring source;
 static wstring nearby(){
  wchar_t path[32768];auto n=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
  if(!n||n>=std::size(path))return L"";
  wstring file(path,n);
  return file.substr(0,file.find_last_of(L"\\/"))+L"\\CompanionStore";
 }
 explicit Store(wstring root=folder(),wstring feed=nearby()):base(move(root)),source(move(feed)){}
 wstring cache()const{return base+L"\\Companions";}
 static wstring name(int id){return std::to_wstring(themes[id].dex);}
 wstring file(int id)const{return cache()+L"\\"+name(id)+L".ptp";}
 bool ready(bool make=false)const{return directory(base,make)&&directory(cache(),make);}
 void installed(Status& status)const{
  status.installed={};status.broken={};
  if(!ready())return;
  for(int id=Count;id<Total;id++){
   auto path=file(id);WIN32_FILE_ATTRIBUTE_DATA attrs{};
   if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&attrs))continue;
   Bytes prefix;
   LocalFile input(path,GENERIC_READ,OPEN_EXISTING);
   Entry entry;
   if(input.read(prefix,maxPayload+headerSize,true)&&parse(id,prefix.data(),prefix.size(),entry,releases::authentic)&&
       !attrs.nFileSizeHigh&&attrs.nFileSizeLow==entry.length())status.installed[id]=entry;
   else status.broken[id]=true;
  }
 }
 wstring ignored(int id)const{return file(id)+L".removed";}
 static bool readNearby(const wstring& dir,const wstring& resource,size_t n,Bytes& bytes){
  if(!directory(dir))return false;
  LocalFile input(dir+L"\\"+resource,GENERIC_READ,OPEN_EXISTING);
  return input.read(bytes,n)&&bytes.size()==n;
 }
 // Only the separately extracted ZIP opts in to bulk import. The ordinary
 // preview feed also contains a catalogue, but keeps install-on-click.
 wstring bundle()const{
  for(const auto& path:{source,base.empty()?wstring():base+L"\\CompanionStore"}){
   if(!directory(path))continue;
   LocalFile marker(path+L"\\install-all.txt",GENERIC_READ,OPEN_EXISTING);
   Bytes tag;if(marker.read(tag,4096))return path;
  }
  return {};
 }
 void scan(Status& status)const{
  installed(status);
  auto dir=bundle();if(dir.empty())return;
  List entries{};Bytes bytes;
  if(!readNearby(dir,L"catalog-1.bin",indexSize,bytes)||
     !readIndex(bytes.data(),bytes.size(),entries,releases::authentic)){
   status.invalidBundle=true;return;
  }
  array<bool,Total> removed{};
  if(ready())for(int i=Count;i<Total;i++)
   removed[i]=GetFileAttributesW(ignored(i).c_str())!=INVALID_FILE_ATTRIBUTES;
  status.offer(entries,removed);
 }
 bool fetch(const wstring& resource,size_t n,Bytes& bytes,Progress& progress)const{
  if(progress.cancel)return false;
#ifdef TRAIL_LOCAL
  bool ok=readNearby(source,resource,n,bytes);
  if(ok&&n>indexSize)progress.percent=100;
  return ok&&!progress.cancel;
#else
  return releases::get(L"/download/companions/"+resource,bytes,DWORD(n),progress);
#endif
 }
 Error refresh(List& out,Progress& progress)const{
  Bytes index;
  if(!fetch(L"catalog-1.bin",indexSize,index,progress))return Error::Offline;
  progress.percent=-1;
  return readIndex(index.data(),index.size(),out,releases::authentic)?Error::None:Error::Integrity;
 }
 bool replace(int id,const Bytes& bytes,Progress& progress)const{
  if(!optional(id)||!ready(true)||progress.cancel)return false;
  wstring dest=file(id),stage=dest+L".part";
  // A failed transfer cannot replace a working installation. CREATE_NEW
  // and OPEN_REPARSE_POINT also prevent writing through a stale link.
  auto attrs=GetFileAttributesW(stage.c_str());
  if(attrs!=INVALID_FILE_ATTRIBUTES){
   if((attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!DeleteFileW(stage.c_str()))return false;
  }
  bool ok=false;
  {
   LocalFile out(stage,GENERIC_WRITE,CREATE_NEW);DWORD done=0;
   if(out.handle==INVALID_HANDLE_VALUE)return false;
   ok=WriteFile(out.handle,bytes.data(),DWORD(bytes.size()),&done,nullptr)&&done==bytes.size()&&FlushFileBuffers(out.handle);
  }
  if(ok&&!progress.cancel&&MoveFileExW(stage.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
   DeleteFileW(ignored(id).c_str());return true;
  }
  DeleteFileW(stage.c_str());return false;
 }
 Error remove(int id,bool remember=false)const{
  if(!optional(id)||!ready())return Error::Storage;
  auto path=file(id);
  auto attrs=GetFileAttributesW(path.c_str());
  const bool missing=attrs==INVALID_FILE_ATTRIBUTES;
  if(missing?GetLastError()!=ERROR_FILE_NOT_FOUND:bool(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return Error::Storage;
  // The import folder may be read-only. Record the user's choice in
  // their cache without ever changing or deleting the supplied ZIP.
  if(remember){
   LocalFile mark(ignored(id),GENERIC_WRITE,CREATE_NEW);
   if(mark.handle==INVALID_HANDLE_VALUE&&GetLastError()!=ERROR_FILE_EXISTS)return Error::Storage;
  }
  if(missing||DeleteFileW(path.c_str()))return Error::None;
  if(remember)DeleteFileW(ignored(id).c_str());
  return Error::Storage;
 }
};
struct Work {
 int id;
 Task task;
 Progress progress;
 std::atomic<bool> done{false},wanted{true};
 Error error=Error::None;
 Entry prior{},item{},disk{};
 List index{};
 std::shared_ptr<const Rig> rig;
 Work(int which,Task what,const Entry& local={}):id(which),task(what),prior(local){}
 Error execute(const Store& store){
  if(progress.cancel)return Error::Cancelled;
  if(task==Task::Refresh)return store.refresh(index,progress);
  if(!optional(id))return Error::Unavailable;
  if(task==Task::Remove)return store.remove(id,true);
  Bytes bytes;
  const Entry* expected=nullptr;
  if(task==Task::Install){
   if(disk.revision)expected=&disk;
   else{
    auto e=store.refresh(index,progress);if(e!=Error::None)return e;
    expected=&index[id];
   }
   if(expected->revision<prior.revision||
       (expected->revision==prior.revision&&!expected->same(prior)))return Error::Old;
   auto key=Store::name(id)+L"-"+std::to_wstring(expected->revision)+L".ptp";
   progress.percent=0;
   if(disk.revision){
    if(!Store::readNearby(store.bundle(),key,expected->length(),bytes))return Error::Integrity;
    progress.percent=100;
   }else if(!store.fetch(key,expected->length(),bytes,progress))return Error::Offline;
  }else{
   if(!store.ready())return Error::Integrity;
   LocalFile f(store.file(id),GENERIC_READ,OPEN_EXISTING);
   if(!f.read(bytes,maxPayload+headerSize))return Error::Integrity;
   if(prior.revision)expected=&prior;
  }
  if(progress.cancel)return Error::Cancelled;
  if(!validate(id,bytes.data(),bytes.size(),expected,item,releases::authentic,releases::hashBytes))return Error::Integrity;
  // The user may switch during an install. A signed but unselected pack
  // only needs to be persisted. Never instantiate a gallery of rigs.
  std::shared_ptr<Rig> model;
  if(wanted){
   model=std::make_shared<Rig>();
   model->load(id,bytes.data()+headerSize,item.body.size);model->revision=item.revision;
  }
  if(progress.cancel)return Error::Cancelled;
  if(task==Task::Install&&!store.replace(id,bytes,progress))return Error::Storage;
  rig=move(model);return Error::None;
 }
 void run(const Store& store)noexcept{
  try{error=execute(store);}catch(const std::bad_alloc&){error=Error::Unavailable;}
  catch(...){error=Error::Integrity;}
  done.store(true,std::memory_order_release);
 }
};
// A serialized worker. It owns no windows, renderers or user settings.
// Closing a panel does not hand a dangling callback to a network thread.
struct Queue {
 Store store;
 std::shared_ptr<Work> job;
 std::thread worker;
 void start(int id,Task task,const Entry& prior={},bool wanted=true,const Entry& disk={}){
  if(job)throw std::runtime_error("Companion worker busy");
  auto w=std::make_shared<Work>(id,task,prior);w->wanted=wanted;w->disk=disk;
  worker=std::thread([w,source=store](){w->run(source);});
  job=move(w);
 }
 std::shared_ptr<Work> poll(){
  if(!job||!job->done.load(std::memory_order_acquire))return {};
  worker.join();return move(job);
 }
 void cancel(){if(job)job->progress.cancel=true;}
 ~Queue(){cancel();if(worker.joinable())worker.join();}
};
}
