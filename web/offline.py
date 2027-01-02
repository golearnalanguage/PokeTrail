"""Generate a self-contained local viewer plus unchanged sibling downloads."""
import base64, json, re, sys, zipfile, hashlib
from pathlib import Path
def history_files(src):
    files={}
    for row in (src/'download/history-sha256.txt').read_text(encoding='ascii').splitlines():
        checksum,name=row.split('  ')
        if not re.fullmatch(r'PokeTrail-\d+\.\d+\.\d+-(?:Windows|macOS)\.zip',name):
            raise ValueError('Invalid history filename')
        files[name]=checksum
    return files

def inline_site(src):
    def read(p):
        return (src/p).read_text(encoding='utf-8')
    def encoded(p):
        return base64.b64encode((src/p).read_bytes()).decode('ascii')
    def uri(p):
        kind={'.png':'image/png','.jpg':'image/jpeg','.jpeg':'image/jpeg',
              '.webp':'image/webp','.svg':'image/svg+xml','.woff2':'font/woff2',
              '.ico':'image/x-icon','.txt':'text/plain'}[Path(p).suffix.lower()]
        return 'data:'+kind+';base64,'+encoded(p)
    html=read('index.html')
    css=read('style.css')
    for name in ['display','round']:
        p='fonts/'+name+'.woff2'
        css=css.replace('"'+p+'"','"'+uri(p)+'"')
    html=re.sub(r'<link rel="preload"[^\n]+\n','',html)
    html=html.replace('<link rel="stylesheet" href="style.css">','<style>\n'+css+'\n</style>')
    html=re.sub(r'<script defer src="[^"]+"></script>\n','',html)
    html=re.sub(r'((?:src|href)=")(art/[\w.-]+)"',lambda m:m.group(1)+uri(m.group(2))+'"',html)
    for manifest in ('SHA256SUMS.txt','history-sha256.txt'):
        html=html.replace(f'href="download/{manifest}" download',f'href="{uri("download/"+manifest)}" download="{manifest}"')
    for name in history_files(src):
        html=html.replace('href="download/'+name+'"','href="./history/'+name+'"')
    html=html.replace('href="download/PokeTrail-','href="./PokeTrail-')
    files={name:encoded(name) for name in ['lib/trail.wasm']+['models/%d.ptm'%i for i in range(12)]}
    art=[uri('art/pose%d.png'%i) for i in range(12)]
    lib=read('lib/runtime.js')
    worker=lib+'\n;\n'+read('lib/hero.js')
    js='\n;\n'.join([
        'window.PT_FILES='+json.dumps(files),
        'window.PT_ART='+json.dumps(art),
        'try{window.PT_WORKER=URL.createObjectURL(new Blob(['+json.dumps(worker)+'],{type:"text/javascript"}))}catch{}',
        lib,read('site.js')])
    assert '</script' not in js.lower()
    html=html.replace('</body>','<script>\n'+js+'\n</script>\n</body>')
    fonts='\n\n'.join(read(p.relative_to(src)).replace('--','- -') for p in sorted((src/'fonts').glob('*LICENSE.txt')))
    html=html.replace('</head>','<!--\n'+fonts+'\n-->\n</head>')
    assert all(p.startswith(('#','data:','./PokeTrail-','./history/PokeTrail-','https:')) for p in re.findall('(?:href|src)="([^"]+)"',html.split('<script>')[0]))
    assert html.count('href="./history/PokeTrail-')==6
    assert 'window.PT_ART?' in js
    links = re.findall(r'href="\./(PokeTrail-[^"]+\.zip)"', html.split('<script>')[0])
    version = (src/'version.txt').read_text(encoding='ascii').strip()
    expected = {f'PokeTrail-{version}-{os}.zip' for os in ('Windows', 'macOS')}
    assert set(links) == expected | {'PokeTrail-Companions.zip'}
    assert all(links.count(name) == 2 for name in expected)
    assert links.count('PokeTrail-Companions.zip') == 1
    assert 'class="source-link" href="https://github.com/KAHAX/PokeTrail"' in html
    return html.encode('utf8')
def main():
    src,out=map(lambda f:Path(f).resolve(),sys.argv[1:3])
    out.mkdir(exist_ok=True,parents=True)
    page=inline_site(src)
    version=(src/'version.txt').read_text(encoding='ascii').strip()
    assert re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+',version)
    base=f'PokeTrail-{version}-'
    (out/(base+'网页.html')).write_bytes(page)
    with zipfile.ZipFile(out/(base+'整站.zip'),'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        z.writestr('index.html',page)
        current = [base + label + '.zip' for label in ('Windows', 'macOS', 'Source')]
        for name in current + ['PokeTrail-Companions.zip']:
            content=(src/'download'/name).read_bytes()
            assert hashlib.sha256(content).hexdigest()+'  '+name in (src/'download/SHA256SUMS.txt').read_text()
            (out/name).write_bytes(content)
            z.writestr(name,content,compress_type=zipfile.ZIP_STORED)
        (out/'history').mkdir(exist_ok=True)
        for name,checksum in history_files(src).items():
            content=(src/'download'/name).read_bytes()
            if hashlib.sha256(content).hexdigest()!=checksum:
                raise ValueError(f'Historical download mismatch: {name}')
            (out/'history'/name).write_bytes(content)
            z.writestr('history/'+name,content,compress_type=zipfile.ZIP_STORED)
        z.write(src/'download/history-sha256.txt','history/history-sha256.txt')
        for f in sorted((src/'fonts').glob('*LICENSE.txt')):z.write(f,'licenses/'+f.name)
        z.write(src/'download/SHA256SUMS.txt','SHA256SUMS.txt')
    with zipfile.ZipFile(out/(base+'整站.zip')) as z:
        assert z.testzip() is None
        for name in z.namelist():
            if name.endswith('.zip'):assert z.read(name)==(out/name).read_bytes()
        print('Offline OK',len(page),'bytes',', '.join(z.namelist()))
if __name__=='__main__':main()
