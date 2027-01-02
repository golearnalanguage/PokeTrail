"""Assemble local previews only. The signed offline library stays outside each app."""
from pathlib import Path
import argparse
import hashlib
import json
import plistlib
import struct
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
release = "3.0.0"
species = (393, 133, 385, 587, 495, 722)


def check(ok, why):
    if not ok:
        raise ValueError(why)


def store_files():
    store = root / "build/CompanionStore"
    versions = json.loads((root / "source/companion-revisions.json").read_text(encoding="utf-8"))
    catalog = (store / "catalog-1.bin").read_bytes()
    check(len(catalog) == 436 * len(species), "incomplete catalog")
    yield "CompanionStore/catalog-1.bin", catalog
    for slot, dex in enumerate(species):
        rev = versions[str(dex)]
        name = f"{dex}-{rev}.ptp"
        data = (store / name).read_bytes()
        head = catalog[436*slot:436*(slot+1)]
        check(head == data[:436] and head[:8] == b"PT-Pet1\n", "wrong entry for " + name)
        check(struct.unpack_from("<III", head, 8) == (dex, rev, len(data)-436), "wrong size or revision")
        check(data[436:448] == b"TRAIL2M1"+struct.pack("<I", dex), "wrong model")
        check(hashlib.sha256(data[436:]).digest() == head[20:52], "payload changed")
        yield "CompanionStore/" + name, data


def windows():
    file = root / "bin/local/PokeTrail.exe"
    data = file.read_bytes()
    check(data[:2] == b"MZ" and "CompanionStore".encode("utf-16le") in data, "use engine/build.cmd local")
    check("/download/companions".encode("utf-16le") not in data, "unexpected network build")
    check(all((root / "bin/local" / name).read_bytes() == value for name, value in store_files()),
          "rebuild the preview with the current store")
    yield file.name, data


def macos():
    bundle = root / "release/PokeTrail.app"
    info = plistlib.loads((bundle / "Contents/Info.plist").read_bytes())
    check(info['CFBundleShortVersionString'] == release, "wrong Mac version")
    app = (bundle / "Contents/MacOS/PokeTrail").read_bytes()
    check(b"CompanionStore" in app and b"download/companions" not in app, "use TRAIL_LOCAL=1")
    for item in sorted(bundle.rglob("*")):
        check(not item.is_symlink(), "unexpected Mac link")
        if item.is_file():
            name = item.relative_to(bundle.parent).as_posix()
            check(item.suffix not in (".rig", ".ptp", ".pet"), "unexpected optional model")
            yield name, item.read_bytes()


