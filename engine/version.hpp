#pragma once
#include <cstddef>
namespace trail::releases {
// Only three bounded decimal fields are accepted from the public site.
// No URL, command, file path or markup is ever taken from the response.
constexpr int current=3'000'000;
constexpr int parse(const char* data,std::size_t bytes){
 if(!data||bytes<5||bytes>13)return 0;
 if(data[bytes-1]=='\n'){
  bytes--;
  if(bytes&&data[bytes-1]=='\r')bytes--;
 }
 int version=0;
 std::size_t p=0;
 for(int part=0;part<3;part++){
  std::size_t start=p;int value=0;
  while(p<bytes&&data[p]>='0'&&data[p]<='9'){
   if(p-start>=3)return 0;
   value=value*10+(data[p++]-'0');
  }
  if(p==start||(p>start+1&&data[start]=='0'))return 0;
  version=version*1000+value;
  if(part<2&&(p==bytes||data[p++]!='.'))return 0;
 }
 return p==bytes?version:0;
}
static_assert(parse("3.0.0",5)==current&&parse("2.3.8",5)<current&&parse("2.3.7",5)<current&&parse("2.3.6",5)<current&&parse("2.3.5",5)<current&&parse("2.3.4",5)<current&&parse("2.3.3",5)<current&&parse("2.3.2",5)<current&&parse("2.3.1",5)<current&&parse("2.3.0",5)<current);
static_assert(parse("2.0.11\n",7)<current&&parse("2.10.0",6)<current&&parse("3.10.0",6)>current);
static_assert(!parse("2.1.-1",6)&&!parse("2.1.0x",6)&&!parse("02.1.0",6));
}
