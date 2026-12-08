# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) 2026 The tlsr8258-outlet-firmware authors.
"""
build.py -- build the firmware without CMake.

    python build.py                  everything: the four libraries, then the firmware
    python build.py libzb            one library alone (libzb, libdrv, libsoftfp, sdk)
    python build.py --clean          remove build/python first
    python build.py -j 8             parallel compile jobs (default: CPU count)

Output goes to build/python/: each library as build/python/<name>/<archive>,
the firmware as build/python/firmware/firmware.{elf,map,bin,hex}.

This does what the CMake build does, with the same compiler options
(cmake/compile_flags.txt), the same include directories and the same linker
script, so the two produce the same firmware.bin. Each library submodule
describes its own sources and include directories in its build.py
(external/<name>/), as its CMakeLists.txt does for CMake; the SDK sources in
external/SDK are described by the lists there (sdk_library() below).
"""
import argparse
import importlib.util
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
COMMON = 'external/tc32-common'
if not (ROOT / COMMON / 'tools' / 'tc32build.py').exists():
    raise SystemExit('external/ is empty: run `git submodule update --init`.')
sys.path.insert(0, str(ROOT / COMMON / 'tools'))
import fwenv      # noqa: E402
import tc32build  # noqa: E402

OUT = Path('build/python')
DEPS = {'tc32-common': COMMON, 'libdrv': 'external/libdrv'}


def describe(name, checkout, *args):
    """The build description from external/<checkout>/build.py."""
    path = ROOT / 'external' / checkout / 'build.py'
    spec = importlib.util.spec_from_file_location('build_' + name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.library('external/' + checkout, DEPS, *args)


def sdk_library():
    """libsdk.a: the SDK units in external/SDK/sources.txt, with the include
    directories and per-unit options listed next to it, and the SDK functions
    the firmware replaces weakened."""
    base = 'external/SDK'

    def listed(name):
        return [tc32build.join(base, line) for line in tc32build.read_list(ROOT / base / name)]
    includes = listed('include_dirs.txt')
    return dict(name='sdk', archive='libsdk.a',
                sources=listed('sources.txt'),
                includes=includes,
                public_includes=includes,
                unit_flags={u: ['-fno-section-anchors'] for u in listed('no_section_anchors.txt')},
                weaken='src/sdk_overrides/overridden_symbols.txt')


LIBRARIES = {
    'sdk': sdk_library(),
    'libzb': describe('libzb', 'libzb'),
    'libdrv': describe('libdrv', 'libdrv'),
    'libsoftfp': describe('libsoftfp', 'libsoftfp'),
}
FIRMWARE = dict(sources=['src/app/*.c', 'src/sdk_overrides/*.c'],
                includes=(['src/include'] + LIBRARIES['libzb']['public_includes']
                          + LIBRARIES['libdrv']['public_includes'] + [COMMON + '/include']
                          + LIBRARIES['sdk']['public_includes']))


def build_firmware(flags, jobs):
    """Build the libraries, compile and link the firmware, run the post-link
    step. Returns the post-link step's exit status."""
    archives = {n: tc32build.build_library(ROOT, LIBRARIES[n], OUT, flags, jobs)
                for n in ('sdk', 'libzb', 'libdrv', 'libsoftfp')}
    units = tc32build.sources(ROOT, FIRMWARE['sources'])
    base = OUT / 'firmware'
    objs, rebuilt = tc32build.compile_all(ROOT, units, base / 'obj', FIRMWARE['includes'], flags,
                                          jobs=jobs)
    print('%-10s %3d units, %3d compiled' % ('firmware', len(units), rebuilt), flush=True)
    elf = base / 'firmware.elf'
    cmd = [fwenv.tool('ld'), '--gc-sections', '--emit-relocs', '-T', 'linker/firmware.ld',
           '-Map=' + (base / 'firmware.map').as_posix(), '-o', elf.as_posix()]
    cmd += [o.as_posix() for o in objs]
    cmd += ['--whole-archive', archives['sdk'].as_posix(), '--no-whole-archive']
    cmd += ['--start-group'] + [archives[n].as_posix() for n in ('libzb', 'libdrv', 'libsoftfp')]
    cmd += ['--end-group']
    rsp = base / 'link.rsp'
    (ROOT / rsp).write_text('\n'.join('"%s"' % c for c in cmd[1:]) + '\n')
    fwenv.run([cmd[0], '@' + rsp.as_posix()], cwd=ROOT)
    return subprocess.call([sys.executable, str(ROOT / 'tools/postlink.py'),
                            '--toolchain-dir=' + fwenv.ENV['TC32_TOOLCHAIN_DIR'],
                            '--runtime-dir=' + fwenv.ENV['TC32_RUNTIME_DIR'],
                            '--elf', str(ROOT / elf), '--expect', str(ROOT / 'firmware.sha256')],
                           cwd=ROOT)


def main():
    ap = argparse.ArgumentParser(description=__doc__.strip().splitlines()[0])
    ap.add_argument('target', nargs='?', default='firmware', choices=['firmware'] + sorted(LIBRARIES))
    ap.add_argument('--clean', action='store_true')
    ap.add_argument('-j', '--jobs', type=int, default=os.cpu_count() or 4)
    a = ap.parse_args()
    fwenv.init(ROOT)
    fwenv.check_compiler()
    if a.clean and (ROOT / OUT).exists():
        shutil.rmtree(ROOT / OUT)
    flags = tc32build.compile_flags(ROOT / 'cmake/compile_flags.txt')
    if a.target == 'firmware':
        return build_firmware(flags, a.jobs)
    tc32build.build_library(ROOT, LIBRARIES[a.target], OUT, flags, a.jobs)
    return 0


if __name__ == '__main__':
    sys.exit(main())
