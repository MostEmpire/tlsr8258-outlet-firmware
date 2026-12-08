# build — prebuilt firmware images

Build output goes below this folder (`build/cmake/`, `build/python/`) and is
not committed. The files here are:

| File | Size | SHA-256 | What it is |
|---|---|---|---|
| `firmware.bin` | 187,384 bytes | `009eb3c5e602f47c57e17ab4af7d6e93cf73acdd6b16c687a99ac3b35436a2b5` | this branch built from source; CMake and `build.py` both produce it, and `firmware.sha256` checks it |
| `firmware.hex` | — | — | the same image as Intel HEX |
| `factory_original.bin` | 187,748 bytes | `8f001de6306f19f623d489b1c330cccd35a77b6e86d8aa0c7ff3731ba1ca5f12` | the outlet's original factory firmware, read out of a device's flash (0x00000–0x2DD63) |

`SHA256SUMS` lists both images; check them with `sha256sum -c SHA256SUMS`.

## How the two images relate

`firmware.bin` is the factory firmware rebuilt from the sources in this
repository. It is not byte-identical to `factory_original.bin`:

- the functions and data sit at different addresses (the link is the
  source build's own), so nearly every call, pointer and table differs, and
  the image is 364 bytes shorter;
- 110 functions compile to different instructions from the same logic
  (register allocation, scheduling, block order) — choices of the compiler,
  not differences in what the code does.

Both were flashed on the same outlet and tested side by side: joining and
rejoining, attribute reports, discovery reads of every cluster, on/off
control, a power cut with the relay on, and a 30-minute soak (with
`firmware.bin`). They behaved the same, including the outlet's known
defect: the NV storage overruns its area after enough state changes and the
outlet stops booting after a later power cycle. The `master` branch is where
that gets fixed.

## Flashing

Both images are written at flash address 0 and replace only the firmware.
Do not erase the sector at 0x76000: it holds the outlet's IEEE (MAC)
address and calibration data, and erasing it gives the device a new random
address for good. The NV area (network join, settings) is separate; writing
the image keeps the outlet joined.

## Copyright

`factory_original.bin` is the outlet manufacturer's firmware, included only
for reference and comparison; it is not covered by any licence in this
repository. `firmware.bin` and `firmware.hex` are built from this
repository's sources; see the top-level README for their licences.
