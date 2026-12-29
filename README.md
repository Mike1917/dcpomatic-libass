# DCP-o-matic libass

基于 [DCP-o-matic 2.18.39](https://github.com/cth103/dcpomatic) 的非官方修改版。通过 libass 将 ASS/SSA 字幕烧录到 DCP 画面中。字幕成为画面的一部分，放映时无法关闭。v0.2.1 是本项目的独立版本号。

## Windows x64 便携版

[下载 Windows x64 ZIP](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/DCP-o-matic-libass-v0.2.1-Windows-x64.zip) · [对应源码和构建材料](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/DCP-o-matic-libass-v0.2.1-Windows-source.zip) · [SHA-256 校验值](https://github.com/Mike1917/dcpomatic-libass/releases/download/v0.2.1/SHA256SUMS.txt)

将 ZIP 完整解压到新目录，运行 `runtime/bin/dcpomatic2.exe`。如需播放成品，运行同目录的 `dcpomatic2_player.exe`。请保留原目录结构，避免混用旧版 DLL。

## 开发源码

主分支已包含程序源码和构建脚本。普通克隆即可获取代码。上游测试媒体由可选子模块 test/data 单独提供。

```sh
git clone https://github.com/Mike1917/dcpomatic-libass.git
cd dcpomatic-libass
```

[程序源码](src/) · [构建说明](BUILD.md) · [Windows 命令行手册](docs/CLI_REFERENCE.md)

## 字幕设置

在图形界面中为每段视频单独绑定字幕。命令行创建单视频工程时，外挂字幕与内嵌轨道二选一。轨道序号从 0 开始。

```powershell
dcpomatic2_create.exe -o FilmExternal --ass subtitles.ass --ass-fonts fonts video.mkv
dcpomatic2_create.exe -o FilmEmbedded --ass-track 0 video.mkv
```

以上命令创建工程。编码前请预览字幕位置、字体替换和时间同步。

## 构建与验证

这是基于 DCP-o-matic 2.18.39 和 libass 0.17.5 的非官方 Windows 版本。程序沿用 2026 年 9 月的便携构建，原生版本号显示 b4892b1de。260 个运行时文件与历史包逐一核对一致。发布前使用带 ASS 字幕的 24 帧测试片生成 2K SMPTE DCP，校验通过，解码后确认字幕只在指定的 12 帧出现。

没有重新执行 Batch Converter 的完整独立编码流程或播放器 GUI 回归。本次正式发布仅涵盖 Windows x64。macOS 仍待实机验收，未附安装包。

## 源码与许可

Mike1917 于 2026 年 9 月 16 日和 12 月 26 日在 [DCP-o-matic 2.18.39](https://github.com/cth103/dcpomatic/tree/752926355ddc5ee2f3661d3a1169aaf5ce63a3e3) 基础上集成 libass、预览、命令行选项与打包支持。导入的开发快照对应 2cd55da64d96ab2dd488a781d4a4c1e3bb8da650。历史文件中的 private 指原构建系列。

如需核对 Windows v0.2.1 的构建输入，请下载上方的配套源码包。它包含两份历史源码、组件映射、构建脚本和许可证。v0.2.1 标签保留了合并前的子模块结构，GitHub 自动生成的标签压缩包不含子模块内容。

本项目沿用上游 [GPL v2 或更新版本](COPYING)，另见 [OpenSSL 许可](LICENSE.openssl)。第三方组件保留各自许可。
