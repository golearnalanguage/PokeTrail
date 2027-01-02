#pragma once
// Exercise the exact files from the standalone ZIP using a disposable
// per-user directory. No network, desktop overlay or user preferences.
static void offlineChecks(const wstring& feed){
 using namespace catalog;
 auto test=L"..\\build\\offline-qa-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
 demand(CreateDirectoryW(test.c_str(),nullptr)!=0,"test directory");
 Store store(test,feed);
 Status seed;store.scan(seed);
 demand(!seed.invalidBundle&&seed.pending.size()==Extra,"expected all six import requests");
 List listing=seed.offline;
 for(int i=Count;i<Total;i++)demand(seed.fromDisk(i)&&listing[i].revision,"incomplete offline feed");
 auto open=[&](Collection& c,Studio& u){
  c.queue.store=store;u.cfg.theme=Karp;c.open(u);c.refresh(u);waitFor(c,u);
  demand(!library.active&&u.cfg.theme==Karp,"bulk import decoded or activated a model");
 };
 {
  Collection c;auto panel=std::make_unique<Studio>();auto& u=*panel;open(c,u);
  for(int i=Count;i<Total;i++){
   demand(u.packs.present(i)&&u.packs.installed[i].same(listing[i]),"not installed");
   tapUI(u,First+i);waitFor(c,u);demand(library.active&&library.active->id==i,"offline activation");
  }
  // Removing the imported ZIP must not erase uninstall decisions.
  c.queue.store.source=L"";
  u.packs.offline={};
  tapUI(u,First+Eevee);waitFor(c,u);tapUI(u,RemovePack);waitFor(c,u);
  demand(!u.packs.present(Eevee)&&!library.active,"offline remove");
 }
 {
  Collection c;auto panel=std::make_unique<Studio>();auto& u=*panel;open(c,u);
  demand(!u.packs.present(Eevee)&&u.packs.fromDisk(Eevee),"uninstall was undone on restart");
  tapUI(u,First+Eevee);tapUI(u,GetPack);waitFor(c,u);
  demand(u.packs.present(Eevee)&&u.cfg.theme==Eevee&&library.active,"manual offline reinstall");
  tapUI(u,First+Karp);waitFor(c,u);
  // Newer signed releases must win even while the old ZIP is present.
  c.queue.store.source=L"..\\build\\test-update";c.refresh(u,true);waitFor(c,u);
  demand(u.packs.update(Piplup)&&!u.packs.fromDisk(Piplup),"new feed masked by old ZIP");
  tapUI(u,First+Piplup);waitFor(c,u);tapUI(u,GetPack);waitFor(c,u);
  demand(u.packs.installed[Piplup].revision==2,"test version two did not install");
  tapUI(u,First+Karp);waitFor(c,u);
 }
 Status fresh;store.scan(fresh);
 demand(!fresh.fromDisk(Piplup)&&fresh.pending.empty()&&fresh.installed[Piplup].revision==2,"old ZIP queued a downgrade");
 Work old(Piplup,Task::Install,fresh.installed[Piplup]);old.disk=listing[Piplup];old.run(store);
 demand(old.error==Error::Old,"offline downgrade");
 // Test bad headers and payloads on a copy. The original feed must not be modified.
 wstring local=test+L"\\CompanionStore";
 demand(directory(local,true),"alternate feed folder");
 auto copy=[&](const wstring& key){
  demand(CopyFileW((feed+L"\\"+key).c_str(),(local+L"\\"+key).c_str(),TRUE)!=0,"copy fixture");
 };
 auto damage=[&](const wstring& key){
  LocalFile f(local+L"\\"+key,GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING);
  DWORD n=0;BYTE b=0;
  demand(SetFilePointer(f.handle,-1,nullptr,FILE_END)!=INVALID_SET_FILE_POINTER&&
         ReadFile(f.handle,&b,1,&n,nullptr)&&n==1,"read fixture");
  b^=1;
  demand(SetFilePointer(f.handle,-1,nullptr,FILE_END)!=INVALID_SET_FILE_POINTER&&
         WriteFile(f.handle,&b,1,&n,nullptr)&&n==1,"damage fixture");
 };
 copy(L"install-all.txt");copy(L"catalog-1.bin");
 Store fallback(test,L"..\\build\\offline-qa-unavailable");
 Status a;fallback.scan(a);demand(a.fromDisk(Eevee),"secondary location");
 auto tryInstall=[&](int id,Error expected){
  Work w(id,Task::Install,fresh.installed[id]);w.disk=listing[id];w.wanted=false;w.run(fallback);
  demand(w.error==expected,"offline error propagation");
  Work persisted(id,Task::Load,fresh.installed[id]);persisted.run(store);
  demand(persisted.error==Error::None&&persisted.rig,"existing install did not survive");
 };
 tryInstall(Eevee,Error::Integrity);
 auto key=Store::name(Eevee)+L"-"+std::to_wstring(listing[Eevee].revision)+L".ptp";
 copy(key);
 {
  LocalFile lock(store.file(Eevee),GENERIC_READ,OPEN_EXISTING);
  tryInstall(Eevee,Error::Storage);
 }
 damage(key);tryInstall(Eevee,Error::Integrity);
 damage(L"catalog-1.bin");
 Status bad;fallback.scan(bad);demand(bad.invalidBundle&&bad.pending.empty(),"invalid index imported");
 // Already imported files remain usable when the source disappears.
 Store cacheOnly(test,L"");
 for(int i=Count;i<Total;i++){
  Work verify(i,Task::Load,fresh.installed[i]);verify.run(cacheOnly);
  demand(verify.error==Error::None&&verify.rig,"offline cache dependence");
  demand(store.remove(i)==Error::None,"remove test copy");
 }
 for(const wstring& file:{key,wstring(L"install-all.txt"),wstring(L"catalog-1.bin")})
  demand(DeleteFileW((local+L"\\"+file).c_str())!=0,"remove fixture");
 demand(RemoveDirectoryW(local.c_str())&&RemoveDirectoryW(store.cache().c_str())&&RemoveDirectoryW(test.c_str()),"non-empty test folder");
 printf("PASS signed ZIP, six installs, load on selection, restart, uninstall, reinstall, alternate path, old and damaged files, locked destination, cache-only load\n");
}
