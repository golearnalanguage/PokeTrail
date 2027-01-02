// Render the real WebAssembly display models for preload posters and the selector.
// Run from the PokeTrail source folder with Node 22+.
import {readFileSync as read,writeFileSync as write,mkdirSync} from 'node:fs'
import {deflateSync,inflateSync,crc32} from 'node:zlib'
import {join} from 'node:path'
import {strict as assert} from 'node:assert'
const io={fd_close:()=>8,fd_seek:()=>8,fd_write:()=>8}
const w=(await WebAssembly.instantiate(read('release/trail.wasm'),{wasi_snapshot_preview1:io})).instance.exports
w._initialize()
const int=n=>{const b=Buffer.alloc(4);b.writeUInt32BE(n);return b}
function field(type,data){
 const raw=Buffer.concat([Buffer.from(type),data])
 return Buffer.concat([int(data.length),raw,int(crc32(raw))])
}
function png(path,width,height,pixels){
 const rows=Buffer.alloc((width*4+1)*height)
 for(let y=0;y<height;y++){
  const ix=y*(width*4+1);rows[ix]=1
  for(let x=0;x<width*4;x++){let n=y*width*4+x;rows[ix+1+x]=pixels[n]-(x>3?pixels[n-4]:0)}
 }
 const hdr=Buffer.concat([int(width),int(height),Buffer.from([8,6,0,0,0])])
 write(path,Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),field('IHDR',hdr),field('IDAT',deflateSync(rows,{level:9})),field('IEND',Buffer.alloc(0))]))
}
const out=process.argv[2]||'checks/posters'
mkdirSync(out,{recursive:true})
const metadata=[]
for(let i=0;i<12;i++){
 const data=read((i<6?'portable/models/':'site/dist/models/')+i+'.ptm'),size=data.readUInt32LE()
 const raw=inflateSync(data.subarray(4))
 assert.equal(raw.length,size)
 let a=w.reserve(i,size);assert.ok(a)
 let b=new Uint8Array(w.memory.buffer,a,size);b.set(raw)
 b[7]^=1;assert.equal(w.install(i),0);b[7]^=1;assert.equal(w.install(i),1)
 for(let s of [144,470]){
  w.showcase(i,s,0,0,0,0)
  const width=w.imageWidth(),height=w.imageHeight(),ptr=w.sprite()
  const rgba=new Uint8Array(w.memory.buffer,ptr,width*height*4)
  let x0=width,y0=height,x1=0,y1=0,visible=0
  for(let j=0;j<width*height;j++)if(rgba[4*j+3]>64){
   const x=j%width,y=(j/width)|0
   x0=Math.min(x,x0);x1=Math.max(x,x1);y0=Math.min(y,y0);y1=Math.max(y,y1);visible++
  }
  assert.ok(visible>s*s*.11&&x0>0&&x1+1<width&&y0>0&&y1+1<height)
  const cmds=new Float32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
  const src=Array.from(cmds.slice(4,8))
  if(s===470){metadata.push({w:width,h:height,src,left:x0,right:x1,top:y0,bottom:y1});console.log('model',i,width,height,src,'ink',x0,y0,x1,y1)}
  png(join(out,(s===470?'pose':'mini')+i+'.png'),width,height,rgba)
 }
 const start=performance.now()
 let wheel=0,drags=0,sparks=0,back=0
 assert.equal(w.selectPet(i,373,261,62),1)
 for(let j=0;j<540;j++){
  let t=j/120,x=460+90*Math.cos(4*t),y=266+80*Math.sin(4*t)
  if(j===33)w.sendEvent(0,1,x,y)
  if(j===223)w.sendEvent(1,1,x,y)
  if(j>=252&&j<=375&&j%12===0)w.sendEvent(6,1,x,y)
  w.followPet(x,y,1/120,960,540,7,j>=385?1:0,62,56,1.5)
  wheel+=!!(w.status()&16);drags+=!!(w.status()&8)
  const ptr=w.sprite(),width=w.imageWidth(),height=w.imageHeight()
  assert.ok(ptr&&width>12&&width<510&&height>12&&height<510)
  const cmds=new Float32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
  const ints=new Int32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
  let found=false
  for(let p=0;p<cmds.length;p+=10){
   if(ints[p]===5){sparks++;if(i===0)assert.equal(ints[p+1],0xffff16)}
   if(ints[p]===6)found=true
   for(let j=p+2;j<p+8;j++)assert.ok(Number.isFinite(cmds[j]))
  }
  assert.ok(found)
 }
 console.log(i,'540 frames, mean cost',((performance.now()-start)/540).toFixed(3),'ms. Wheel',wheel,'hold',drags,'bolts',sparks)
 assert.equal(drags,190);assert.ok(wheel>=120)
 if(!i)assert.ok(sparks>4)
}
write(join(out,'poses.json'),JSON.stringify(metadata))
console.log('PASS web tracking, rig samples, holds, continuous rolls, text shapes, corrupt cache rejection')
