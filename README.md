# DCP-o-matic libass

基于 [DCP-o-matic 2.18.39](https://github.com/cth103/dcpomatic) 的非官方修改版。通过 libass 将 ASS/SSA 字幕烧录到 DCP 画面中。字幕成为画面的一部分，放映时无法关闭。v0.2.1 是本项目的独立版本号。

## 获取源码

```sh
git clone --branch v0.2.1 --recurse-submodules=dcpomatic-libass-prototype https://github.com/Mike1917/dcpomatic-libass.git
```

[源码仓库](https://github.com/Mike1917/dcpomatic-libass-source/tree/v0.2.1) · [构建说明](https://github.com/Mike1917/dcpomatic-libass-source/blob/v0.2.1/BUILD.md) · [Windows 命令行手册](docs/CLI_REFERENCE.md)

## 字幕设置

在图形界面中为每段视频单独绑定字幕。命令行创建单视频工程时，外挂字幕与内嵌轨道二选一。轨道序号从 0 开始。

```powershell
dcpomatic2_create.exe -o FilmExternal --ass subtitles.ass --ass-fonts fonts video.mkv
dcpomatic2_create.exe -o FilmEmbedded --ass-track 0 video.mkv
```

以上命令创建工程。编码前请预览字幕位置、字体替换和时间同步。

## v0.2.1 源码预发布

包含多视频字幕绑定、内嵌字体支持、预览状态修复和 Apple Silicon 打包脚本。Windows 历史安装包早于本次源码快照。Mac 版仅完成打包、签名和命令行启动检查，图形界面、字幕预览与完整 DCP 输出尚待实机验收。本次不分发安装包、测试媒体或字体。

本项目沿用上游 [GNU GPL v2 或更新版本](COPYING)。第三方组件保留各自许可。请在提交问题时提供系统版本、复现步骤和脱敏日志。
