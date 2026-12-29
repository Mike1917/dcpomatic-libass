"""Finish an architecture-specific private app staged by make_dmg.sh."""

import json
import plistlib
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def run(*args):
    subprocess.run(args, check=True)


def output(*args):
    return subprocess.check_output(args, text=True).splitlines()


def runtime_paths(binary):
    commands = output('otool', '-l', binary)
    return [commands[index + 2].strip().removeprefix('path ').rsplit(' (offset ', 1)[0]
            for index, line in enumerate(commands[:-2]) if line.strip() == 'cmd LC_RPATH']


def relocate(app, arch, library_roots):
    frameworks = app / 'Contents/Frameworks'
    pending = list((app / 'Contents/MacOS').iterdir())
    for name in frameworks.glob('*.dylib'):
        if name.is_symlink():
            target = Path(name.readlink()).name
            if not (frameworks / target).is_file():
                raise ValueError(f'Broken library alias: {name} -> {target}')
            name.unlink()
            name.symlink_to(target)
        else:
            pending.append(name)

    binaries = []
    while pending:
        binary = pending.pop()
        run('lipo', binary, '-verify_arch', arch)
        dependencies = [line.strip().split(' (', 1)[0] for line in output('otool', '-L', binary)[1:]]
        changes = []
        bundle_rpath = '@executable_path/../Frameworks'
        paths = runtime_paths(binary)
        if binary.parent == frameworks:
            # otool -L lists a dylib's own install name before its dependencies.
            dependencies = dependencies[1:]
            changes.extend(('-id', binary.name))
        elif bundle_rpath not in paths:
            changes.extend(('-add_rpath', bundle_rpath))
        for path in paths:
            if path != bundle_rpath:
                changes.extend(('-delete_rpath', path))
        for dependency in dependencies:
            if dependency.startswith(('/usr/lib/', '/System/Library/')):
                continue
            name = Path(dependency).name
            if not name.endswith('.dylib'):
                raise ValueError(f'Unsupported dependency in {binary}: {dependency}')
            destination = frameworks / name
            if not destination.is_file():
                candidates = [root / name for root in library_roots]
                original = Path(dependency)
                if original.parent in library_roots:
                    candidates.insert(0, original)
                source = next((candidate for candidate in candidates if candidate.is_file()), None)
                if source is None:
                    raise ValueError(f'Missing dependency in {binary}: {dependency}')
                shutil.copy2(source, destination)
                pending.append(destination)
            relative = f'@rpath/{name}'
            if dependency != relative:
                changes.extend(('-change', dependency, relative))
        if changes:
            run('install_name_tool', *changes, binary)
        binaries.append(binary)

    if not any(binary.name.startswith('libass.') for binary in binaries):
        raise ValueError(f'No libass dylib in {app}')
    return binaries


def package(app, arch, library_roots, metadata):
    version = json.loads(metadata.read_text(encoding='utf-8'))['privateVersion']
    plist = app / 'Contents/Info.plist'
    info = plistlib.loads(plist.read_bytes())
    if not (app / 'Contents/MacOS' / info['CFBundleExecutable']).is_file():
        raise ValueError(f'Missing bundle executable in {app}')
    info['CFBundleIdentifier'] = info['CFBundleIdentifier'].replace('com.dcpomatic', 'com.dcpomatic.libass')
    info['CFBundleDisplayName'] = app.stem
    info['CFBundleShortVersionString'] = version
    info['CFBundleVersion'] = version
    plist.write_bytes(plistlib.dumps(info))
    shutil.copy2(metadata, app / 'Contents/Resources')

    binaries = relocate(app, arch, library_roots)
    for binary in binaries:
        run('codesign', '--force', '--sign', '-', binary)
    run('codesign', '--force', '--sign', '-', app)
    run('codesign', '--verify', '--deep', '--strict', app)
    cli = app / 'Contents/MacOS/dcpomatic2_cli'
    if cli.is_file():
        run(cli.resolve(), '--version')
        help_text = '\n'.join(output(cli.resolve(), '--help'))
        if '--ass-track' not in help_text or '--ass-fonts' not in help_text:
            raise ValueError('Encoding CLI is missing the private libass options')

    dmg = app.parent / f'{app.stem} v{version} macOS-{arch}.dmg'
    with tempfile.TemporaryDirectory(prefix='dcpomatic-dmg-') as temporary:
        staging = Path(temporary)
        run('ditto', app, staging / app.name)
        (staging / 'Applications').symlink_to('/Applications')
        run('hdiutil', 'create', '-ov', '-format', 'UDZO', '-volname', f'DCP-o-matic Libass {version}', '-srcfolder', staging, dmg)
    run('hdiutil', 'verify', dmg)


if __name__ == '__main__':
    app_path, architecture, root_lib, environment_lib, build_info = sys.argv[1:]
    package(Path(app_path), architecture, [Path(root_lib), Path(environment_lib)], Path(build_info))