def guide(win):
    start = ("Windows  x64\n\n解压整个文件夹，双击 PokeTrail.exe。旧版运行时，可先从托盘退出旧版，再启用新版。"
             if win else
             "macOS  13+  ·  Apple 芯片和 Intel\n\n解压完整文件夹，保留 PokeTrail.app 和 CompanionStore 在一起。"
             "需要移到“应用程序”时，请移动整个文件夹。\n这是临时签名的本地测试包，未经 Apple 公证，系统可能会阻止启动。")
    cards = " 也可直接点击卡片右上角的下载图标。" if win else ""
    panel = ("点「−」最小化到任务栏，点击任务栏图标可还原或再次最小化。点「×」收进系统托盘。"
             "单击托盘图标打开面板。要完全退出，右击托盘图标选择「退出并还原指针」。\n\n" if win else "")
    return (f"PokéTrail  {release}  ·  本地体验版  ·  {start}\n\n"
            f"{panel}伙伴列表每页六只，可点击两侧箭头翻页。第一页的六只始终可用。\n"
            "第二页先选伙伴，再点「下载并使用」。"+cards+"\n"
            "点已安装伙伴即可切换。要移除它，选中后点「卸载」。\n"
            "查看未安装的伙伴不会打断桌面指针。切换伙伴后，程序会释放上一只扩展模型。\n\n"
            "串流到大屏只有圆点时，在 Windows 托盘或 Mac 菜单栏的 PokéTrail 菜单中勾选「允许录屏显示伙伴（串流显示）」，并在串流软件中选择整个显示器。\n"
            "勾选期间截图也可能拍到伙伴。取消勾选或重启应用后恢复默认设置。\n\n"
            "试试新动作\n"
            "伊布、基拉祈、电飞鼠和藤藤蛇的模型都放大了 10%，指针圆点的大小不变。\n"
            "选电飞鼠，先慢移鼠标，再持续加速。它会迈大步助跑、蹬地起飞，越飞越平，放慢后收翼落地。停下来还有机会原地滑翔。\n"
            "把「跟随速度」调到 0，分别试试「指针间距」+35 和 +50。左右快速移动再停住。间距越大，伙伴会多追一段，最后停得更靠右上。\n"
            "选伊布或基拉祈，在桌面停约 4 秒。移开再停一次，就能看另一套动作。\n"
            "伊布会坐下或俯身抬爪。坐久了它会低头打盹，移动鼠标就会起身追上来。\n"
            "打开「互动特效」，基拉祈合掌祈愿时，掌心和三张符纸会亮起白光，随后有一颗流星斜着划过。轻滚一格，星形头部会渐亮再渐暗。连续滚动时有轻缓的明暗起伏。\n"
            "藤藤蛇单击甩左藤，双击先左后右，右键双藤齐击，长按仍能抓住圆点。\n"
            "用波加曼或木木枭按住左键左右拖动，看看它们怎样低头、转身和跟上圆点。\n"
            "移动鼠标的同时滚动滚轮，看波加曼和伊布边滚边转弯，或者让木木枭直立转圈。\n"
            "让鼠标停几秒，再挪动、再停下。不同伙伴会轮换小动作，偶尔还会放电、卷起飞叶或吐泡泡。\n\n"
            "本地版通过旁边的 CompanionStore 离线安装。请保留此文件夹。"
            "如需一次导入六只，可将单独离线包中的 CompanionStore 合并到此处，再重启应用。手动卸载过的伙伴不会自动装回。\n"
            "「检查并更新」会检查本地资源库，发现新资源后可点「更新资源」。"
            "本地版不会通过官网更新主程序。\n")


def package(out, system):
    win = system == "Windows"
    title = f"PokeTrail-{system}-{release}-local"
    dest = out / (title + ".zip")
    stage = dest.with_suffix(".zip.part")
    files = dict(windows() if win else macos())
    files.update(store_files())
    files["体验说明.txt"] = guide(win).encode("utf-8-sig")
    def mode(p):
        return 0o100755 if p.endswith(("/MacOS/PokeTrail", ".exe")) else 0o100644
    with ZipFile(stage, "w") as archive:
        for key, data in files.items():
            entry = ZipInfo(title + "/" + key, (2027, 1, 1, 0, 0, 0))
            entry.create_system = 3
            entry.external_attr = mode(key) << 16
            archive.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=8)
    with ZipFile(stage) as archive:
        check(archive.testzip() is None and len(archive.namelist()) == len(files), "archive error")
        for key, data in files.items():
            entry = archive.getinfo(title + "/" + key)
            check(entry.external_attr >> 16 == mode(key) and archive.read(entry) == data, key)
        if not win:
            with tempfile.TemporaryDirectory() as folder:
                archive.extractall(folder)
                contents = Path(folder) / title / "PokeTrail.app/Contents"
                subprocess.run([sys.executable, str(root/"mac/validate.py"), str(contents)], check=True)
    stage.replace(dest)
    print(dest.name, dest.stat().st_size, "bytes,", len(files), "files")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, default=root/"build/local-preview", nargs="?")
    parser.add_argument("--system", choices=["Windows", "macOS", "both"], default="both")
    args = parser.parse_args()
    args.folder.mkdir(parents=True, exist_ok=True)
    for platform in ("Windows", "macOS"):
        if args.system in (platform, "both"):
            package(args.folder, platform)
