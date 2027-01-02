"""Build a deterministic, data-only companion ZIP from the published signed feed."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
NAME = 'PokeTrail-Companions.zip'
ORDER = (393, 133, 385, 587, 495, 722)
NOTE = """PokéTrail 3.0 · 六只新伙伴离线包
波加曼、伊布、基拉祈、电飞鼠、藤藤蛇、木木枭

先从托盘或菜单栏完全退出 PokéTrail。
将整个 CompanionStore 文件夹放到 PokeTrail.exe 或 PokeTrail.app 旁边。
Mac 请勿放进 .app 内部。如果应用目录不可写，也可以放到下列个人目录。
Windows   %LOCALAPPDATA%\\PokeTrail
macOS     ~/Library/Application Support/PokeTrail

重新打开 3.0 版应用。伙伴会逐只校验并导入，已安装的较新资源会保留。
手动卸载过的伙伴不会自动装回。选中它并点击「离线安装」即可恢复。
导入后可移走此文件夹。若需要离线重装，请保留完整文件夹和此说明。
本包仅含伙伴数据，无法单独运行，也不替代应用更新。
"""

def package(dest):
    folder = dest / 'companions'
    table = (folder / 'catalog-1.bin').read_bytes()
    revisions = json.loads((ROOT / 'source/companion-revisions.json').read_text(encoding='utf-8'))
    if len(table) != 436 * len(ORDER):
        raise ValueError('Incomplete companion index')
    files = {'install-all.txt': NOTE.encode('utf-8-sig'), 'catalog-1.bin': table}
    for n, dex in enumerate(ORDER):
        entry = table[n*436:(n+1)*436]
        rev = revisions[str(dex)]
        name = f'{dex}-{rev}.ptp'
        payload = (folder / name).read_bytes()
        if (not payload.startswith(entry) or entry[:8] != b'PT-Pet1\n'
            or struct.unpack_from('<III', entry, 8) != (dex, rev, len(payload)-436)
            or payload[436:448] != b'TRAIL2M1' + struct.pack('<I', dex)
            or hashlib.sha256(payload[436:]).digest() != entry[20:52]):
            raise ValueError('Invalid companion data: ' + name)
        files[name] = payload
    output = dest / NAME
    with zipfile.ZipFile(output, 'w') as archive:
        for name, data in files.items():
            info = zipfile.ZipInfo('CompanionStore/' + name, (2026, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(output) as archive:
        for name, data in files.items():
            if archive.read('CompanionStore/' + name) != data:
                raise ValueError('Changed in ZIP: ' + name)
    return output

if __name__ == '__main__':
    target = package(Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'site/dist/download')
    print(target.name, target.stat().st_size, hashlib.sha256(target.read_bytes()).hexdigest())
