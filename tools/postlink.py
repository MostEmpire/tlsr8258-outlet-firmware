# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) 2026 The tlsr8258-outlet-firmware authors.
"""
postlink.py -- turn the linked firmware.elf into the flashable image.

    python tools/postlink.py --elf build/.../firmware.elf [--expect firmware.sha256]
        [--toolchain-dir=DIR] [--runtime-dir=DIR]

Writes firmware.bin and firmware.hex next to the ELF:

  1. Drops undefined symbol-table rows. This old ld keeps the rows of symbols
     referenced only from sections --gc-sections discarded; nothing live uses
     them, and the ELF reads cleaner without them.
  2. Fills in the image checksum. The linker reserves a zero word at
     _custom_stored_, the end of the image; it becomes ~crc32 of every byte
     before it. The word is patched in the ELF too, so the ELF, the .bin and
     the .hex all carry the same bytes.
  3. Writes the .hex from the .bin and reads it back.

With --expect, compares the SHA-256 of firmware.bin with the first word of
that file and fails on a mismatch.
"""
import argparse
import os
import hashlib
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'external' / 'tc32-common' / 'tools'))
import fwenv  # noqa: E402


def symbols(elf):
    table = {}
    for line in fwenv.run([fwenv.tool('nm'), elf]).splitlines():
        parts = line.split()
        if len(parts) == 3:
            table[parts[2]] = int(parts[0], 16)
    return table


def section(elf_bytes, wanted):
    """(file offset, address, size) of a section in an ELF32 little-endian file."""
    shoff, = struct.unpack_from('<I', elf_bytes, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', elf_bytes, 0x2e)
    def header(i):
        return struct.unpack_from('<IIIIII', elf_bytes, shoff + i * shentsize)
    strtab = header(shstrndx)[4]
    for i in range(shnum):
        name, _type, _flags, addr, offset, size = header(i)
        end = elf_bytes.index(b'\0', strtab + name)
        if elf_bytes[strtab + name:end].decode() == wanted:
            return offset, addr, size
    raise SystemExit('no %s section' % wanted)


def main():
    ap = argparse.ArgumentParser(description=__doc__.strip().splitlines()[0])
    ap.add_argument('--elf', required=True, type=Path)
    ap.add_argument('--expect', type=Path)
    ap.add_argument('--toolchain-dir', help='TC32_TOOLCHAIN_DIR (default: environment.txt)')
    ap.add_argument('--runtime-dir', help='TC32_RUNTIME_DIR (default: environment.txt)')
    a = ap.parse_args()
    if a.toolchain_dir:
        os.environ['TC32_TOOLCHAIN_DIR'] = a.toolchain_dir
    if a.runtime_dir:
        os.environ['TC32_RUNTIME_DIR'] = a.runtime_dir
    fwenv.init(ROOT)
    elf = a.elf.resolve()
    out = elf.parent
    objcopy = fwenv.tool('objcopy')

    undefined = fwenv.run([fwenv.tool('nm'), '-u', elf]).split()
    undefined = [u for u in undefined if u != 'U']
    if undefined:
        cleaned = elf.with_suffix('.cleaned.elf')
        fwenv.run([objcopy] + ['--strip-symbol=' + n for n in undefined] + [elf, cleaned])
        cleaned.replace(elf)

    syms = symbols(elf)
    raw = out / 'firmware.unchecked.bin'
    fwenv.run([objcopy, '-O', 'binary', elf, raw])
    image = bytearray(raw.read_bytes())
    raw.unlink()
    crc_at = syms['_custom_stored_']
    if not len(image) == syms['_bin_size_'] == crc_at + 4:
        raise SystemExit('image size %d does not end at the checksum word' % len(image))
    if struct.unpack_from('<I', image, 0x18)[0] != len(image):
        raise SystemExit('image header size word does not match the image')
    crc = (~zlib.crc32(bytes(image[:crc_at]))) & 0xffffffff
    struct.pack_into('<I', image, crc_at, crc)

    elf_bytes = bytearray(elf.read_bytes())
    offset, addr, size = section(elf_bytes, '.crc')
    if size != 4 or addr != crc_at:
        raise SystemExit('.crc section is not the checksum word')
    struct.pack_into('<I', elf_bytes, offset, crc)
    elf.write_bytes(elf_bytes)

    binary = out / 'firmware.bin'
    fwenv.run([objcopy, '-O', 'binary', elf, binary])
    if binary.read_bytes() != image:
        raise SystemExit('firmware.bin differs from the checksummed image')
    hexfile = out / 'firmware.hex'
    fwenv.run([objcopy, '-I', 'binary', '-O', 'ihex', binary, hexfile])
    back = out / 'firmware.hex.bin'
    fwenv.run([objcopy, '-I', 'ihex', '-O', 'binary', hexfile, back])
    same = back.read_bytes() == image
    back.unlink()
    if not same:
        raise SystemExit('firmware.hex does not read back as firmware.bin')

    digest = hashlib.sha256(image).hexdigest()
    print('firmware.bin: %d bytes, CRC 0x%08x, SHA-256 %s' % (len(image), crc, digest))
    if a.expect:
        want = a.expect.read_text().split()[0].lower()
        if digest != want:
            print('MISMATCH: expected SHA-256 %s (%s)' % (want, a.expect))
            return 1
        print('matches %s' % a.expect.name)
    return 0


if __name__ == '__main__':
    sys.exit(main())
