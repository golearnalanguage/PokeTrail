"""Build a static Pages directory and a desktop-only source download."""
import argparse
import json
import plistlib
from functools import partial
from hashlib import sha256
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / 'site' / 'dist'
DIST = ROOT / 'dist'
VERSION = json.loads((ROOT / 'package.json').read_text(encoding='utf-8'))['version']
if not re.fullmatch(r'[1-9][0-9]{0,2}(?:\.(?:0|[1-9][0-9]{0,2})){2}', VERSION):
    raise ValueError('Release version must match the desktop update format')
SOURCE = f'PokeTrail-{VERSION}-Source.zip'
REPOSITORY = 'https://github.com/KAHAX/PokeTrail'
PLATFORMS = ('Windows', 'macOS')
BINARIES = tuple(f'PokeTrail-{VERSION}-{kind}.zip' for kind in PLATFORMS)
# Kept releases use their original binaries. A retired bookmark falls back to the current release.
PAST_VERSIONS = ('2.0', '2.0.1', '2.1.0', '2.1.1', '2.2.0', '2.2.1',
                 '2.3.0', '2.3.1', '2.3.2', '2.3.3', '2.3.4', '2.3.5', '2.3.6', '2.3.7', '2.3.8')
HISTORY = ('2.3.8', '2.2.1', '2.1.1')
ARCHIVES = tuple(f'PokeTrail-{v}-{kind}.zip' for v in HISTORY for kind in PLATFORMS)
# Include the six resources and the macOS thumbnails, never the entire checkout.
DESKTOP = (
    'README.md', 'assets/*.pet', 'checks/posters/mini[0-5].png', 'docs/*.txt',
    'engine/*.cmd', 'engine/*.cpp', 'engine/*.hpp', 'engine/*.rc', 'engine/*.ico',
    'engine/*.manifest', 'engine/*.py', 'mac/*.h', 'mac/*.mm', 'mac/*.sh',
    'mac/*.ps1', 'mac/*.py', 'portable/*.hpp', 'portable/models/*.ptm',
    'source/*.py', 'source/*.cmd', 'source/*.cpp', 'source/*.hpp', 'source/*.json', 'source/*.ps1',
    'portable/*.cpp', 'assets/catalog/*.png', 'docs/companions.md',
)
PUBLIC = (
    'index.html', 'style.css', 'site.js', 'art/*.png', 'art/*.svg', 'art/*.ico',
    'lib/*.js', 'lib/*.wasm', 'models/*.ptm', 'fonts/*.woff2', 'fonts/*-LICENSE.txt',
    'download/update-v1.bin', 'download/history-sha256.txt',
    'download/companions/catalog-1.bin', 'download/companions/*.ptp',
    *('download/' + name for name in (*BINARIES, *ARCHIVES)),
)
TEXT_SOURCE = {'.cmd', '.cpp', '.h', '.hpp', '.manifest', '.md', '.mm',
               '.ps1', '.py', '.rc', '.sh', '.txt', '.json'}


def tracked_files():
    """Keep untracked local files out of builds made from a Git checkout."""
    if not (ROOT / '.git').exists():
        return None
    index = subprocess.check_output(['git', 'ls-files', '--cached', '-z'], cwd=ROOT)
    return {Path(name) for name in index.decode('utf-8').split('\0') if name}


