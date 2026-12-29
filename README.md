# DCP-o-matic libass

基于 [DCP-o-matic 2.18.39](https://github.com/cth103/dcpomatic) 的非官方 Windows x64 修改版。项目将 ASS/SSA 字幕交给 libass 渲染，并把字幕直接合成到 DCP 画面中。

## 关键功能

- 支持外挂 ASS/SSA 字幕文件。
- 支持视频内嵌的 ASS/SSA 字幕轨道。
- 支持为多视频工程分别绑定字幕来源。
- 支持指定额外字体目录，减少字体替代造成的版式变化。
- 在 GUI 预览中检查字幕位置、字体和时间同步。
- 提供 `dcpomatic2_create.exe`、`dcpomatic2_cli.exe`、`dcpomatic2_verify_cli.exe` 和 `dcpomatic2_player.exe`。
- 保留 DCP-o-matic 的 DCP 创建、编码、验证和播放工作流。

字幕会成为画面的一部分，放映时无法单独关闭。v0.2.1 是本项目的独立版本号，不替代 DCP-o-matic 原生版本号。

## Windows x64 下载

- [Windows x64 完整便携包](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/DCP-o-matic-libass-v0.2.1-Windows-x64.zip)
- [对应源码和构建材料](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/DCP-o-matic-libass-v0.2.1-Windows-source.zip)
- [SHA-256 校验文件](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/SHA256SUMS.txt)

将 Windows ZIP 完整解压到新目录，运行 `runtime/bin/dcpomatic2.exe`。播放已生成的 DCP 时，运行同目录的 `runtime/bin/dcpomatic2_player.exe`。请保留 `runtime` 的目录结构，不要混用其他版本的 DLL。

## 快速开始

### 图形界面

1. 启动 `runtime/bin/dcpomatic2.exe`。
2. 创建工程并添加视频素材。
3. 在对应视频的字幕设置中选择外挂 ASS/SSA 文件，或选择内嵌 ASS/SSA 轨道。
4. 需要额外字体时，指定字体目录。
5. 预览字幕，检查字体替代、位置和时间同步。
6. 保存工程并开始制作 DCP。
7. 使用 `dcpomatic2_player.exe` 播放成品，使用 `dcpomatic2_verify_cli.exe` 做完整性检查。

多视频工程应在 GUI 中逐个视频设置字幕绑定。这样可以让每个视频使用不同的字幕文件、内嵌轨道或字体目录。

### PowerShell 命令行

先定位发布包中的程序。

```powershell
$bin = (Resolve-Path '.\runtime\bin').Path
$create = Join-Path $bin 'dcpomatic2_create.exe'
$cli = Join-Path $bin 'dcpomatic2_cli.exe'
$verify = Join-Path $bin 'dcpomatic2_verify_cli.exe'
```

使用外挂字幕创建工程。

```powershell
$media = 'E:\Media\Example Film.mkv'
$ass = 'E:\Media\Example Film.ass'
$fonts = 'E:\Media\Fonts'
$film = 'E:\Projects\Example-External'

& $create -o $film --ass $ass --ass-fonts $fonts $media
```

使用内嵌 ASS/SSA 轨道创建工程。轨道编号从 0 开始。

```powershell
$film = 'E:\Projects\Example-Embedded'
& $create -o $film --ass-track 0 $media
```

制作 DCP 并在成功时输出成品路径。

```powershell
& $cli --dcp-path make-dcp $film
```

验证已有 DCP。

```powershell
$dcp = 'E:\Projects\Example-Embedded\Example-Embedded_DCP'
$report = 'E:\Reports\Example-Embedded.txt'

$messages = & $verify -q -o $report $dcp 2>&1
$exitCode = $LASTEXITCODE
$messages
"Exit code = $exitCode"
```

## 字幕参数和限制

- `--ass <file>` 指定外挂 ASS/SSA 文件。
- `--ass-track <n>` 指定内嵌 ASS/SSA 轨道，编号从 0 开始。
- `--ass-fonts <dir>` 指定额外字体目录。
- `--allow-missing-ass-fonts` 允许缺少字体或发生字体替代时继续编码。只有确认可以接受替代效果时才使用。
- `--ass` 和 `--ass-track` 不能同时使用。
- 创建器直接指定字幕源时，工程必须恰好包含一个 FFmpeg 视频。多视频字幕绑定请使用 GUI。
- 字幕参数会保存到工程。后续编码省略字幕选项时，会继续使用工程中已保存的绑定。
- 需要关闭字幕绑定时，在 GUI 中将对应视频的字幕设置为 `Disabled`。

完整的命令行选项和验证器说明见 [Windows 命令行手册](docs/CLI_REFERENCE.md)。

## 验证和已知范围

发布前已用带 ASS 字幕的 24 fps 测试片生成 2K SMPTE DCP，验证器通过，解码画面确认字幕出现在指定时间段。发布包中的 260 个 runtime 文件与已验证的 Windows runtime 一致。

本次正式发布覆盖 Windows x64。Batch Converter 的独立完整编码流程和播放器 GUI 回归没有在发布前重新执行。macOS 版本仍待实机验收，本 Release 不附 macOS 安装包。

## 开发和构建

主分支已包含程序源码和构建脚本，普通克隆即可获取代码。

```sh
git clone https://github.com/Mike1917/dcpomatic-libass.git
cd dcpomatic-libass
```

- [程序源码](src/)
- [构建说明](BUILD.md)
- [Windows 分发材料和构建输入](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/DCP-o-matic-libass-v0.2.1-Windows-source.zip)
- [上游 DCP-o-matic](https://github.com/cth103/dcpomatic)

## 源码和许可

Mike1917 于 2026 年 9 月 16 日和 12 月 26 日在 DCP-o-matic 2.18.39 基础上集成 libass、预览、命令行选项和打包支持。历史构建的 Windows 版本号仍显示 `b4892b1de`，v0.2.1 是本项目的私有版本号。

本项目沿用上游 [GPL v2 或更新版本](COPYING)，另见 [OpenSSL 许可](LICENSE.openssl)。第三方组件保留各自许可。Windows-source.zip 包含源码快照、组件映射、构建脚本、许可证和校验材料。
