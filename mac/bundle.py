"""Supply both macOS slices in bin/. Built-ins are drawn live. Only add-on portraits are assets."""
from pathlib import Path
import plistlib,struct,shutil
base=Path(__file__).resolve().parents[1]
out=base/'release/PokeTrail.app/Contents'
res=out/'Resources'
exe=out/'MacOS/PokeTrail'
for p in (res,exe.parent): p.mkdir(parents=True,exist_ok=True)
plist=dict(CFBundleExecutable='PokeTrail',CFBundleIdentifier='space.poketrail.cursor',
           CFBundleName='PokéTrail',CFBundleDisplayName='PokéTrail',CFBundleIconFile='Trail.icns',
           CFBundleInfoDictionaryVersion='6.0',CFBundlePackageType='APPL',CFBundleShortVersionString='3.0.0',
           CFBundleVersion='300',CFBundleDevelopmentRegion='zh-Hans',CFBundleLocalizations=['zh-Hans'],
           LSMinimumSystemVersion='13.0',NSHighResolutionCapable=True,NSPrincipalClass='NSApplication',
           LSUIElement=True,NSSupportsAutomaticGraphicsSwitching=True,LSMultipleInstancesProhibited=True)
(out/'Info.plist').write_bytes(plistlib.dumps(plist))
for i in range(6):
    shutil.copyfile(base/'portable/models'/f'{i}.ptm',res/f'{i}.ptm')
    (res/f'mini{i}.png').unlink(missing_ok=True)
for i,dex in enumerate((393,133,385,587,495,722),6):
    shutil.copyfile(base/'assets/catalog'/f'{dex}.png',res/f'mini{i}.png')
# The ICO already contains original transparent PNGs. Only wrap the slices.
ico=(base/'engine/poketrail.ico').read_bytes()
icons={16:b'icp4',32:b'icp5',64:b'icp6',128:b'ic07',256:b'ic08'}
blocks=[]
for j in range(struct.unpack_from('<H',ico,4)[0]):
    x,y,_,_,_,_,n,at=struct.unpack_from('<4B2H2I',ico,6+16*j)
    if (x or 256) not in icons:continue
    assert ico[at:at+8]==b'\x89PNG\r\n\x1a\n'
    blocks.append(struct.pack('>4sI',icons[x or 256],8+n)+ico[at:at+n])
assert len(blocks)==len(icons)
(res/'Trail.icns').write_bytes(struct.pack('>4sI',b'icns',8+sum(map(len,blocks)))+b''.join(blocks))
buf=bytearray(struct.pack('>II',0xcafebabe,2)+bytes(40))
for j,(name,cpu,sub) in enumerate((('x86_64',0x01000007,3),('aarch64',0x0100000c,0))):
    binary=(base/'bin'/(name+'.mac')).read_bytes()
    assert struct.unpack_from('<4I',binary)==(0xfeedfacf,cpu,sub,2)
    buf+=bytes((-len(buf))%16384)
    struct.pack_into('>IIIII',buf,8+j*20,cpu,sub,len(buf),len(binary),14)
    buf+=binary
exe.write_bytes(buf)
exe.chmod(0o755)
print('Built',exe,len(buf),'bytes')
