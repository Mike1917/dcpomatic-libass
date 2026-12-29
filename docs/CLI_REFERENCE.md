# DCP-o-matic Libass 命令行速查手册

适用版本为本项目 **Windows x64 v0.2.1**，示例使用 PowerShell。按用户当前指令选择单条命令。示例中的文件名、轨号和制作参数仅用于说明语法，不代表用户偏好。

## 按意图查命令

| 用户意图 | 调用方式 | 影响 |
|---|---|---|
| 查看已有工程设置 | `& $cli dump $film` | 输出摘要，不启动编码 |
| 从素材生成工程 | `& $create -o $film $media` | 写入工程目录 |
| 查看拟生成的工程 XML | `& $create $media` | 将元数据写到标准输出 |
| 按已有设置制作 DCP | `& $cli make-dcp $film` | 启动编码，写入成品 |
| 制作并返回成品路径 | `& $cli --dcp-path make-dcp $film` | 成功后输出路径，关闭进度输出 |
| 检查已有 DCP | `& $verify $dcp` | 输出检查结果 |
| 保存检查报告 | `& $verify -o $report $dcp` | 写入指定报告文件 |

**只查看工程时，显式使用 `dump`。** 直接执行 `& $cli $film` 默认会启动制作。编码器的字幕参数还会写回工程。

## 程序与路径

在项目根目录运行以下代码可定位三个程序并查看本机帮助。若移动了发布包，调整 `$bin`，保留完整的 `runtime` 目录。

```powershell
$bin = (Resolve-Path -LiteralPath '.\releases\v0.2.1\runtime\bin').Path
$create = Join-Path $bin 'dcpomatic2_create.exe'
$cli = Join-Path $bin 'dcpomatic2_cli.exe'
$verify = Join-Path $bin 'dcpomatic2_verify_cli.exe'

& $create --help
& $cli --help
& $verify --help
```

下列变量是独立的路径示例。执行前替换成实际绝对路径，保留带空格的路径为单个参数。

```powershell
$media = 'E:\Media\Example Film.mkv'       # 输入素材文件
$ass = 'E:\Media\Example Film.ass'         # 外挂字幕文件
$fonts = 'E:\Media\Fonts'                  # 额外字体目录
$film = 'E:\Projects\Example'              # 工程目录，创建后含 metadata.xml
$dcp = 'E:\Projects\Example\Example_DCP'  # 成品目录，含 ASSETMAP 或 ASSETMAP.xml
$report = 'E:\Reports\Example.txt'         # 报告文件，父目录须存在
```

创建工程时选择新的目标目录。读取和编码时传入包含 `metadata.xml` 的目录。验证时传入实际成品目录，目录名可从 `--dcp-path` 输出获取。不要根据工程名猜测成品名。

## ASS / SSA 字幕参数

| 参数 | 用法 |
|---|---|
| `--ass <file>` | 指定外部 ASS 文件，由 libass 渲染到画面 |
| `--ass-track <n>` | 指定内嵌 ASS/SSA 轨，从 0 开始计数，第二条为 1 |
| `--ass-fonts <dir>` | 指定额外字体目录，传入文件夹路径 |
| `--allow-missing-ass-fonts` | 仅编码器支持，允许缺字库或字体替代时继续。仅在用户接受替代效果时使用 |

- `--ass` 与 `--ass-track` 互斥。轨号按 ASS/SSA 轨列表确定，不能直接套用 FFprobe 的全局流编号。轨道语言或版本不明确时，先列出候选项供用户选择。
- 直接指定字幕源要求工程中恰好有一个 FFmpeg 视频。多视频工程可在 GUI 中逐个绑定，编码时沿用已保存的设置。
- 创建器使用 `--ass-fonts` 时须同时指定字幕源。编码器对已有单视频工程可单独更新字体目录。
- **编码器会持久保存字幕参数，后续编码失败也可能已经写回。** 省略字幕参数会沿用工程绑定。帮助中未列出清除绑定的开关，需关闭时可在 GUI 选择 `Disabled`。

以下两条示例分别创建不同工程，按需选用。

```powershell
& $create -o 'E:\Projects\External' --ass $ass --ass-fonts $fonts $media
& $create -o 'E:\Projects\Embedded' --ass-track 1 $media
```

## 创建器 dcpomatic2_create.exe

语法为 `& $create [工程选项] [素材选项] <素材路径> ...`。方括号表示可选项，尖括号表示需替换的值。

