from pathlib import Path
import os,sys,hashlib,zipfile,json,stat
root=Path(__file__).resolve().parents[1]
dist=Path(sys.argv[1]).resolve()
dest=dist/'download'
dest.mkdir(parents=True,exist_ok=True)
manifest={}
def entry(z,name,contents,mode=0o644):
    meta=zipfile.ZipInfo(name, (2026,12,28,18,0,0))
    meta.create_system=3
    meta.external_attr=(stat.S_IFREG|mode)<<16
    meta.compress_type=zipfile.ZIP_DEFLATED
    z.writestr(meta,contents,compresslevel=9)
for kind in ('Windows','macOS'):
    win=kind=='Windows'
    base='PokeTrail-3.0.0'
    out=dest/(base+'-'+kind+'.zip')
    with zipfile.ZipFile(out,'w') as z:
        if win:
            entry(z,f'PokeTrail/PokeTrail.exe',(root/'release/PokeTrail.exe').read_bytes(),0o755)
            entry(z,f'PokeTrail/使用说明.txt',(root/'docs/windows.txt').read_text(encoding='utf8').replace('\n','\r\n').encode('utf-8-sig'))
        else:
            app=root/'release/PokeTrail.app'
            for p in sorted(app.rglob('*')):
                if not p.is_file():continue
                rel=p.relative_to(app.parent).as_posix()
                assert not p.is_symlink()
                entry(z,rel,p.read_bytes(),0o755 if rel.endswith('/MacOS/PokeTrail') else 0o644)
            entry(z,'使用说明.txt',(root/'docs/macos.txt').read_bytes())
    with zipfile.ZipFile(out) as z:
        assert z.testzip()==None
        assert all(not p.startswith('/') and '..' not in p and '\\' not in p for p in z.namelist())
        if win:
            assert len(z.filelist)==2
            assert z.read(f'PokeTrail/PokeTrail.exe')==(root/'release/PokeTrail.exe').read_bytes()
        else:
            assert len(z.filelist)==17
            assert z.getinfo('PokeTrail.app/Contents/MacOS/PokeTrail').external_attr>>16==0o100755
    h=hashlib.sha256(out.read_bytes()).hexdigest()
    print(kind,out.stat().st_size,h)
    manifest[out.name]=h
(dest/'SHA256SUMS.txt').write_text(''.join(h+'  '+n+'\n' for n,h in manifest.items()),encoding='ascii')
