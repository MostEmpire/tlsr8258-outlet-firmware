# Firmware for chinese smart outlet based on TLSR8258

I found a cheap Chinese Zigbee smart Outlet on Aliexpress and bought a few pieces. Unfortunately, after several days of use (roughly 3 days),
after a power-cycle, they got bricked one after another. I realized it is a firmware problem, so I dumped the firmware and this is the full reconstruction of the firmware file.

This repository contains two branches. First one (`factory-original`) contains source code that produces functionally equivalent build of the firmware, and the other contains a patched version. You can build the patched version. or flash it directly onto the chip to have an operational device.
If a forced linker placement would be used, the binary output would be 76.5% Byte-identical to what was originally dumped from the chip, which is
close enough.

Source for the Zigbee smart-outlet firmware (Telink TLSR825x, TC32 core),
buildable with CMake or with a single Python script. Both builds produce the
same `firmware.bin`; its SHA-256 is in `firmware.sha256`.

## Branches

- **`factory-original`** — the factory firmware's behaviour, unpatched,
  defects included. Both builds produce the same `firmware.bin` (187,384
  bytes, SHA-256 in `firmware.sha256`, which the build checks). It behaves
  like the factory firmware in the hardware tests but is not byte-identical
  to it; `build/` holds both images and explains the difference. Each
  library submodule is pinned to its `exact-1.0` tag.
- **`master`** — the maintained version, with the factory firmware's
  defects fixed: the NV overrun that overwrites flash byte 0 and bricks the
  outlet after a power cycle, the scene table the SDK declared smaller than
  the firmware uses it, and the defects found in the Zigbee stack (frame
  counters, frame length checks, buffer overruns and leaks, CSMA-CA, network
  formation), the drivers and the soft-float runtime. `firmware.sha256` and
  `build/firmware.bin` are this branch's build.

The Telink SDK sources in `external/SDK/` are Telink's commit `0517062`
with the changes listed in `external/SDK/README.md`.

## Layout

```
├── CMakeLists.txt           the firmware: compiles src/, links everything
├── build.py                 the same build without CMake
├── environment.example.txt  template for environment.txt (machine-specific paths)
├── firmware.sha256          expected SHA-256 of firmware.bin
├── COPYING.LESSER, COPYING  the licence of this repository's own sources (LGPL 3)
├── linker/firmware.ld       memory layout: every section at a fixed address
├── cmake/compile_flags.txt  compiler options for every unit
├── tools/postlink.py        post-link step (CRC, .bin/.hex)
├── src/                     the firmware program
│   ├── app/                 the outlet application (relay, metering, buttons, ZCL, ...)
│   ├── sdk_overrides/       replacements for SDK functions (see below)
│   └── include/             headers of app/ and sdk_overrides/
├── external/                the SDK sources and the libraries (git submodules)
│   ├── SDK/                 Telink Zigbee SDK sources (in this repository) -> libsdk.a
│   ├── libzb/               Zigbee stack: MAC, NWK, APS, ZDO, security   -> libzb.a
│   ├── libdrv/              TLSR8258 chip drivers                        -> libdrv.a
│   ├── libsoftfp/           soft-float runtime, TC32 integer helpers     -> libsoftfp.a
│   └── tc32-common/         base headers and the build kit (CMake, Python)
└── build/                   prebuilt images (build/README.md); build output goes below it
```

`external/SDK/` is part of this repository: Telink's SDK sources with the
firmware's changes, which only this firmware uses (see its README). Each
other library is its own repository and also builds on its own (see its
README). Inside the firmware, the firmware's build settings apply: this
repository's `cmake/compile_flags.txt`, and `external/tc32-common` and
`external/libdrv` for every library that needs them, so the libraries'
own `deps/` submodules are not used.

## Pre-build step 1/2 - Getting the source

```
git clone --recurse-submodules <url of this repository>
```

or, after a plain clone, `git submodule update --init` (add `--recursive`
only if you also want to build the libraries on their own from inside
`external/`). The submodules are referred to by relative URLs, so the
libraries must sit next to this repository under the same owner.

## Pre-build step 2/2 - Environment prerequisites

- Telink TC32 toolchain, **GCC 4.5.1-tc32** (part of Telink's IDE for the
  TLSR8 series). A different compiler builds working code but not this
  image, so the build stops on a version mismatch.
- Python 3.8 or newer. It is needed by the CMake build as well: the post-link
  step and the tool launcher are Python.
- For the CMake build: CMake 3.20 or newer and Ninja (or Make).

Copy `environment.example.txt` to `environment.txt` and set the paths for
your machine. An environment variable with the same name overrides the file
(for CMake, so does `-DNAME=VALUE`).

## Building

CMake:

```
cmake -G Ninja -S . -B build/cmake
cmake --build build/cmake
```

Python:

```
python build.py              # -> build/python/firmware/firmware.bin
python build.py --clean      # from scratch
python build.py libzb        # one library: libzb, libdrv, libsoftfp or sdk
```

Both print the image's size, CRC and SHA-256, and compare the SHA-256 with
`firmware.sha256`. The outputs are `firmware.elf`, `.map`, `.bin` (flash at
offset 0) and `.hex`.

Keep build directories outside `external/` and `src/`: the CMake files
collect sources by globbing their own folders.

## How the pieces link

- **Compiler options** are the same for every unit: `cmake/compile_flags.txt`.
  Four SDK units also get `-fno-section-anchors`
  (`external/SDK/no_section_anchors.txt`).
- **`src/sdk_overrides/`** holds the firmware's own versions of 33 SDK
  functions (`src/sdk_overrides/overridden_symbols.txt`). The SDK library is
  built with those definitions weakened, so the firmware's take their place.
  The overrides live in `src/` because they are linked as the firmware's
  objects and use the application's headers.
- **Link order:** firmware objects, the whole of `libsdk.a`, then libzb,
  libdrv and libsoftfp searched as a group (they call one another).
- **`linker/firmware.ld`** names every input section of the factory layout,
  by `archive:member` for the libraries and by path under `src/` for the
  firmware's objects, and keeps every RAM object at its factory offset;
  patterns after each list collect any other code, data and variables. The
  RAM code's size is computed, and the link fails rather than let RAM
  objects overlap or leave less than 2 KB of stack. The comment at the top
  of the file explains why the RAM offsets are kept.
- **Post-link** (`tools/postlink.py`): drops leftover undefined symbol rows,
  writes the CRC word at the end of the image (`~crc32` of everything before
  it), and writes `.bin` and `.hex`.

## Licences

The Telink SDK sources in `external/SDK/` are under the Apache License 2.0
(`external/SDK/LICENSE.txt`). Each library states its own licence (Apache
2.0 for libzb, libdrv and tc32-common; LGPL 2.1 or later with a linking exception, plus BSD
notices, for libsoftfp).

This repository's own sources (`src/`, `linker/`, `tools/`, `build.py`,
`CMakeLists.txt` and `cmake/`) are free software under the GNU Lesser
General Public License, version 3 or (at your option) any later version:
see `COPYING.LESSER`, which supplements the GNU General Public License in
`COPYING`. Each file says so in its header. The files in
`src/sdk_overrides/` are versions of Telink Zigbee SDK functions; the parts
taken from the SDK are also available under the Apache License 2.0.

`build/factory_original.bin` is the outlet manufacturer's firmware and is
not covered by these licences (see `build/README.md`).