| 工程选项 | 含义 |
|---|---|
| `-o <dir>`、`-n <name>`、`-t <name>` | 工程目录、片名、已有模板名 |
| `-c <type>` | 内容类型，支持 FTR、SHR、TLR、TST、XSN、RTG、TSR、POL、PSA、ADV |
| `-f <rate>` | DCP 输出帧率，单位 fps，省略时程序按素材推断 |
| `--container-ratio <ratio>` | 画幅代码可选 119、133、137、138、166、178、185（Flat）、239（Scope） |
| `--twok` / `--fourk`、`--twod` / `--threed` | 分辨率和立体模式，每组按需选一项 |
| `--standard <standard>` | SMPTE 或 interop，帮助列出的默认值为 SMPTE |
| `--video-bit-rate <值>` | JPEG 2000 视频码率，单位 Mbit/s |
| `-a <n>`、`-s <n>` | 输出音频声道数、静态图片持续秒数 |
| `--encrypt` / `--no-encrypt` | 加密或明文输出 |
| `--no-use-isdcf-name` | 原样使用指定名称 |
| `--auto-crop-threshold <n>` | 自动裁切时判断黑色的阈值 |

以下选项作用于**紧随其后的素材**。多素材调用时，将各自的选项放在对应文件路径之前。

| 素材选项 | 含义 |
|---|---|
| `--auto-crop`、`--fill-crop` | 自动裁切黑边、裁切以填满容器 |
| `--colourspace <值>` | 输入色彩空间，可用 srgb、rec601、rec709、p3、p3-d65、p3-d60、rec1886、rec2020、sgamut3 |
| `--channel <声道>`、`--gain <值>` | 映射到指定声道、设置增益（dB） |
| `--fade-in <秒>`、`--fade-out <秒>` | 设置淡入、淡出时长 |
| `--left-eye`、`--right-eye` | 标记左眼或右眼素材 |
| `--cpl <id>`、`--kdm <文件>` | 为输入 DCP 选择播放列表或指定密钥文件 |

## 编码器 dcpomatic2_cli.exe

语法为 `& $cli [选项] <子命令> [参数]`。同一短选项在不同程序中可能含义不同。例如创建器的 `-t` 指模板，编码器的 `-t` 指本地编码线程数。

| 选项或子命令 | 行为 |
|---|---|
| `-n`、`-d` | 关闭进度输出、成功时输出 DCP 路径（隐含 `-n`） |
| `-r`、`-t <n>`、`-s <file>` | 仅本机编码、本地线程数、指定服务器列表文件 |
| `--hints` | 编码前分析工程，发现提示就中止。无提示时会继续编码 |
| `--no-check` | 跳过对工程素材是否变化的检查 |
| `--export-format <mov或mp4>` 与 `--export-filename <文件>` | 改为输出视频文件。帮助未列出指定起止时间的选项 |
| `-j <port>`、`-k` | 启动 JSON 服务、任务完成后继续运行 |
| `list-servers` | 持续列出编码服务器，按 Ctrl+C 退出 |

## 验证器 dcpomatic2_verify_cli.exe

`-q` 隐藏进度。报告选项 `-o` 接受以 `.txt`、`.htm`、`.html` 或 `.pdf` 结尾的文件名。以下命令捕获诊断信息及原生进程退出码。

```powershell
$messages = & $verify -q -o $report $dcp 2>&1
$exitCode = $LASTEXITCODE
$messages
"Exit code = $exitCode"
```

完整检查时保留默认检查项。以下选项会改变验证范围，使用后应在结果中说明。

| 选项 | 影响 |
|---|---|
| `--ignore-missing-assets` | 忽略缺失资产错误 |
| `--ignore-bv21-smpte` | 忽略非 SMPTE 引起的 BV2.1 对应错误 |
| `--no-asset-hash-check` | 跳过资产哈希校验 |
| `--asset-hash-check-maximum-size <MB>` | 仅对小于指定大小的资产做哈希校验 |
| `--no-picture-details-check` | 跳过 JPEG 2000 码流等画面细节检查 |

## 如何判断命令结果

- 每次调用后立即保存 `$LASTEXITCODE`。非零时保留原始诊断并报告失败。需要解析 XML 或成品路径时，单独捕获标准输出，避免混入错误流。
- 退出码为 0 时仍应核对目标文件或目录，读取报告中的警告。验证器无法判断字幕翻译、字体外观或选轨是否符合用户意图。
- 本机抽查结果为创建测试工程返回 0 并写出 `metadata.xml`，`dump` 可读取已有工程，缺少音视频 MXF 的样本验证返回 1。此处未测试完整编码和全部参数组合。

参数依据为发布包三个程序的 `--help`。字幕约束可查阅 [创建器源码](../dcpomatic-libass-prototype/src/lib/create_cli.cc) 和 [编码器源码](../dcpomatic-libass-prototype/src/lib/encode_cli.cc)。源码工作区与 Windows 发布包的构建时间不同，遇到差异时以目标程序实测为准。
