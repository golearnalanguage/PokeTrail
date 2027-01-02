// Included inside TrailApp. AppKit actions and presentation stay on main.
-(void)prepareLibrary:(NSView*)base{
 packQueue=[NSOperationQueue new];[packQueue setMaxConcurrentOperationCount:2];
 packTitle=caption(base,@"",NSMakeRect(47,394,389,34),24,true);
 packInfo=caption(base,@"",NSMakeRect(48,361,470,25),14);
 [packTitle setTextColor:[NSColor blackColor]];[packInfo setTextColor:[NSColor blackColor]];
 installPack=[NSButton buttonWithTitle:@"下载并使用" target:self action:@selector(download:)];
 removePack=[NSButton buttonWithTitle:@"卸载" target:self action:@selector(remove:)];
 [installPack setFont:[NSFont systemFontOfSize:13]];[removePack setFont:[NSFont systemFontOfSize:12]];
 [base addSubview:installPack];[base addSubview:removePack];
}
-(int)selection{return optional(browsing)?browsing:prefs.theme;}
-(void)layoutPages{
 for(int i=0;i<Total;i++){
  double x=2+(i%Count)*83+498*pages.offset(i);
  BOOL outside=x>=498||x<=-79;
  if(!outside)[pets[i]setFrame:NSMakeRect(x,0,79,84)];
  [pets[i]setHidden:outside];
 }
}
-(void)turnPage:(id)sender{
 pages.turn(int([sender tag]));stripTime=now();
 [self layoutPages];[self schedule:60];
}
-(void)displayLibrary{
 int i=[self selection];
 auto& state=packState;
 bool waiting=state.occupied(i);
 bool missing=i!=prefs.theme||!state.present(i);
 bool update=state.update(i);
 if(portraitView->speciesID!=i||portraitView->placeholder!=missing){
  portraitView->last=0;portraitView->spin=0;portraitView->previewMode=NO;portraitView->tapped=NO;
  portraitView->pressing=NO;
  portraitView->demo.doubleTime=clamp(float([NSEvent doubleClickInterval]),.2f,.81f);
  portraitView->demo.id=-1;
 }
 portraitView->speciesID=i;portraitView->placeholder=missing;
 [portraitView setNeedsDisplay:YES];
 [replay setHidden:missing];
 [packTitle setHidden:!missing];[packInfo setHidden:!missing];
 [installPack setHidden:!optional(i)||(state.present(i)&&!update)];
 [removePack setHidden:!state.removable(i)];
 [installPack setEnabled:!waiting];
 [removePack setEnabled:!waiting];
 [installPack setFrame:missing?NSMakeRect(43,312,133,35):NSMakeRect(34,387,104,31)];
 [removePack setFrame:missing?NSMakeRect(184,312,80,35):NSMakeRect(34,426,76,29)];
 [removePack setTitle:state.busy==i&&state.task==catalog::Task::Remove?@"卸载中…":@"卸载"];
 NSString* action=update?@"更新资源":state.broken[i]?@"重新下载":@"下载并使用";
 if(state.fromDisk(i))action=update?@"离线更新":@"离线安装";
 if(state.queued(i))action=@"排队中…";
 else if(state.busy==i&&state.task==catalog::Task::Install)action=state.fromDisk(i)?@"导入中…":@"下载中…";
 [installPack setTitle:action];
 if(missing){
  [packTitle setStringValue:[NSString stringWithFormat:@"No. %04d    %@",themes[i].dex,species(i)]];
  NSString* message=state.broken[i]?@"资源需要修复":@"尚未下载资源";
  if(state.queued(i))message=@"等待安装…";
  else if(state.busy==i&&state.task==catalog::Task::Install)message=state.fromDisk(i)?@"正在导入并校验资源…":@"正在下载并校验资源…";
  else if(state.busy==i&&state.task==catalog::Task::Remove)message=@"正在卸载…";
  else if(state.present(i))message=@"正在载入模型…";
  else if(state.fromDisk(i))message=@"已找到离线资源，无需联网";
  else if(!state.broken[i]&&state.available[i].revision)
   message=[NSString stringWithFormat:@"尚未下载资源    ·    %.1f MB",state.available[i].length()/1000000.];
  [packInfo setStringValue:message];
 }
 for(int j=0;j<Total;j++){
  bool installed=state.present(j);
  NSString* text=species(j);
  if(!installed||state.update(j)||state.occupied(j))
   text=[NSString stringWithFormat:@"%@ %@",text,state.occupied(j)?@"…":installed?@"↑":@"↓"];
  [pets[j]setTitle:text];
  [pets[j]setToolTip:!installed?@"查看资源和下载":state.update(j)?@"有新资源可更新":species(j)];
  [pets[j]setState:j==i?NSControlStateValueOn:NSControlStateValueOff];
  [names[j]setHidden:!installed];
  [names[j]setState:prefs.theme==j?NSControlStateValueOn:NSControlStateValueOff];
 }
}
-(void)activate:(int)i{
 if(valid(i)){library.active.reset();homePet=i;}
 prefs.theme=i;browsing=-1;
 // An input event can arrive before the next timer. Rebase the live body
 // now, while this generation's immutable model is held by the UI.
 if(running){
  auto p=pointer();overlay->live.reset(i,p.x,p.y,float(prefs.size));
  buttons=0;lastButton=lastMove=now();
 }
 [self save];lastMove=now();
}
-(void)libraryDone:(BOOL)reading{
 if(closing)return;
 auto job=reading?std::move(readerJob):std::move(packJob);
 if(!job)return;
 auto task=job->task;
 int i=job->id,selected=[self selection];
 auto& state=packState;
 if(reading)state.reading=-1;else state.busy=-1;
 if(job->index[Count].revision)state.announce(job->index);
 NSString* error=nil;
 if(task==catalog::Task::Refresh){
  if(packReport){
   if(job->error!=catalog::Error::None)error=packs::reason(job->error);
   else{
    int count=0;
    for(int j=Count;j<Total;j++)if(state.update(j))count++;
    if(count)[self updateCaption:[NSString stringWithFormat:@"%d 只伙伴可更新",count]];
#ifdef TRAIL_LOCAL
    else [self updateCaption:@"已是最新版本"];
    latestTimer=[NSTimer timerWithTimeInterval:2.6 target:self selector:@selector(clearLatest:) userInfo:nil repeats:NO];
    [[NSRunLoop mainRunLoop]addTimer:latestTimer forMode:NSRunLoopCommonModes];
#endif
   }
#ifdef TRAIL_LOCAL
   manualCheck=checking=NO;
   if(error)[self updateCaption:@"检查并更新"];
#endif
   packReport=NO;
  }
 }else{
  state.completed(i,task,job->error,job->item);
  if(job->error!=catalog::Error::None){
   if(task==catalog::Task::Load&&!state.broken[i]&&selected==i)browsing=-1;
   if(job->disk.revision&&job->error==catalog::Error::Integrity){
    state.forget(i);
    error=[NSString stringWithFormat:@"%@ 离线包不完整，请在线重试或重新解压。",species(i)];
   }else error=packs::reason(job->error);
  }else if(task==catalog::Task::Remove){
   if(prefs.theme==i){[self activate:homePet];if(optional(selected))browsing=selected;}
  }else if(job->rig&&(selected==i||prefs.theme==i)){
   library.active=std::move(job->rig);
   [self activate:i];if(selected!=i&&optional(selected))browsing=selected;
  }
 }
 [self refill];
 catalog::Request next;
 if(state.next([self selection],prefs.theme,packReport,bool(packJob),next))[self process:next.id task:next.task];
 if(error)notify(@"伙伴资源",error);
}
-(void)process:(int)i task:(catalog::Task)task{
 using T=catalog::Task;
 if(closing||(task!=T::Refresh&&!optional(i)))return;
 bool load=task==T::Load;
 if(load&&(!packState.present(i)||readerJob||packState.occupied(i)))return;
 if(task==T::Remove&&!packState.removable(i))return;
 if(!load&&packJob){packState.defer(i,task);[self refill];return;}
 auto work=std::make_shared<packs::Job>(i,task,optional(i)?packState.installed[i]:catalog::Entry{});
 if(task==T::Install&&packState.fromDisk(i))work->disk=packState.offline[i];
 work->wanted=i==[self selection]||i==prefs.theme;
 if(load){packState.reading=i;readerJob=work;}
 else{packState.task=task;packState.busy=i;packJob=work;}
 __weak TrailApp* app=self;
 [packQueue addOperationWithBlock:^{
  @autoreleasepool{packs::run(work,^{
   [[NSOperationQueue mainQueue]addOperationWithBlock:^{[app libraryDone:load];}];
  });}
 }];
 [self refill];
}
-(void)download:(id)sender{
 int i=[self selection];
 if(optional(i)&&(!packState.present(i)||packState.update(i)))
  [self process:i task:catalog::Task::Install];
}
-(void)remove:(id)sender{[self process:[self selection] task:catalog::Task::Remove];}
-(void)choose:(id)sender{
 int next=int([sender tag]);if(!known(next))return;
 if(sender==pets[next]&&(pages.moving()||!pages.includes(next))){
  [self displayLibrary];return;
 }
 // Menu selection reveals the appropriate page; a background download
 // finishing never changes the page the user is browsing.
 if(!pages.includes(next)){
  if([panel isVisible]&&![panel isMiniaturized])pages.reveal(next);
  else pages.reset(next);
  stripTime=now();[self layoutPages];
  if(pages.moving())[self schedule:60];
 }
 if(valid(next)||prefs.theme==next){
  if(next!=prefs.theme)[self activate:next];
  browsing=-1;
  portraitView->previewMode=NO;
 }else{
  browsing=next;
  if(packState.present(next))[self process:next task:catalog::Task::Load];
 }
 if(readerJob)readerJob->wanted=readerJob->id==[self selection];
 if(packJob)packJob->wanted=packJob->id==[self selection]||packJob->id==prefs.theme;
 [self refill];lastMove=now();
}
