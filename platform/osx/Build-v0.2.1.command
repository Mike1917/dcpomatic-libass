#!/bin/bash
set -euo pipefail

bundle=$(cd "$(dirname "$0")" && pwd -P)
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
    echo '请在 Apple Silicon Mac 上运行。'
    exit 1
fi
if ! xcode-select -p >/dev/null 2>&1; then
    echo '请先完成 Apple 命令行工具安装，然后重新打开这个文件。'
    xcode-select --install
    exit 0
fi

workspace="$HOME/Library/Caches/dcpomatic-libass-v0.2.1"
if [[ "$workspace" =~ [[:space:]] ]]; then
    echo '构建缓存目录的路径须不含空格。'
    exit 1
fi
mkdir -p "$workspace"
tar -xf "$bundle/source.tar.gz" -C "$workspace"
cp "$bundle/libass-0.17.5.tar.xz" "$workspace/libass-0.17.5.tar.xz"
exec bash "$workspace/source/platform/osx/bootstrap_arm64.sh" "$workspace" "$bundle/安装包"
