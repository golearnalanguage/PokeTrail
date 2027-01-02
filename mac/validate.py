"""Offline package integrity checks. These are *not* a notarization or Gatekeeper test."""
import pathlib,sys,struct,hashlib,plistlib,zlib
base=pathlib.Path(__file__).resolve().parents[1]
contents=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else base/'release/PokeTrail.app/Contents'
info=(contents/'Info.plist').read_bytes()
props=plistlib.loads(info)
assert props['LSMinimumSystemVersion']=='13.0' and props['LSUIElement']
files=(contents/'_CodeSignature/CodeResources').read_bytes()
sealed=plistlib.loads(files)
sha=lambda b:hashlib.sha256(b).digest()
assert set(sealed['files2'])=={'Resources/'+p.name for p in (contents/'Resources').iterdir()}
for key,item in sealed['files2'].items():
    assert sha((contents/key).read_bytes())==item['hash2'],key
for i in range(6):
    data=(contents/'Resources'/f'{i}.ptm').read_bytes()
    raw=zlib.decompress(data[4:])
    assert len(raw)==int.from_bytes(data[:4],'little') and raw[:8]==b'TRAIL2M1'
    assert f'0x{zlib.crc32(raw):08x}u' in (base/'portable/assets.hpp').read_text()
assert props['CFBundleShortVersionString']=='3.0.0'
resources=contents/'Resources'
assert {p.name for p in resources.iterdir()} == (
    {f'{i}.ptm' for i in range(6)}|{f'mini{i}.png' for i in range(6,12)}|{'Trail.icns'})
for i,dex in enumerate((393,133,385,587,495,722),6):
    assert (resources/f'mini{i}.png').read_bytes()==(base/'assets/catalog'/f'{dex}.png').read_bytes()
binary=(contents/'MacOS'/props['CFBundleExecutable']).read_bytes()
u=struct.unpack_from
assert u('>2I',binary)==(0xcafebabe,2)
for j,cpu in enumerate((0x1000007,0x100000c)):
    arch,sub,ofs,n,shift=u('>5I',binary,8+j*20)
    assert arch==cpu and ofs%16384==0 and n+ofs<=len(binary)
    f=binary[ofs:ofs+n]
    h=u('<8I',f)
    assert h[:4]==(0xfeedfacf,arch,sub,2)
    pos=32;libs=[];cs=None;target=0
    for k in range(h[4]):
        cmd,size=u('<2I',f,pos)
        assert pos+size<=32+h[5] and size>=8
        if cmd==12: libs.append(f[pos+24:pos+size].split(b'\0',1)[0].decode('ascii'))
        if cmd==0x32: target=u('<I',f,pos+12)[0]
        if cmd==29: cs=u('<2I',f,pos+8)
        pos+=size
    assert target==0xd0000 and cs and len(libs)==9 and any(p.endswith("/Security") for p in libs) and all(x.startswith(('/usr/lib/','/System/Library/Frameworks/')) for x in libs)
    assert cs[0]+cs[1]==len(f)
    signature=f[cs[0]:]
    magic,total,count=u('>3I',signature)
    assert magic==0xfade0cc0 and total<=len(signature)
    slots={}
    for t in range(count):
        which,start=u('>II',signature,12+8*t)
        size=u('>I',signature,start+4)[0]
        slots[which]=signature[start:start+size]
    cd=slots[0]
    head,cdlen,version,flags,hbase,ident,extras,pages,limit,hsize,algo,_,pageShift=u('>9I4B',cd)
    assert head==0xfade0c02 and flags&2 and hsize==32 and algo==2 and limit==cs[0] and extras>=3
    assert cd[ident:].split(b'\0',1)[0].decode()==props['CFBundleIdentifier']
    page=1<<pageShift
    assert pages==(limit+page-1)//page
    for i in range(pages):
        assert sha(f[i*page:min((i+1)*page,limit)])==cd[hbase+i*hsize:hbase+(i+1)*hsize],(j,i)
    for index,ref in [(1,info),(2,slots[2]),(3,files)]:
        assert sha(ref)==cd[hbase-index*hsize:hbase-(index-1)*hsize],index
    print('Ad hoc',hex(cpu),pages,'pages, 3 seals,',len(libs),'native libraries. Target macOS 13+')
print('PASS bundle and',len(sealed['files2']),'resource hashes. No Developer ID or notarization.')
