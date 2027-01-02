// Check the distribution key, signed slot and revision, and that the
// WebAssembly build is using the same bytes as the desktop distribution.
import {readFileSync as read} from 'node:fs'
import {join} from 'node:path'
import {inflateSync} from 'node:zlib'
import {strict as assert} from 'node:assert'
import {constants,createHash,createPublicKey,verify} from 'node:crypto'

const path=process.argv[2]||'site/dist'
const dir=join(path,'download','companions')
const header=read(new URL('../engine/publisher.hpp',import.meta.url),'utf8')
const key=createPublicKey({key:Buffer.from(header.match(/publisherDER\[\]="([0-9A-F]+)"/)[1],'hex'),format:'der',type:'pkcs1'})
const revisions=JSON.parse(read(new URL('../source/companion-revisions.json',import.meta.url),'utf8'))
const dex=[393,133,385,587,495,722]
const catalog=read(join(dir,'catalog-1.bin'))
assert.equal(catalog.length,436*dex.length)
for(const [i,id] of dex.entries()){
  const entry=catalog.subarray(i*436,(i+1)*436)
  const revision=entry.readUInt32LE(12),length=entry.readUInt32LE(16)
  assert.equal(entry.subarray(0,8).toString('ascii'),'PT-Pet1\n')
  assert.equal(entry.readUInt32LE(8),id)
  assert.equal(revision,revisions[id])
  assert(revision>0&&revision<=999999&&length>=36&&length<=12*1024*1024)
  assert(verify('sha256',entry.subarray(0,52),{key,padding:constants.RSA_PKCS1_PSS_PADDING,saltLength:32},
    entry.subarray(52)),'Invalid companion signature for '+id)
  const pack=read(join(dir,id+'-'+revision+'.ptp'))
  assert(pack.subarray(0,436).equals(entry),'Wrong header for '+id)
  const body=pack.subarray(436)
  assert.equal(body.length,length)
  assert.equal(body.subarray(0,8).toString('ascii'),'TRAIL2M1')
  assert.equal(body.readUInt32LE(8),id)
  assert(createHash('sha256').update(body).digest().equals(entry.subarray(20,52)),'Wrong hash for '+id)
  const web=read(join(path,'models',(i+6)+'.ptm'))
  assert.equal(web.readUInt32LE(0),length)
  assert(inflateSync(web.subarray(4),{maxOutputLength:length}).equals(body),'Web model differs for '+id)
}
console.log('Verified 6 signed companions and matching web assets.')
