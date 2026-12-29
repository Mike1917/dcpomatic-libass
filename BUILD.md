# Building DCP-o-matic

Information on building DCP-o-matic can be found here:

https://dcpomatic.com/building/

## 私有 v0.2.1 的 macOS 构建

移植基线对应 `releases/v0.2.1.7z`。该包发布的是 Windows x64 运行时，基于
`b4892b1deab1a9d2dbdc54468dcabeab20c7b5c9` 和当时的工作树改动。构建时应使用
包含这些改动的私有源码工作树。只检出 `private-v0.1.2` 标签会缺少 v0.2.1 的功能。

### 准备 macOS 依赖

在目标架构的 Mac 上使用 Xcode Command Line Tools、Python 3.9 或更新版本，按
[上游 macOS 构建说明](https://dcpomatic.com/building/osx) 准备 `osx-environment` 和
`cdist`。选用与本项目上游基线 `752926355d` 兼容的依赖版本。构建目录和依赖前缀使用
无空格路径，`cdist` 配置中的 SDK 和 deployment target 应匹配环境构建时的设置。

例如在 Apple Silicon 上，若环境安装到 `$HOME/osx-environment/arm64/11.0`，可先用
`cdist` 构建并保留上游基线的依赖与命令行工具，再从本私有源码目录运行构建脚本。
`$HOME/dcpomatic-deps` 应是新的 `cdist` 工作目录，或已经完整构建好的同架构目录。

```sh
cdist -p dcpomatic -c 752926355d -t osx-arm -k -w "$HOME/dcpomatic-deps" build
bash platform/osx/build_private.sh "$HOME/dcpomatic-deps" "$HOME/osx-environment" arm64/11.0
```

Intel Mac 使用 `-t osx-intel`，并把脚本第三个参数改成对应的 `x86_64/<deployment>`。
脚本默认下载并核对 libass 0.17.5 源码的 SHA-256，也可通过第四个参数传入仓库里的
`build-environment/docker/windows-v2.18/packages/libass-0.17.5.tar.xz`。脚本构建
libass 时启用 Fontconfig，并将 dylib 安装到对应架构的 `osx-environment` 前缀。

### 构建输出与验收

输出在 `build/macos-<arch>/platform/osx/`，每个 `.app` 和 `.dmg` 对应一种架构。
主应用含 Create、编码和验证 CLI，另外生成 Batch Converter、Player、Verifier、
Encode Server、KDM Creator、Playlist Editor、Combiner 和 Editor。需要特权安装的
Disk Writer 单独按上游流程打包。私有包使用本地 ad hoc 签名，公开分发需要开发者签名和公证。

脚本检查 Mach-O 架构和随包动态库、验证签名、运行主包的 CLI `--version` 并校验 DMG。
实机验收还需要导入外部 ASS 和带字体附件的 MKV，检查逐视频绑定、切换轨道、预览 seek、
保存重开和 Batch 编码，然后用 Verifier 检查输出 DCP，并选取有字幕的画面与参考帧比对。

给只有 Apple Silicon Mac 的试用者，可用外层项目的 `scripts/export-macos-handoff.py`
生成本地构建包。包里的 `Build-v0.2.1.command` 下载公开依赖并在该机器上生成 DMG。
脚本的缓存位于 `~/Library/Caches/dcpomatic-libass-v0.2.1`，DMG 和日志写到解压目录下的
`安装包`。完整操作见外层项目的 `docs/Apple-Silicon-本地构建.md`。
