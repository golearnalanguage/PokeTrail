'use strict';
if(!self.TrailKit)importScripts('runtime.js');
let runtime,scene,screen;
onmessage=async function({data:m}) {
 try{
   if(m.type==='boot'){
     runtime=await TrailKit.engine(m.wasm);
     screen=new OffscreenCanvas(768,680);scene=TrailKit.preview(screen,runtime.api);
     postMessage({type:'ready'});
   }else if(m.type==='install'){
     runtime.install(m.i,m.bytes);postMessage({type:'installed',seq:m.seq,i:m.i});
   }else if(m.type==='paint'){
     scene(m);
     const frame=screen.transferToImageBitmap();postMessage({type:'done',seq:m.seq,i:m.i,frame},[frame]);
   }
 }catch(e){postMessage({type:'fail',message:String(e)})}
};