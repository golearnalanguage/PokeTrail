#pragma once
#include "core.hpp"
#include "manifest.hpp"
// Shared wire format. Data only: no archives, paths, commands, plug-ins or
// server-selected URLs. A catalog is the signed prefix of each data file
// in the stable enum order. Its contents never cause a model decode.
namespace trail::catalog {
constexpr size_t messageSize=52,headerSize=messageSize+releases::signatureSize;
constexpr size_t maxPayload=12u*1024*1024,indexSize=headerSize*Extra;
constexpr char domain[]="PT-Pet1\n";
struct Entry {
 uint32_t revision=0;
 releases::Package body{};
 size_t length()const{return headerSize+body.size;}
 bool same(const Entry& e)const{return revision==e.revision&&body.size==e.body.size&&body.hash==e.body.hash;}
};
using List=array<Entry,Total>;
inline uint32_t number(const uint8_t* data){
 return uint32_t(data[0])|(uint32_t(data[1])<<8)|(uint32_t(data[2])<<16)|(uint32_t(data[3])<<24);
}
template<class Verify>
inline bool parse(int id,const uint8_t* data,size_t size,Entry& entry,Verify verify){
 if(!optional(id)||size<headerSize||!data||memcmp(data,domain,8)!=0||number(data+8)!=uint32_t(themes[id].dex))return false;
 Entry item;item.revision=number(data+12);item.body.size=number(data+16);
 if(item.revision<1||item.revision>999999||item.body.size<36||item.body.size>maxPayload)return false;
 if(!verify(data,messageSize,data+messageSize))return false;
 memcpy(item.body.hash.data(),data+20,item.body.hash.size());entry=item;return true;
}
template<class Verify>
inline bool readIndex(const uint8_t* data,size_t size,List& dest,Verify verify){
 if(size!=indexSize||!data)return false;
 List entries{};
 for(int id=Count;id<Total;id++){
  if(!parse(id,data+(id-Count)*headerSize,headerSize,entries[id],verify))return false;
 }
 dest=entries;return true;
}
template<class Verify,class Hash>
inline bool validate(int id,const uint8_t* data,size_t size,const Entry* expected,Entry& entry,Verify verify,Hash hash){
 Entry actual;
 if(!parse(id,data,size,actual,verify)||size!=actual.length()||(expected&&!actual.same(*expected)))return false;
 auto payload=data+headerSize;
 if(memcmp(payload,"TRAIL2M1",8)||number(payload+8)!=uint32_t(themes[id].dex))return false;
 releases::Digest digest{};
 if(!hash(payload,actual.body.size,digest)||digest!=actual.body.hash)return false;
 entry=actual;return true;
}
enum class Task { Refresh,Load,Install,Remove };
enum class Error { None,Offline,Integrity,Storage,Cancelled,Unavailable,Old };
struct Request {int id;Task task;};
struct Status {
 List installed{},available{},offline{};
 // The offline bundle contains data only. Keep a local offer separate
 // from the online listing so a newer network update still wins.
 bool invalidBundle=false;
 void announce(const List& feed){
  for(int id=Count;id<Total;id++)
   if(feed[id].revision>available[id].revision)available[id]=feed[id];
 }
 bool fromDisk(int id)const{
  if(!optional(id))return false;
  const auto& disk=offline[id];
  return disk.revision&&disk.revision>=available[id].revision&&
   (disk.revision>installed[id].revision||disk.same(installed[id]));
 }
 void offer(const List& feed,const array<bool,Total>& removed){
  offline=feed;announce(feed);
  for(int id=Count;id<Total;id++)
   if(fromDisk(id)&&(!present(id)||update(id))&&(removable(id)||!removed[id]))defer(id,Task::Install);
 }
 void forget(int id){if(optional(id))offline[id]={};}
 array<bool,Total> broken{};
 int busy=-1,reading=-1,progress=-1;
 Task task=Task::Refresh;
 // Queue only explicit operations, at most one per companion. Reading
 // a model is derived from the latest selection, never from old clicks.
 std::deque<Request> pending;
 bool queued(int id)const{
  for(const auto& q:pending)if(q.id==id)return true;
  return false;
 }
 bool occupied(int id)const{return busy==id||reading==id||queued(id);}
 void defer(int id,Task op){
  if(!optional(id)||occupied(id)||(op!=Task::Install&&op!=Task::Remove))return;
  pending.push_back({id,op});
 }
 bool next(int selected,int live,bool refresh,bool transferring,Request& q){
  // A selected, already installed companion takes precedence over new
  // transfers, unless it is about to be removed or replaced.
  if(reading<0&&optional(selected)&&selected!=live&&present(selected)&&!occupied(selected)){
   q={selected,Task::Load};return true;
  }
  if(transferring)return false;
  if(!pending.empty()){q=pending.front();pending.pop_front();return true;}
  if(refresh){q={-1,Task::Refresh};return true;}
  return false;
 }
 bool present(int i)const{return valid(i)||(optional(i)&&installed[i].revision&&!broken[i]);}
 bool removable(int i)const{return optional(i)&&(installed[i].revision||broken[i]);}
 bool update(int i)const{return optional(i)&&present(i)&&available[i].revision>installed[i].revision;}
 void completed(int i,Task job,Error error,const Entry& item){
  if(!optional(i))return;
  if(error==Error::None){
   installed[i]=item;broken[i]=false;
  }else if(job==Task::Load&&error==Error::Integrity)broken[i]=true;
 }
};
}
