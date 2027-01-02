#pragma once
#include "studio.hpp"
#include "companions.hpp"

namespace trail::catalog {
// Selection and activation are deliberately separate. An unavailable item
// may own the stage while the live pointer keeps the previous companion.
struct Collection {
 // A slow or offline distribution source cannot stall the read of an
 // already installed file. Only one job on either lane can own an ID.
 Queue queue,reader;
 void cancel(){queue.cancel();reader.cancel();}
 int home=Pika;
 bool report=false;
 std::function<void()> wake;
 void open(Studio& ui){
  queue.store.scan(ui.packs);
  if(ui.packs.invalidBundle)ui.tell(L"离线包目录校验失败，请重新下载并完整解压",6);
  library.active.reset();
  int id=ui.cfg.theme;
  if(valid(id))home=id;
  else{
   if(ui.packs.present(id)){
    Work load(id,Task::Load,ui.packs.installed[id]);load.run(queue.store);
    if(load.error==Error::None)library.active=move(load.rig);
    else ui.packs.completed(id,Task::Load,load.error,{});
   }
   if(!library.active){
    ui.cfg.theme=home;ui.browseOnly(id);
    ui.tell(L"上次的伙伴资源不可用，已切回内置伙伴",5);
   }
  }
  ui.pages.reset(ui.selected());
  ui.onSelection=[this,&ui](){
   if(auto& job=reader.job)job->wanted=job->id==ui.selected();
   if(auto& job=queue.job)job->wanted=job->id==ui.selected()||job->id==ui.cfg.theme;
  };
  ui.onPack=[this,&ui](int id,Task task){request(ui,id,task);};
 }
 void request(Studio& ui,int id,Task task){
  if(task!=Task::Refresh&&!optional(id))return;
  bool load=task==Task::Load;
  if(load&&(!ui.packs.present(id)||reader.job||ui.packs.occupied(id)))return;
  if(task==Task::Remove&&!ui.packs.removable(id))return;
  if(!load&&queue.job){
   ui.packs.defer(id,task);return;
  }
  try{
   if(load){
    reader.store=queue.store;
    reader.start(id,task,ui.packs.installed[id]);ui.packs.reading=id;
   }else{
    const bool local=task==Task::Install&&ui.packs.fromDisk(id);
    queue.start(id,task,optional(id)?ui.packs.installed[id]:Entry{},id==ui.selected()||id==ui.cfg.theme,
                local?ui.packs.offline[id]:Entry{});
    ui.packs.busy=id;ui.packs.task=task;ui.packs.progress=-1;
   }
   if(wake)wake();
  }catch(...){
   ui.tell(L"暂时无法启动资源任务，请重试",4);
   if(task==Task::Load)ui.browse=-1;
  }
 }
 void refresh(Studio& ui,bool manual=false){
  report=report||manual;
  if(!queue.job&&!ui.packs.pending.empty()){
   // Start imports before any network timeout, even without Internet.
   ui.packs.pending.push_back({-1,Task::Refresh});poll(ui);return;
  }
  request(ui,-1,Task::Refresh);
 }
 void finished(Studio& ui,Work& work){
  int id=work.id;auto job=work.task;
  auto& packs=ui.packs;
  if(job==Task::Load)packs.reading=-1;
  else{packs.busy=-1;packs.progress=-1;}
  if(work.index[Count].revision)packs.announce(work.index);
  if(job==Task::Refresh){
   if(report){
    int count=0;
    for(int i=Count;i<Total;i++)if(packs.update(i))count++;
    if(work.error!=Error::None)ui.tell(L"无法检查伙伴更新，已安装的伙伴仍可离线使用",4);
    else if(count)ui.tell(std::to_wstring(count)+L" 只伙伴可更新，选择带 ↑ 的伙伴即可更新",4);
#ifdef TRAIL_LOCAL
    else ui.confirmLatest(seconds());
#endif
   }
   report=false;return;
  }
  packs.completed(id,job,work.error,work.item);
  wstring title=themes[id].cn;
  if(work.error!=Error::None){
   if(job==Task::Load&&ui.selected()==id&&!packs.broken[id])ui.browse=-1;
   switch(work.error){
    case Error::Offline:
#ifdef TRAIL_LOCAL
     ui.tell(L"本地资源库不可用，请检查 CompanionStore 文件夹",5);
#else
     ui.tell(L"伙伴下载未完成，可重试或从官网获取「伙伴离线包」",6);
#endif
     break;
    case Error::Old:ui.tell(L"发现不同版本的旧包，已保留现有伙伴",4);break;
    case Error::Storage:ui.tell(L"无法写入伙伴目录，请检查可用空间和权限",4);break;
    case Error::Integrity:
     if(work.disk.revision){
      packs.forget(id);
      ui.tell(title+L" 离线包不完整，请在线重试或重新解压",6);
     }else ui.tell(title+L" 的资源校验未通过，请重新下载",4);
     break;
    case Error::Cancelled:break;
    default:ui.tell(L"暂时无法加载该伙伴，请重试",4);
   }
   return;
  }
  int selected=ui.selected();
  if(job==Task::Remove){
   if(ui.cfg.theme==id){
    library.active.reset();ui.setCurrent(home);
    if(optional(selected))ui.browseOnly(selected);
   }
   ui.tell(L"已卸载"+title+L"，可随时重新下载");
  }else{
   if(work.rig&&(selected==id||ui.cfg.theme==id)){
    if(valid(ui.cfg.theme))home=ui.cfg.theme;
    library.active=move(work.rig);
    ui.setCurrent(id,true);
    if(selected!=id&&optional(selected))ui.browseOnly(selected);
   }
   if(job==Task::Install)ui.tell(title+(work.prior.revision?L" 已更新":L" 已安装"));
  }
 }
 bool poll(Studio& ui){
  if(queue.job)ui.packs.progress=queue.job->progress.percent.load();
  if(auto work=reader.poll())finished(ui,*work);
  if(auto work=queue.poll())finished(ui,*work);
  Request next;
  if(ui.packs.next(ui.selected(),ui.cfg.theme,report,bool(queue.job),next))request(ui,next.id,next.task);
  return queue.job||reader.job;
 }
};
}
