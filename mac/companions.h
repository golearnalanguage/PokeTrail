#pragma once
#import "update.h"
#include "../engine/catalog.hpp"
#include <atomic>
#include <errno.h>

// All model I/O and decoding after launch runs on background workers. There is
// no mutable cross-thread access to the active rig or any AppKit object.
namespace pt::packs {
using namespace trail::catalog;
using pt::upgrade::path;
using pt::upgrade::join;
inline NSString* support(){
 return join(NSHomeDirectory(),@"Library/Application Support/PokeTrail");
}
inline NSString* cache(){return join(support(),@"Companions");}
inline NSString* file(int i){return join(cache(),[NSString stringWithFormat:@"%d.ptp",themes[i].dex]);}
inline bool ready(bool create=false){
 auto root=cache();
 if(create&&![[NSFileManager defaultManager]createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:nullptr])return false;
 return upgrade::directory(support())&&upgrade::directory(root);
}
inline void installedPacks(Status& status){
 status.installed={};status.broken={};
 if(!ready())return;
 for(int i=Count;i<Total;i++){
  struct stat st{};NSString* p=file(i);
  if(lstat(path(p),&st))continue;
  status.broken[i]=true;
  if(!S_ISREG(st.st_mode)||st.st_size<headerSize||st.st_size>maxPayload+headerSize)continue;
  int fd=open(path(p),O_RDONLY|O_NOFOLLOW);
  if(fd<0)continue;
  uint8_t prefix[headerSize];
  auto got=read(fd,prefix,sizeof(prefix));close(fd);
  Entry entry;
  if(got==sizeof(prefix)&&parse(i,prefix,sizeof(prefix),entry,upgrade::authentic)&&
     entry.length()==uint64_t(st.st_size)){
   status.installed[i]=entry;status.broken[i]=false;
  }
 }
}
inline NSString* ignored(int i){return [NSString stringWithFormat:@"%@.removed",file(i)];}
inline NSString* bundle(){
 auto parent=[upgrade::installed() stringByDeletingLastPathComponent];
 for(int n=0;n<2;n++){
  auto dir=join(n?support():parent,@"CompanionStore");
  if(upgrade::directory(dir)&&upgrade::bounded(join(dir,@"install-all.txt"),4096))return dir;
 }
 return nil;
}
inline void scan(Status& status){
 installedPacks(status);
 NSString* dir=bundle();if(!dir)return;
 auto data=upgrade::bounded(join(dir,@"catalog-1.bin"),indexSize);
 List entries{};
 if(!readIndex(static_cast<const uint8_t*>([data bytes]),[data length],entries,upgrade::authentic)){
  status.invalidBundle=true;return;
 }
 array<bool,Total> removed{};
 if(ready())for(int i=Count;i<Total;i++){
  struct stat st{};removed[i]=lstat(path(ignored(i)),&st)==0;
 }
 status.offer(entries,removed);
}
inline bool hash(const uint8_t* p,size_t n,releases::Digest& digest){
 return n<=maxPayload&&CC_SHA256(p,unsigned(n),digest.data())!=nullptr;
}
struct Job {
 int id;
 Task task;
 Entry prior{},item{},disk{};
 List index{};
 std::shared_ptr<const Rig> rig;
 Error error=Error::None;
 std::atomic<bool> cancelled{false},wanted{true};
 Job(int i,Task t,Entry e):id(i),task(t),prior(e){}
 void decode(NSData* data){
  if(cancelled){error=Error::Cancelled;return;}
  auto bytes=static_cast<const uint8_t*>([data bytes]);
  const Entry& expected=task==Task::Install?index[id]:prior;
  if(!validate(id,bytes,[data length],&expected,item,upgrade::authentic,hash)){
   error=Error::Integrity;return;
  }
  std::shared_ptr<Rig> r;
  if(wanted){
   r=std::make_shared<Rig>();
   r->load(id,bytes+headerSize,item.body.size);r->revision=item.revision;
  }
  if(cancelled){error=Error::Cancelled;return;}
  if(task==Task::Install&&(!ready(true)||![data writeToFile:file(id) atomically:YES])){
   error=Error::Storage;return;
  }
  if(task==Task::Install)unlink(path(ignored(id)));
  rig=std::move(r);
 }
 void local(){
  if(cancelled||!optional(id)){error=Error::Cancelled;return;}
  if(task==Task::Load){
   decode(ready()?upgrade::bounded(file(id),maxPayload+headerSize):nullptr);
  }else if(task==Task::Remove){
   if(!ready()){error=Error::Storage;return;}
   int fd=open(path(ignored(id)),O_WRONLY|O_NOFOLLOW|O_CREAT|O_EXCL,0600);
   if(fd>=0)close(fd);
   else if(errno!=EEXIST){error=Error::Storage;return;}
   if(unlink(path(file(id)))!=0&&errno!=ENOENT){
    if(fd>=0)unlink(path(ignored(id)));
    error=Error::Storage;
   }
  }
 }
};
using Handle=std::shared_ptr<Job>;
using Done=void(^)(void);
using Received=void(^)(NSData*);
inline void fetch(NSString* name,size_t length,const Handle& job,Received received){
 if(job->cancelled){received(nil);return;}
#ifdef TRAIL_LOCAL
 // Keep the local feed outside the application bundle and its code seal.
 auto folder=join([upgrade::installed() stringByDeletingLastPathComponent],@"CompanionStore");
 if(!upgrade::directory(folder))folder=join(support(),@"CompanionStore");
 auto data=upgrade::bounded(join(folder,name),length);
 received([data length]==length?data:nil);
#else
 auto url=[NSURL URLWithString:[NSString stringWithFormat:@"https://poketrail.pages.dev/download/companions/%@",name]];
 auto request=[NSURLRequest requestWithURL:url cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:12.];
 auto config=[NSURLSessionConfiguration ephemeralSessionConfiguration];
 [config setTimeoutIntervalForResource:length==indexSize?18.:100.];
 auto session=[NSURLSession sessionWithConfiguration:config delegate:[PTUpdateDelegate new] delegateQueue:nil];
 auto task=[session downloadTaskWithRequest:request completionHandler:^(NSURL* p,NSURLResponse* response,NSError* error){
  @autoreleasepool {
   bool ok=!error&&p&&[[response URL]isEqual:url]&&[(NSHTTPURLResponse*)response statusCode]==200;
   NSData* data=ok?upgrade::bounded([p path],length):nil;
   received([data length]==length?data:nil);
  }
 }];
 [task resume];[session finishTasksAndInvalidate];
#endif
}
inline void run(Handle job,Done done){
 if(job->task==Task::Load||job->task==Task::Remove){
  job->local();done();return;
 }
 if(job->task==Task::Install&&job->disk.revision){
  int i=job->id;auto& item=job->disk;
  if(!optional(i)){job->error=Error::Unavailable;done();return;}
  if(item.revision<job->prior.revision||(item.revision==job->prior.revision&&!item.same(job->prior))){
   job->error=Error::Old;done();return;
  }
  job->index[i]=item;
  auto key=[NSString stringWithFormat:@"%d-%u.ptp",themes[i].dex,item.revision];
  auto data=upgrade::bounded(join(bundle(),key),item.length());
  if(data)job->decode(data);else job->error=Error::Integrity;
  done();return;
 }
 fetch(@"catalog-1.bin",indexSize,job,^(NSData* data){
  if(!data){job->error=Error::Offline;done();return;}
  if(!readIndex(static_cast<const uint8_t*>([data bytes]),[data length],job->index,upgrade::authentic)){
   job->error=Error::Integrity;done();return;
  }
  if(job->task==Task::Refresh){done();return;}
  int i=job->id;
  if(!optional(i)){job->error=Error::Unavailable;done();return;}
  auto& item=job->index[i];
  if(item.revision<job->prior.revision||
     (item.revision==job->prior.revision&&!item.same(job->prior))){
   job->error=Error::Old;done();return;
  }
  auto key=[NSString stringWithFormat:@"%d-%u.ptp",themes[i].dex,item.revision];
  fetch(key,item.length(),job,^(NSData* bytes){
   if(bytes)job->decode(bytes);else job->error=Error::Offline;
   done();
  });
 });
}
inline NSString* reason(Error e){
 switch(e){
 case Error::Storage:return @"请检查磁盘空间和伙伴目录的写入权限。";
 case Error::Old:return @"资源版本较旧。已保留现有伙伴。";
 case Error::Integrity:return @"校验未通过。请重新下载这只伙伴。";
 case Error::Offline:
#ifdef TRAIL_LOCAL
  return @"找不到完整的本地 CompanionStore 资源库。";
#else
  return @"伙伴下载未完成。可重试或从官网获取「伙伴离线包」。";
#endif
 default:return @"暂时无法加载，请稍后重试。";
 }
}
}
