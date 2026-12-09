# build — prebuilt firmware images

Build output goes below this folder (`build/cmake/`, `build/python/`) and is
not committed. The files here are:

| File | Size | SHA-256 | What it is |
|---|---|---|---|
| `firmware.bin` | 189,400 bytes | `03a11ca89f59e1de45b893e11972e34f8a415d7104e8449cdde7ce646c0af12d` | this branch built from source, with the factory firmware's defects fixed; CMake and `build.py` both produce it, and `firmware.sha256` checks it |
| `firmware.hex` | — | — | the same image as Intel HEX |
| `factory_original.bin` | 187,748 bytes | `8f001de6306f19f623d489b1c330cccd35a77b6e86d8aa0c7ff3731ba1ca5f12` | the outlet's original factory firmware, read out of a device's flash (0x00000–0x2DD63) |

`SHA256SUMS` lists both images; check them with `sha256sum -c SHA256SUMS`.

## How the two images relate

`firmware.bin` is built from the sources on this branch: the factory
firmware's code with its defects fixed. The most important fix is the NV
overrun: in the factory firmware, saving the application's state (on every
relay switch) eventually writes one byte past the end of the flash, which
wraps to address 0 and overwrites the first instruction; the outlet then no
longer boots after its next power cycle. The other fixes are in the Zigbee
stack, the drivers, the soft-float runtime and the SDK code (see the
libraries' and `external/SDK/README.md`'s notes on behaviour).

`firmware.bin` was tested on an outlet on the bench, powered by the
programmer rather than mains:

- it joins the network and reports at the usual rate, and every cluster
  (Basic, On/Off, Electrical Measurement, Metering) answers discovery reads;
- on/off commands from the coordinator switch it and are reported back;
- 26 relay switches drove the NV state storage through two sector
  changeovers, including the one where the factory firmware writes over
  flash address 0: no record crossed a sector end and the first flash byte
  stayed intact;
- after that, it came back from power cuts and rejoined.

The factory firmware switches the relay off again about a second after an
"on" command when the outlet has no mains voltage (as on the bench): its
undervoltage protection takes the meter's noise for a 0 V supply. This
build treats a reading below 20 V as no measurement, so the relay stays
on; a real undervoltage (below 75 V) or overvoltage still switches it off,
once.

## Flashing

Both images are written at flash address 0 and replace only the firmware.
Do not erase the sector at 0x76000: it holds the outlet's IEEE (MAC)
address and calibration data, and erasing it gives the device a new random
address for good. The NV area (network join, settings) is separate; writing
the image keeps the outlet joined.

An outlet that has run the factory firmware may already have its NV state
storage close to the overrun. `firmware.bin` handles that state: its first
saves move the storage to the other sector before an overrun can happen.

## Copyright

`factory_original.bin` is the outlet manufacturer's firmware, included only
for reference and comparison; it is not covered by any licence in this
repository. `firmware.bin` and `firmware.hex` are built from this
repository's sources; see the top-level README for their licences.
