#!/bin/bash
set -euo pipefail

workspace=$1
output=$2
source_dir=$(cd "$(dirname "$0")/../.." && pwd -P)
environment=$workspace/osx-environment
cdist=$workspace/cdist
prefix=$environment/arm64/11.0
jobs=$(sysctl -n hw.logicalcpu)
mkdir -p "$output"
exec > >(tee -a "$output/build.log") 2>&1

function checkout() {
    local destination=$1 project=$2 revision=$3
    if [[ ! -d "$destination/.git" ]]; then
        git init --quiet "$destination"
    fi
    if [[ $(git -C "$destination" rev-parse HEAD 2>/dev/null || true) != "$revision" ]]; then
        git -C "$destination" fetch --depth=1 "https://git.carlh.net/git/$project.git" "$revision"
        git -C "$destination" checkout --detach "$revision"
    fi
}

function download() {
    local url=$1 destination=$2 checksum=$3
    if [[ ! -f "$destination" ]]; then
        curl --fail --location --retry 3 --output "$destination.partial" "$url"
        mv "$destination.partial" "$destination"
    fi
    printf '%s  %s\n' "$checksum" "$destination" | shasum -a 256 -c -
}

cmake_archive=$workspace/cmake-3.31.8-macos-universal.tar.gz
cmake_bin=$workspace/cmake-3.31.8-macos-universal/CMake.app/Contents/bin
if [[ ! -x "$cmake_bin/cmake" ]]; then
    download "https://github.com/Kitware/CMake/releases/download/v3.31.8/${cmake_archive##*/}" \
        "$cmake_archive" d1449f969c54d5c00886d5b643340d493dfb3c81cb39ee29b35453395c11ebf7
    tar -xf "$cmake_archive" -C "$workspace"
fi
mkdir -p "$workspace/bin"
# Several dependencies ship older Waf launchers that use /usr/bin/env python.
cat > "$workspace/bin/python-launcher" <<'EOF'
#!/bin/sh
exec /usr/bin/python3 "$@"
EOF
chmod +x "$workspace/bin/python-launcher"
mv -f "$workspace/bin/python-launcher" "$workspace/bin/python"
export PATH="$workspace/bin:$cmake_bin:/usr/bin:/bin:/usr/sbin:/sbin"
python --version

sdk=$(xcrun --sdk macosx --show-sdk-path)
sdk_version=$(xcrun --sdk macosx --show-sdk-version)
mkdir -p "$workspace/SDK"
ln -sfn "$sdk" "$workspace/SDK/MacOSX$sdk_version.sdk"

if [[ ! -f "$workspace/environment-ready" ]]; then
    checkout "$environment" osx-environment 44d99aa81179aac84ac307d05de55a42098c568d
    (
        cd "$environment"
        cat > config.sh <<EOF
export CBS_CURL=curl
export CBS_PARALLEL=-j$jobs
export CBS_MACOSX_SDK_VERSION=$sdk_version
export CBS_MACOSX_SDK_PREFIX=$workspace/SDK
export CBS_CMAKE=cmake
export CBS_BUILD_ARCH=aarch64
export CBS_VARIANTS=arm64
EOF
        if [[ -f Archives/SHA256SUMS ]]; then
            (cd Archives && shasum -a 256 -c SHA256SUMS)
        else
            bash download_all
        fi
        download https://github.com/fribidi/fribidi/releases/download/v1.0.16/fribidi-1.0.16.tar.xz \
            "$environment/Archives/fribidi-1.0.16.tar.xz" 1b1cde5b235d40479e91be2f0e88a309e3214c8ab470ec8a2744d82a5a9ea05c
        cat > Scripts/fribidi.sh <<'EOF'
set -e
tar -xf "$CBS_ARCHIVES/fribidi-1.0.16.tar.xz"
cd fribidi-1.0.16
CC="$CBS_CC" CFLAGS="$CBS_OSX_FLAGS" LDFLAGS="$CBS_OSX_FLAGS -Wl,-headerpad_max_install_names" \
    ./configure --prefix="$CBS_ROOT" --enable-shared --disable-static --disable-docs
make $CBS_PARALLEL
make install
EOF
        sed -i '' 's/harfbuzz pango/harfbuzz fribidi pango/' rebuild_all
        bash rebuild_all
    )
    test -x "$prefix/bin/wx-config"
    test -f "$prefix/lib/pkgconfig/fribidi.pc"
    touch "$workspace/environment-ready"