def collect(root, patterns, tracked):
    for pattern in patterns:
        matches = sorted(p for p in root.glob(pattern)
                         if tracked is None or p.relative_to(ROOT) in tracked)
        if not matches:
            raise FileNotFoundError(pattern)
        for path in matches:
            rel = path.relative_to(root)
            if (not path.is_file() or path.resolve() != path or
                    any(part.startswith('.') for part in rel.parts)):
                raise ValueError(f'Unexpected file: {rel}')
            yield rel


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def make_source(output, tracked):
    files = sorted(collect(ROOT, DESKTOP, tracked), key=lambda p: p.as_posix())
    required = {'engine/build.cmd', 'engine/main.cpp', 'engine/version.hpp', 'engine/update.hpp',
                'engine/dizzy.hpp', 'engine/wait.hpp', 'engine/busycheck.hpp', 'mac/pinfilter.h', 'mac/main.mm', 'mac/build-mac.sh',
                'mac/bundle.py', 'mac/build-cross.ps1', 'mac/validate.py'}
    required.update({'engine/manifest.hpp', 'engine/publisher.hpp', 'engine/install.hpp', 'mac/update.h'})
    required.update({'engine/breath.hpp', 'engine/continuity.hpp', 'engine/layercheck.hpp', 'engine/menucheck.hpp', 'engine/taskbarcheck.hpp'})
    required.update(f'assets/{n:03d}.pet' for n in (1, 4, 7, 25, 129, 151))
    required.update(f'assets/catalog/{n}.png' for n in (393, 133, 385, 587, 495, 722))
    required.update({'engine/catalog.hpp', 'engine/collection.hpp', 'engine/companions.hpp', 'mac/companions.h',
                     'mac/collection.h', 'source/companion-revisions.json', 'source/offline.py',
                     'source/panel_check.cmd', 'source/panel_check.cpp'})
    required.update(f'portable/models/{i}.ptm' for i in range(6))
    required.update(f'checks/posters/mini{i}.png' for i in range(6))
    missing = required.difference(rel.as_posix() for rel in files)
    if missing:
        raise ValueError(f'Missing desktop build inputs: {sorted(missing)}')
    with zipfile.ZipFile(output, 'w') as archive:
        for rel in files:
            info = zipfile.ZipInfo('PokeTrail/' + rel.as_posix(), (2026, 12, 28, 0, 0, 0))
            info.create_system = 3
            mode = 0o755 if rel.suffix == '.sh' else 0o644
            info.external_attr = (stat.S_IFREG | mode) << 16
            data = (ROOT / rel).read_bytes()
            if rel.suffix in TEXT_SOURCE:
                data = data.replace(b'\r\n', b'\n')
                if rel.suffix == '.cmd':
                    data = data.replace(b'\n', b'\r\n')
            archive.writestr(info, data, zipfile.ZIP_DEFLATED, compresslevel=6)
    print(f'Desktop sources: {len(files)} files, {output.stat().st_size:,} bytes')


def verify_bundle(path, version, platform):
    with zipfile.ZipFile(path) as archive:
        if archive.testzip() is not None:
            raise ValueError(f'Invalid ZIP: {path.name}')
        if platform == 'Windows':
            # Early releases included the version in both the folder and executable names.
            exe_name, = [n for n in archive.namelist() if n.endswith('.exe')]
            exe = archive.read(exe_name)
            if not exe.startswith(b'MZ') or (version + '\0').encode('utf-16le') not in exe:
                raise ValueError(f'Windows version mismatch: {path.name}')
            if version == VERSION and exe_name != 'PokeTrail/PokeTrail.exe':
                raise ValueError('Unexpected Windows update executable')
            return exe
        if platform == 'macOS':
            info = plistlib.loads(archive.read('PokeTrail.app/Contents/Info.plist'))
            if info['CFBundleShortVersionString'] != version:
                raise ValueError(f'Mac version mismatch: {path.name}')


def verify_history(downloads):
    if (len(set(HISTORY)) != 3 or not set(HISTORY).issubset(PAST_VERSIONS)
            or VERSION in PAST_VERSIONS):
        raise ValueError('Keep exactly three earlier releases separate from the current version')
    pinned = (downloads / 'history-sha256.txt').read_text(encoding='ascii').splitlines()
    hashes = []
    for version in HISTORY:
        for platform in PLATFORMS:
            path = downloads / f'PokeTrail-{version}-{platform}.zip'
            hashes.append(f'{digest(path)}  {path.name}')
            verify_bundle(path, version, platform)
    if hashes != pinned:
        raise ValueError('Historical downloads do not match the original release hashes')


def redirects():
    for old in PAST_VERSIONS:
        kinds = ('Source',) if old in HISTORY else (*PLATFORMS, 'Source')
        for kind in kinds:
            yield f'/download/PokeTrail-{old}-{kind}.zip /download/PokeTrail-{VERSION}-{kind}.zip 302\n'


