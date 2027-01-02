# PokéTrail 3.0.0 伙伴资源

## 上手

如果拿到的是本地预览包，请解压完整的本地包，保留主程序旁边的 `CompanionStore`。Windows 打开 `PokeTrail.exe`。Mac 打开 `PokeTrail.app`，若要移到“应用程序”，可以把两者所在的文件夹一起移过去。Mac 包支持 macOS 13 及以上的 Apple 芯片和 Intel 机型，仅做了临时签名，未公证。系统可能会拦截启动。

- 伙伴列表保持一行，每页六只。用两侧箭头翻页，桌面伙伴会继续跟随，点卡片才会切换。
- 第一页的六只随应用提供。每次启动都直接解码六个模型，用真实模型绘制图鉴和主预览。它们没有卸载按钮。
- 第二页的六张卡片始终显示形象和名字。选中未安装的伙伴，上方会显示资源状态和大小。点击「下载并使用」即可安装并切换。Windows 还可直接点卡片右上角的下载图标。
- 浏览未安装的伙伴时，原来的伙伴照常跟随。选中已安装的伙伴即可使用。可在预览区点击「卸载」，卸载当前伙伴后回到内置伙伴。
- 「检查并更新」在本地版只检查旁边的资源库。资源有更新时，卡片会出现上箭头。选择该伙伴后点「更新资源」。资源更新不会重启程序。
- Windows 支持 Tab 切换控件，回车或空格确认。选中列表后左右键切换伙伴，上下键或 Page Up、Page Down 翻页。按数字键 1 到 6 可选择当前页的伙伴。
- 本地的「下载」从旁边的资源库读取对应的包，验证后写入用户目录。离线也可以试用。卸载删除这一只的安装副本，保留离线资源库供重装。首次启动不会批量安装。

## 正式版与离线包

常规安装包只附带前六只和新增伙伴的列表图。选中新伙伴后点「下载并使用」，网络中断时可以重试。失败不会覆盖已安装的伙伴。主程序更新失败时，可从官网重新获取完整安装包，保留用户目录里的配置和伙伴。

