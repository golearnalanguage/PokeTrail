'use strict';
/* A small bridge for the desktop pose engine. No DOM events are captured here. */
(function (root) {
 const cache = new Map();
 const errors = {fd_write:()=>8,fd_close:()=>8,fd_seek:()=>8};
 async function raw(url) {
   if (root.PT_FILES && root.PT_FILES[url]) {
     const s=atob(root.PT_FILES[url]), a=new Uint8Array(s.length);
     for (let i=0;i<a.length;i++) a[i]=s.charCodeAt(i);
     return a.buffer;
   }
   const response=await fetch(url);
   if(!response.ok)throw Error('Cannot read '+url+' '+response.status);
   return response.arrayBuffer();
 }
 function model(i) {
   if(cache.has(i))return cache.get(i);
   const job=(async()=>{
     const buffer=await raw('models/'+i+'.ptm');
     const size=new DataView(buffer).getUint32(0,true);
     if(!size||size>6500000)throw Error('Invalid model header');
     const stream=new Blob([buffer.slice(4)]).stream().pipeThrough(new DecompressionStream('deflate'));
     const bytes=new Uint8Array(await new Response(stream).arrayBuffer());
     if(bytes.length!==size)throw Error('Incomplete model');
     return bytes;
   })().catch(e=>{if(cache.get(i)===job)cache.delete(i);throw e});
   cache.set(i,job);return job;
 }
 async function engine(bytes){
   const wasm=await WebAssembly.instantiate(bytes||await raw('lib/trail.wasm'),{wasi_snapshot_preview1:errors});
   const api=wasm.instance.exports;api._initialize();api.seed?.(Math.floor(Math.random()*4294967296));
   const ready=new Set();
   const install=(i,b)=>{
     if(i<6){
       api.releaseExtra();
       if(ready.has(i))return;
     }else if(api.residentExtra()===i)return;
     const ptr=api.reserve(i,b.length);
     if(!ptr) throw Error('Wrong model size');
     new Uint8Array(api.memory.buffer,ptr,b.length).set(b);
     if(!api.install(i))throw Error('Stale or invalid model');
     if(i<6)ready.add(i);
   };
   return {api,install};
 }
 function render(canvas,api) {
   const ctx=canvas.getContext('2d',{alpha:true});
   const img=typeof OffscreenCanvas!=='undefined'?new OffscreenCanvas(1,1):document.createElement('canvas');
   const bitmap=img.getContext('2d');
   let mem,pts,ints,vals;
   return (ox,oy,ratio=1)=>{
     const ptr=api.sprite(),width=api.imageWidth(),height=api.imageHeight();
     const n=api.commandCount(),base=api.commands()>>2,vtx=api.points()>>2;
     if(mem!==api.memory.buffer){
       mem=api.memory.buffer;pts=vals=new Float32Array(mem);ints=new Int32Array(mem);
     }
     if(width && height && ptr) {
       if(img.width!==width)img.width=width;
       if(img.height!==height)img.height=height;
       bitmap.putImageData(new ImageData(new Uint8ClampedArray(mem,ptr,width*height*4),width,height),0,0);
     }
     ctx.setTransform(1,0,0,1,0,0);ctx.clearRect(0,0,canvas.width,canvas.height);
     ctx.setTransform(ratio,0,0,ratio,ox*ratio,oy*ratio);
     ctx.lineCap='round';ctx.miterLimit=3.65;
     for(let p=base,end=base+10*n;p<end;p+=10){
       const name=ints[p],x=vals[p+4],y=vals[p+5],w=vals[p+6],h=vals[p+7];
       ctx.globalAlpha=vals[p+2];
       if(name===6){if(ptr)ctx.drawImage(img,x,y,w,h);continue;}
       ctx.fillStyle=ctx.strokeStyle='#'+(ints[p+1]>>>0).toString(16).padStart(6,'0');
       ctx.lineWidth=vals[p+3]||1;ctx.lineJoin=name===5?'miter':'round';
       ctx.beginPath();
       if(name<=1){ctx.ellipse(x,y,w,h,0,0,Math.PI*2);}
       else {
         const first=vtx+2*ints[p+8],last=first+2*ints[p+9];
         ctx.moveTo(pts[first],pts[first+1]);
         for(let v=first+2;v<last;v+=2)ctx.lineTo(pts[v],pts[v+1]);
         if(name===4||name===2)ctx.closePath();
       }
       if(name===2||name===0)ctx.fill();else ctx.stroke();
     }
     ctx.globalAlpha=1;
   };
 }
 function preview(canvas,api){
   const draw=render(canvas,api);
   const alignment=[[.15,-.017,.638],[-.109,.03,.667],[-.009,.003,.688],[-.006,.025,.679],[.024,.023,.701],[.1,-.034,.756],[.003,-.014,.675],[-.057,-.014,.721],[.009,.043,.578],[.156,-.017,.69],[.064,-.017,.717],[.003,.009,.745]];
   return ({i,x,y,dt,flags})=>{
     const [left,top,k]=alignment[i],size=canvas.height*k;
     api.showcase(i,size,dt,x,y,flags);
     draw(canvas.width*.5-left*size,canvas.height*.459-top*size);
   }
 }
 function keep(i){
   for(const k of cache.keys())if(k!==i)cache.delete(k);
 }
 root.TrailKit={raw,model,engine,render,preview,keep};
})(globalThis);