def build():
    tracked = tracked_files()
    if DIST.resolve() != DIST or DIST.parent != ROOT:
        raise ValueError('Refusing to replace a linked directory')
    if DIST.exists():
        if any(DIST.iterdir()) and not any((DIST / 'download' / f'PokeTrail-{v}-Source.zip').is_file()
                                           for v in (VERSION, *PAST_VERSIONS)):
            raise ValueError('dist/ contains unrecognized files. Move it before building.')
        shutil.rmtree(DIST)
    downloads = DIST / 'download'
    downloads.mkdir(parents=True)
    make_source(downloads / SOURCE, tracked)
    for rel in collect(SITE, PUBLIC, tracked):
        (DIST / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(SITE / rel, DIST / rel)
    subprocess.run(['node', str(ROOT / 'web/verify-companions.mjs'), str(DIST)], check=True)
    subprocess.run([sys.executable, str(ROOT / 'source/offline.py'), str(downloads)], check=True)
    for i in range(12):
        for rel in (f'models/{i}.ptm', f'art/mini{i}.png', f'art/pose{i}.png'):
            if not (DIST / rel).is_file():
                raise FileNotFoundError(rel)
    expected = (SITE / 'download/SHA256SUMS.txt').read_text(encoding='ascii').splitlines()
    checks = []
    for name, platform in zip((*BINARIES, SOURCE), (*PLATFORMS, "Source")):
        path = downloads / name
        line = f'{digest(path)}  {name}'
        if name != SOURCE and line not in expected:
            raise ValueError(f'Wrong SHA-256: {name}')
        exe = verify_bundle(path, VERSION, platform)
        if platform == 'Windows':
            (downloads / f'PokeTrail-{VERSION}.exe').write_bytes(exe)
        checks.append(line)
    offline = downloads / 'PokeTrail-Companions.zip'
    checks.append(f'{digest(offline)}  {offline.name}')
    verify_history(downloads)
    # The updater uses the very same executable that is inside the public ZIP.
    subprocess.run(['node', str(ROOT / 'web/verify-update.mjs'), str(downloads), VERSION], check=True)
    # Announce a release only when both matching bundles have passed.
    (DIST / 'version.txt').write_bytes((VERSION + '\n').encode('ascii'))
    (DIST / '_headers').write_bytes(
        b'/version.txt\n  Cache-Control: no-store, max-age=0\n  X-Content-Type-Options: nosniff\n'
        b'/download/companions/catalog-1.bin\n  Cache-Control: no-store, max-age=0\n  X-Content-Type-Options: nosniff\n'
        b'/download/PokeTrail-Companions.zip\n  Cache-Control: no-cache\n  X-Content-Type-Options: nosniff\n'
        b'/download/update-v1.bin\n  Cache-Control: no-store, max-age=0\n  X-Content-Type-Options: nosniff\n')
    (downloads / 'SHA256SUMS.txt').write_bytes(('\n'.join(checks) + '\n').encode('ascii'))
    (DIST / '_redirects').write_text(''.join(redirects()), encoding='ascii', newline='\n')
    html = (DIST / 'index.html').read_text(encoding='utf-8')
    urls = re.findall(r'(?:src|href)="([^"#]+)"', html)
    # The visible source link opens GitHub. Keep the local source archive for
    # the offline bundle and older bookmarks.
    source_link = re.search(r'<a\b[^>]*\bclass="source-link"[^>]*>', html)
    if (not source_link or f'href="{REPOSITORY}"' not in source_link[0]
            or re.search(r'\sdownload\b', source_link[0])):
        raise ValueError('The footer source link must open the GitHub repository')
    for name in BINARIES:
        if 'download/' + name not in urls:
            raise ValueError(f'Missing download link: {name}')
    panel = re.search(r'<details class="history">(.*?)</details>', html, re.S)
    if not panel or tuple(re.findall(r'href="download/([^"]+\.zip)"', panel[1])) != ARCHIVES:
        raise ValueError('The collapsed history panel must list both downloads for each saved release')
    for url in urls:
        if not url.startswith('https://') and not (DIST / url).is_file():
            raise FileNotFoundError(url)
    for path in DIST.rglob('*'):
        if path.is_file() and path.stat().st_size > 25 * 1024 * 1024:
            raise ValueError(f'File exceeds the Pages size limit: {path.name}')
    print('Ready: dist/ (Windows, macOS, desktop source and three historical releases checked)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serve', action='store_true')
    parser.add_argument('--port', type=int, default=8765)
    args = parser.parse_args()
    build()
    if args.serve:
        SimpleHTTPRequestHandler.extensions_map['.wasm'] = 'application/wasm'
        handler = partial(SimpleHTTPRequestHandler, directory=str(DIST))
        with ThreadingHTTPServer(('127.0.0.1', args.port), handler) as server:
            print(f'PokéTrail: http://127.0.0.1:{args.port}/', flush=True)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