fi

if [[ ${DCPOMATIC_BOOTSTRAP_PHASE:-} == environment ]]; then
    exit 0
fi

export PATH="$prefix/bin:$PATH"
if [[ ! -f "$workspace/dependencies-ready" ]]; then
    checkout "$cdist" cdist c6ebce576c3abfb192a0521588d5740b18ad4ad4
    work=${DCPOMATIC_DEPENDENCY_ROOT:-}
    if [[ -z "$work" ]]; then
        work=$(mktemp -d "$workspace/deps.XXXXXX")
    fi
    cat > "$workspace/cdist.conf" <<EOF
git_prefix https://git.carlh.net/git
osx_environment_prefix $environment
osx_sdk_prefix $workspace/SDK
osx_sdk $sdk_version
osx_arm_deployment 11.0
osx_keychain_file unused
osx_keychain_password unused
apple_id unused
apple_password unused
parallel $jobs
EOF
    # The pinned cdist CLI only forwards --dependencies-only for its local target.
    # Set that option on the native target at its single build entry point.
    python3 - "$cdist/cdist" --config "$workspace/cdist.conf" -p dcpomatic \
        -c 752926355ddc5ee2f3661d3a1169aaf5ce63a3e3 -t osx-arm -w "$work" -k -e PATH build <<'PY'
import sys
from pathlib import Path

sys.argv = sys.argv[1:]
launcher = Path(sys.argv[0])
source = launcher.read_text(encoding='utf-8')
entry = "            target.build(args.project, args.checkout, get_command_line_options(args), purpose='build')"
if source.count(entry) != 1:
    raise RuntimeError('Unexpected build entry point in the pinned cdist script')
prepare = """            target.dependencies_only = True
            target.append_with_space('LINKFLAGS', '-Wl,-headerpad_max_install_names')
            target.append_with_space('LDFLAGS', '-Wl,-headerpad_max_install_names')
"""
source = source.replace(entry, prepare + entry)
exec(compile(source, str(launcher), 'exec'), {'__name__': '__main__', '__file__': str(launcher)})
PY
    test -x "$work/bin/ffprobe"
    test -x "$work/src/libdcp/build/tools/dcpverify"
    echo "$work" > "$workspace/dependencies-ready"
fi

if [[ ${DCPOMATIC_BOOTSTRAP_PHASE:-} == dependencies ]]; then
    exit 0
fi

# Supply pinned shared libpng for the bundled verification helper.
if [[ ${DCPOMATIC_PRIVATE_PHASE:-} != build && ! -f "$prefix/lib/libpng16.16.dylib" ]]; then
    png_archive=$workspace/libpng-1.6.50.tar.xz
    if [[ ! -f "$png_archive" ]]; then
        png_archive=$environment/Archives/libpng-1.6.50.tar.xz
    fi
    printf '%s  %s\n' 4df396518620a7aa3651443e87d1b2862e4e88cad135a8b93423e01706232307 "$png_archive" | shasum -a 256 -c -
    png_build=$(mktemp -d "$workspace/png.XXXXXX")
    tar -xf "$png_archive" -C "$png_build"
    (
        cd "$png_build/libpng-1.6.50"
        export MACOSX_DEPLOYMENT_TARGET=11.0
        export CFLAGS="-arch arm64 -isysroot $sdk"
        export CPPFLAGS="-I$prefix/include"
        export LDFLAGS="$CFLAGS -L$prefix/lib -Wl,-headerpad_max_install_names"
        ./configure --prefix="$png_build/install" --enable-shared --disable-static
        make -j "$jobs"
        make install
    )
    cp -P "$png_build/install/lib/"*.dylib "$prefix/lib/"
fi


work=$(cat "$workspace/dependencies-ready")
cd "$source_dir"
DCPOMATIC_PRIVATE_APPS='main batch verifier' bash platform/osx/build_private.sh \
    "$work" "$environment" arm64/11.0 "$workspace/libass-0.17.5.tar.xz"
if [[ ${DCPOMATIC_PRIVATE_PHASE:-} == build ]]; then
    exit 0
fi
cp build/macos-arm64/platform/osx/*.dmg "$output"
(cd "$output" && shasum -a 256 ./*.dmg > SHA256SUMS.txt)
echo "DMG 输出目录 $output"
if [[ -z "${CI:-}" ]]; then
    open "$output"
fi