如果无法在应用内下载，请使用[伙伴离线包](https://poketrail.pages.dev/#offline)。完全退出应用，将 ZIP 里的 `CompanionStore` 文件夹放在 `PokeTrail.exe` 或 `PokeTrail.app` 旁边，保留其中的 `install-all.txt` 和其余文件，再启动应用。Mac 请勿改动 `.app` 内部。也可以把整个文件夹放进 `%LOCALAPPDATA%\PokeTrail` 或 `~/Library/Application Support/PokeTrail`。

程序先核对清单，随后在后台逐只校验和安装，不批量解码。不会覆盖较新资源。主动卸载过的伙伴可在列表里点「离线安装」恢复。安装成功后可以移走离线源。请勿直接把源目录里的文件复制进 `Companions` 缓存。

如需从完整仓库单独生成并验证离线 ZIP，在项目根目录运行以下命令。仅有桌面源码时请从官网下载资源包。

```sh
node web/verify-companions.mjs site/dist
python source/offline.py site/dist/download
```

## 试试这些动作

这一版将伊布、基拉祈、电飞鼠和藤藤蛇的桌面模型放大了 10%。已保存的大小、圆点和指针间距保持不变。

- 藤藤蛇轻点左键出左藤，双击先左后右，右键让两条藤蔓同时出击。长按或拖动依旧用双藤抓住圆点。滚轮还在收势时点一下，转正后会接着出鞭。
- 电飞鼠慢走时步子小，加速时会前倾、迈大步，再蹬地展开飞膜。短促挪动鼠标时会留在地面。以 50 px 为例，持续超过约 380 px/s 才会起飞。越快飞得越平，快速折返时继续滑翔，降到约 280 px/s 以下才收翼落地。
- 选择伊布或基拉祈，在桌面停约 4 秒。移动一段距离后再停一次，就能看到另一套动作。每只伙伴分别轮换，短暂停一下不会用掉下一次机会。
- 桌面上的伊布有时会坐下，有时会俯身轮流抬起两只前爪。坐稳后它会动耳朵，再等一会儿就坐着打盹。移动鼠标后，它会撑起后腿，迈步追上来。面板里自动播放的展示会自行起身，继续下一轮。
- 基拉祈会轮流合掌许愿和张开双臂。打开「互动特效」后，许愿时三张符纸和两只手心会亮起白光，随后划过一颗流星。轻滚一格，星形头部随旋转逐渐亮起、淡出。连续滚动时有轻缓的明暗起伏，反向时亮度会自然衔接。
- 试着左右横移再停住，伙伴会在原来的高度收步，再迈向圆点右上方。
- 波加曼收脚藏喙，伊布把耳朵和尾巴卷入轮廓。木木枭展开翅膀，沿竖直轴旋转。可连续滚动、反向，再停下来观察收势。
- 电飞鼠的伸展和原地滑翔也会轮换。停下来几秒，再挪动鼠标、重新停下。可以找找伊布抬爪、皮卡丘揉鼻子、木木枭整理叶结和波加曼梳理翅膀。停留足够久会照常打盹。
- 打开特效后，部分停留会看到放电、飞叶、气泡、星光或小火龙烤圆点。关闭特效仍会保留身体动作。文字和边缘指针切换时，装饰会淡出。

## 存储和版本

Windows 安装副本位于 `%LOCALAPPDATA%\PokeTrail\Companions`，Mac 位于 `~/Library/Application Support/PokeTrail/Companions`。Mac 本地版也能从 `~/Library/Application Support/PokeTrail/CompanionStore` 读取离线源。

| 编号 | 名字 | 跟随和交互细节 |
| --- | --- | --- |
| 0393 | 波加曼 | 小步摇摆，冲刺时俯身滑行，低头用喙叼住圆点 |
| 0133 | 伊布 | 四足跑，俯身叼住，交替抬爪，坐着打盹，起身追赶 |
| 0385 | 基拉祈 | 轻轻漂浮，张开双臂引来星光，合掌许愿后望向流星 |
| 0587 | 电飞鼠 | 小跑后展开飞膜滑翔，抓取时脸颊闪电随头转动 |
| 0495 | 藤藤蛇 | 随速度压低身体，藤鞭从两侧伸出抓住圆点 |
| 0722 | 木木枭 | 转头张望，振翅起飞，收翅落下，用喙叼住圆点 |

每次启动只读取附加包的签名头和大小。只对上次选中的已安装伙伴进行完整校验和解码。切换时保留原伙伴直到新模型可用，显示线程交接后释放旧模型。未选中的下载任务只校验并写入文件。资源库暂时不可用时，已经安装好的伙伴仍可独立读取。

新增伙伴的桌面绘制会观察持续负载，在小尺寸或高像素密度下调整抗锯齿采样，必要时根据显示器刷新率降低绘制频率。负载恢复后逐步还原。动画依然按实际经过的时间推进。

## 本地构建

在项目根目录运行。Windows 需要 VS 2022 的 C++ 桌面工作负载和 Windows SDK。已有签名包时，将完整的离线源放进 `build/CompanionStore` 即可，无需 Blender 或签名权限。

~~~powershell
.\engine\build.cmd local
.\bin\local\PokeTrail.exe
~~~

Mac 需要 Xcode 命令行工具及 Python 3。构建后让 `CompanionStore` 和应用保持同级。

~~~sh
TRAIL_LOCAL=1 sh mac/build-mac.sh
cp -R build/CompanionStore release/
open release/PokeTrail.app
~~~

### 打包离线体验版

构建完成后在项目根目录运行。脚本会检查主程序的本地模式、资源版本和解压后的文件。只构建了一个平台时，在命令末尾加上 `--system Windows` 或 `--system macOS`。

~~~sh
python3 source/local-preview.py build/local-preview
~~~

在 Windows 中也可以用 `python` 运行脚本。下列命令会从压缩包中取出实际交付文件，在独立目录中逐只安装、读取、绘制和卸载，并核对内置模型及列表图片。

~~~powershell
.\engine\build.cmd companions
$dir = Join-Path $PWD 'build/local-preview'
Expand-Archive -LiteralPath "$dir/PokeTrail-Windows-3.0.0-local.zip" -DestinationPath "$dir/check" -Force
Push-Location engine
try {
  ..\bin\companions_test.exe package "$dir/check/PokeTrail-Windows-3.0.0-local"
} finally { Pop-Location }
~~~

## 重新导出资源

先将环境变量 `POKETRAIL_ASSETS` 设为本机的模型素材根目录。构建普通桌面应用无需原始素材。

以下步骤供使用原始 Blender 工程的维护者执行。Blender 5.1 读取本地资产，禁用嵌入脚本，不回写源文件。木木枭的工程文件编号为 0841，图鉴及资源包仍使用 722。打包脚本使用当前 Windows 用户已有的发布者签名密钥，通过公钥校验后在本机签名。应用用户无需密钥。

~~~powershell
blender --background --factory-startup --disable-autoexec --python-exit-code 7 -P source/export.py -- "$env:POKETRAIL_ASSETS" build/optional --companions
.\engine\build.cmd bake
pwsh -File source/companions.ps1
.\engine\build.cmd local
~~~

每只伙伴使用独立的递增修订号，记录在 `source/companion-revisions.json`。资源变动时只提升对应编号，保留旧版文件，生成 `编号-修订号.ptp` 和 `catalog-1.bin`。模型包括骨骼、材质和动作数据。新增物种、改变骨骼约定或改变程序里的行为逻辑仍需要更新主程序。离线包不包含私钥、Blender 工程或测试文件。

常规构建不带 `TRAIL_LOCAL`，按固定 HTTPS 路径读取资源。本地构建不会上传仓库、发布网站或请求线上资源包。

## 开发测试

测试程序用临时目录和合成鼠标输入，桌面测试会把光标写入替换成进程内记录。完整资源测试需要 `build/optional`、第一版签名源和一份仅提升波加曼修订号的 `build/test-update`。可在开发环境使用下列命令创建测试源，测试源不进入交付包。

~~~powershell
$versions = Get-Content source/companion-revisions.json -Raw | ConvertFrom-Json -AsHashtable
$versions['393'] = 2
$versions | ConvertTo-Json | Set-Content -LiteralPath build/test-versions.json -Encoding utf8
pwsh -File source/companions.ps1 -Revisions build/test-versions.json -Output build/test-update
.\engine\build.cmd companions
Push-Location engine
try {
  ..\bin\companions_test.exe
  ..\bin\companions_test.exe pages
  ..\bin\companions_test.exe contacts
  ..\bin\companions_test.exe quietposes
  ..\bin\companions_test.exe expressions
  ..\bin\companions_test.exe kinetic
  ..\bin\companions_test.exe bounds
  ..\bin\companions_test.exe bench
} finally { Pop-Location }
~~~

`checks` 目录包含未下载、更新、安装后、深色主题以及抓取、旋转、边角和放电的渲染图。`bench` 测的是本机离屏绘制，结果不含显示合成和下载时间。
