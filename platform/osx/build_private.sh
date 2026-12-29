#!/bin/bash
set -euo pipefail

if [[ $# -lt 3 || $# -gt 4 ]]; then
    echo "Usage: bash platform/osx/build_private.sh CDIST_WORK ENVIRONMENT_ROOT ARCH/DEPLOYMENT [LIBASS_TARBALL]" >&2
    exit 2
fi
if [[ $(uname -s) != Darwin ]]; then
    echo 'Run this script on macOS with the Xcode Command Line Tools.' >&2
    exit 1
fi

source_dir=$(cd "$(dirname "$0")/../.." && pwd -P)
work=$(cd "$1" && pwd -P)
environment=$(cd "$2" && pwd -P)
target=$3
arch=${target%/*}
deployment=${target#*/}
if [[ "$arch" != "$(uname -m)" || ! "$target" =~ ^(arm64|x86_64)/[0-9]+\.[0-9]+$ ]]; then
    echo "Expected a native target such as $(uname -m)/11.0." >&2
    exit 2
fi
prefix=$environment/$target
if [[ "$source_dir$work$prefix" =~ [[:space:]] ]]; then
    echo 'Use paths without whitespace for the checkout and dependency directories.' >&2
    exit 2
fi
for tool in "$prefix/bin/wx-config" "$work/bin/ffprobe" "$work/src/openssl/apps/openssl" \
    "$work/src/libdcp/build/tools/dcpverify" "$work/src/libdcp/build/tools/dcpkdm"; do
    if [[ ! -x "$tool" ]]; then
        echo "Missing native build dependency: $tool" >&2
        exit 1
    fi
done

export PATH="$prefix/bin:$work/bin:$PATH"
export MACOSX_DEPLOYMENT_TARGET=$deployment
export PKG_CONFIG_LIBDIR="$work/lib/pkgconfig:$prefix/lib/pkgconfig"
export PKG_CONFIG_PATH=
export CC=clang CXX=clang++
sdk=$(xcrun --sdk macosx --show-sdk-path)
export CFLAGS="-arch $arch -isysroot $sdk"
export CXXFLAGS="$CFLAGS -I$work/include -I$prefix/include"
export LDFLAGS="$CFLAGS -L$work/lib -L$prefix/lib -Wl,-headerpad_max_install_names"
export LINKFLAGS="$LDFLAGS"

libass_version=0.17.5
if [[ $(pkg-config --modversion libass 2>/dev/null || true) != "$libass_version" || \
      $(pkg-config --variable=libdir libass 2>/dev/null || true) != "$prefix/lib" || \
      ! -f "$prefix/lib/libass.dylib" ]]; then
    scratch=$(mktemp -d "${TMPDIR:-/tmp}/dcpomatic-libass.XXXXXX")
    trap 'rm -rf "$scratch"' EXIT
    tarball=${4:-$scratch/libass.tar.xz}
    if [[ $# == 3 ]]; then
        curl --fail --location --output "$tarball" \
            "https://github.com/libass/libass/releases/download/$libass_version/libass-$libass_version.tar.xz"
    fi
    printf '%s  %s\n' 2dca25c0e0c837ddf00b52011b3f82cac1e4ddd3ad018227806b0c2288864acc "$tarball" | shasum -a 256 -c -
    tar -xf "$tarball" -C "$scratch"
    (
        cd "$scratch/libass-$libass_version"
        ./configure --prefix="$prefix" --enable-shared --disable-static --enable-fontconfig --disable-coretext
        make -j "$(sysctl -n hw.logicalcpu)"
        make install
    )
fi
lipo "$prefix/lib/libass.dylib" -verify_arch "$arch"
if [[ $(pkg-config --modversion libass) != "$libass_version" || $(pkg-config --variable=libdir libass) != "$prefix/lib" ]]; then
    echo "pkg-config must resolve libass $libass_version from $prefix/lib." >&2
    exit 1
fi

cd "$source_dir"
build_dir=$source_dir/build/macos-$arch
if [[ ${DCPOMATIC_PRIVATE_PHASE:-} != package ]]; then
    python3 waf configure --out="$build_dir" --prefix="$work" --wx-config="$prefix/bin/wx-config" --c++17 --disable-tests
    python3 waf build
fi
if [[ ${DCPOMATIC_PRIVATE_PHASE:-} == build ]]; then
    exit 0
fi
DCPOMATIC_PRIVATE_BUILD="$build_dir" bash platform/osx/make_dmg.sh \
    -e "$environment" -r "$work" -a "$target" \
    -b "${DCPOMATIC_PRIVATE_APPS:-main kdm server batch player playlist combiner editor verifier}"
