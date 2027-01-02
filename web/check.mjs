// Run from the project root. This test needs no browser or network access.
import {readFileSync as read} from 'node:fs'
import {resolve,join} from 'node:path'
import {strict as assert} from 'node:assert'
import {inflateSync} from 'node:zlib'
const root=resolve(process.argv[2]||'site/dist')
const wasm=read(join(root,'lib/trail.wasm'))
const alignment=JSON.parse(read(join(root,'lib/runtime.js'),'utf8').match(/const alignment=(\[.*\]);/)[1].replace(/([,\[])(-?)\./g,'$1$20.'))
const io={fd_close:()=>8,fd_seek:()=>8,fd_write:()=>8}
const w=(await WebAssembly.instantiate(wasm,{wasi_snapshot_preview1:io})).instance.exports
w._initialize()
w.seed(0x51f15e)
const targets=new Set()
function arc(){
 const op=new Int32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
 for(let k=0;k<op.length;k+=10)if(op[k]===2&&op[k+9]===116){
   // The disk at the hotspot used to be drawn after the liquid outline.
   assert.equal(k+10,op.length,'unexpected paint on the hollow wait loop')
   return true
 }
 return false
}
function reading(i,rate,enabled,keep){
 const n=50
 w.selectPet(i,245,146,n,0)
 let previous=1
 for(let j=0;j<rate*3;j++){
  const t=j/rate,x=245+42*Math.sin(t*4)
  const text=t<1||(t<2&&Math.floor(t*15)%2===0)
  w.followPet(x,146,1/rate,640,360,3|(enabled?4:0)|(keep?8:0),text?1:0,n,56,1,0)
  const ops=new Int32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
  const f=new Float32Array(ops.buffer,ops.byteOffset,ops.length)
  let sprite=-1
  for(let k=0;k<ops.length;k+=10)if(ops[k]===6)sprite=k
  assert.ok(sprite>=0)
  const alpha=f[sprite+2]
  assert.ok(Math.abs(previous-alpha)*rate<5.32,'text opacity jumped')
  if(enabled&&t>.55&&t<2)assert.ok(Math.abs(alpha-.32)<.0002,'flickering inline image gap')
  if(!enabled||t>2.8)assert.ok(alpha>.999,'disabled or stale text fade')
  if(keep)assert.equal(sprite+10,ops.length,'native cursor painted twice')
  else assert.ok(ops.length>sprite+10&&f[ops.length-8]>.999,'hotspot faded with the pet')
  previous=alpha
 }
}
for(let i=0;i<12;i++){
 const raw=inflateSync(read(join(root,'models/'+i+'.ptm')).subarray(4))
 let a=w.reserve(i,raw.length)
 new Uint8Array(w.memory.buffer,a,raw.length).set(raw)
 assert.equal(w.install(i),1)
 assert.equal(w.residentExtra(),i<6?-1:i)
 let minX=1000,minY=1000,top=-1,right=-1,hit=0,shown=0
 const [l,y,k]=alignment[i],size=680*k
 const t0=performance.now()
 for(let j=0;j<160;j++){
   const state=(j==31||j==88?1:0)|(j>=31&&j<63?2:0)|(j>=94&&j<115&&j%3==1?4:0)|(j==122?8:0)
   w.showcase(i,size,.045,Math.cos(j*.08),Math.sin(j*.09),state)
   const f=new Float32Array(w.memory.buffer,w.commands(),w.commandCount()*10),ints=new Int32Array(w.memory.buffer,w.commands(),w.commandCount()*10)
   // Ground shadows and effects can be behind the model.
   const sprite=ints.findIndex((op,k)=>k%10===0&&op===6)
   assert.ok(sprite>=0,'Missing 3D model')
   const src=Array.from(f.slice(sprite+4,sprite+8))
   const x0=384-l*size+src[0],y0=680*.459-y*size+src[1]
   const x1=x0+src[2],y1=y0+src[3]
   minX=Math.min(minX,x0);minY=Math.min(minY,y0);right=Math.max(right,x1);top=Math.max(top,y1)
   let width=w.imageWidth(),height=w.imageHeight()
   let pos=w.sprite()
   assert.ok(width*height>=1000)
   if(j==44||j==100||x0<0||y0<1||x1>=768||y1>=680){
    const pixel=new Uint8Array(w.memory.buffer,pos,width*height*4)
    let count=0,cut=0
    for(let p=0;p<width*height;p++)if(pixel[p*4+3]>60){
     count++
     let x=x0+p%width*src[2]/width,y=y0+Math.floor(p/width)*src[3]/height
     if(x<0||x>=768||y<0||y>=680)cut++
    }
    assert.equal(cut,0,'Model clipped: species '+i+' sample '+j)
    assert.ok(count>5000);shown+=count
   }
   hit+=w.commandCount()>1
 }
 let cost=Math.round((performance.now()-t0)/1.6)/100
 assert.ok(shown);if(!i)assert.ok(hit>8)
 assert.ok(minX>=0&&minY>=0&&right<=768&&top<=680,'Projection outside the canvas')
 let spins=0
 for(let rate of [30,60,120]){
   reading(i,rate,true,false)
   reading(i,rate,true,true)
   reading(i,rate,false,false)
   for(let width of [310,720]){
    let n=62,mid=width/2,cy=165.6
    const spacing=width===310?50:0
    w.selectPet(i,mid-.73*n,cy,n,spacing)
    let dizzy=false,stagger=false,down=false,caught=-1,overlap=false
    for(let j=0;j<rate*7.25;j++){
      const sec=j/rate, wrist=caught<0?sec:caught+.046*(1-Math.exp(-(sec-caught)/.046))
      const theta=Math.PI+Math.PI*2*Math.min(5.10,wrist/.52)
      w.followPet(mid+Math.cos(theta)*n*.73,cy+Math.sin(theta)*n*.73,1/rate,width,360,7,0,n,56,1.0,spacing)
      const bits=w.status()
      if((bits&32)&&!dizzy){
        const target=(bits>>12)&7
        targets.add(target)
        assert.ok(target>=3&&target<=5)
        assert.ok(sec/.52>=target-.0002&&sec/.52<target+.13,'Wrong number of laps: '+sec/.52+' expected '+target)
        dizzy=true;caught=sec
      }
      if((bits&768)===768)overlap=true
      if(bits&256)stagger=true
      if(bits&512){assert.ok(stagger);down=true}
    }
    assert.equal(w.status()&32,0,'Did not recover')
    spins+=dizzy&&stagger&&down&&overlap
    w.selectPet(i,mid-.36*n,cy,n,spacing)
    for(let j=0;j<rate*5;j++){
      const busy=j/rate>.28&&j/rate<4.22
      w.followPet(mid-.36*n,cy,1/rate,width,360,7,busy?8:0,n,56,1.0,spacing)
      assert.equal(!!(w.status()&1024),busy)
      if(j/rate>.7&&j/rate<4.22)assert.ok((w.status()&2048)&&arc(),'missing wait loop')
      if(j/rate>4.72)assert.ok(!(w.status()&2048)&&!arc(),'orphan wait loop')
    }
   }
 }
 console.log('species',i,'hero bounds',[minX,minY,right,top].map(Math.round),'ms',cost,'spin',spins,'/ 6')
 assert.equal(spins,6)
}
w.releaseExtra();assert.equal(w.residentExtra(),-1);assert.equal(w.selectPet(7,150,150,60,0),0)
assert.deepEqual([...targets].sort(),[3,4,5])
w.selectPet(1,142,166,62,0)
for(let j=0;j<40;j++)w.followPet(142,166,1/60,540,350,7,8,62,56,1,0)
w.selectPet(2,142,166,62,0)
for(let j=0;j<45;j++){
  w.followPet(142,166,1/60,540,350,7,0,62,56,1,0)
  if(j<10)assert.ok(arc(),'load completion cut short the morph')
}
assert.ok(!arc())
for(let k=0;k<40;k++)w.followPet(110,135,1/60,540,350,7|32,0,62,56,1,0)
assert.equal(w.imageWidth(),0,'Second companion obscures preview controls')
assert.ok(w.commandCount()>=4,'Missing live hotspot over controls')
for(let k=0;k<30;k++)w.followPet(110,135,1/60,540,350,7,0,62,56,1,0)
assert.ok(w.imageWidth()>0,'Companion did not return after leaving controls')
console.log('PASS 12 species, showcase, 108 reading sequences, 72 continuous 3/4/5-lap falls and 72 hollow waiting cycles')
