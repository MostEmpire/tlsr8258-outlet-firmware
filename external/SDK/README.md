# external/SDK — Telink Zigbee SDK sources

The parts of Telink's Zigbee SDK
([telink-semi/telink_zigbee_sdk](https://github.com/telink-semi/telink_zigbee_sdk),
commit `0517062`, 2022-01-13, directory `tl_zigbee_sdk/`) that this firmware
uses, in the SDK's own directory layout: the 44 sources it compiles (42
`.c`, 2 `.S`) and the headers they and `src/sdk_overrides/` read. They are
built into `libsdk.a` as part of the firmware build.

This is not a general-purpose library. It holds the program's startup code,
`main()` and interrupt handler, the SDK configuration headers set for this
outlet, and the OS layer, ZCL and BDB code that libzb and the application
call into; the firmware also replaces 33 of its functions
(`src/sdk_overrides/`). It is therefore kept in the firmware repository
rather than as a library of its own.

The code is Telink's, under the Apache License 2.0 (see below). Telink's file
headers, licence notices and formatting are kept as they are.

## Build files

```
CMakeLists.txt          builds libsdk.a; added by the top-level CMakeLists.txt
sources.txt             the units compiled, relative to this directory
include_dirs.txt        SDK include directories, in search order
no_section_anchors.txt  units compiled with -fno-section-anchors
LICENSE.txt             the SDK's licence (Apache 2.0)
```

Lines starting with `#` in the `.txt` lists are comments. The list of SDK
functions the firmware replaces, whose definitions are weakened in
`libsdk.a`, is `src/sdk_overrides/overridden_symbols.txt`.

## Modified files

22 files differ from commit `0517062`. Each carries a "Modified for this
firmware (2026)" notice, as section 4(b) of the licence requires. To see a
change in full, compare the file with Telink's repository at commit
`0517062` (directory `tl_zigbee_sdk/`), ignoring the line padding at the
top of `.c` files (see below).

Configuration:

- `apps/sampleLight/app_cfg.h` — watchdog enabled (`MODULE_WATCHDOG_ENABLE` 1).
- `apps/sampleLight/stack_cfg.h` — default channel 26 (SDK 20); up to 16 ZCL
  clusters (SDK 11), 16 reporting entries (SDK 4), 16 APS group entries
  (SDK 8) and 60 scene entries (SDK 8), the size `zcl_scene.h` and the
  firmware's scene code use.
- `apps/sampleLight/version_cfg.h` — app build 0, stack release 3.6 build 7,
  image type 0x0c; `FILE_VERSION` is therefore 0x10003607.
- `zigbee/common/includes/zb_config.h` — one network scan attempt (SDK 2), no
  rejoin retries (`ZDO_REJOIN_TIMES` 0, SDK 5).
- `zigbee/zcl/general/zcl_scene.h` — 60 scene entries (SDK 8), scene names of
  up to 8 bytes (SDK 16), 32-byte extension field sets (SDK 20).
- `zigbee/zcl/zll_commissioning/zcl_zll_commissioning.c` — touchlink LQI
  threshold 0x80 (SDK 0xa0), commissioning TX power +3.23 dBm (SDK 0 dBm).
- `zigbee/common/zb_config.c` — neighbour-table LQI threshold 0x3F (SDK 0x45);
  see also below.

Code and declarations:

- `platform/boot/8258/cstartup_8258.S` — the boot header carries the
  half-word 0x025d at offset 6, which the SDK leaves zero.
- `proj/drivers/drv_gpio.c` — the GPIO interrupt handler list head sits in
  its own `.bss` section and is also exported as `gpioIrqHandlerQ_list`, for
  the firmware's replacement GPIO interrupt handlers.
- `proj/drivers/drv_flash.c` — `flash_write()` and `flash_erase()` ignore a
  range that reaches past the end of the flash, which a 512 KB part would
  otherwise fold back onto address 0.
- `proj/drivers/drv_nv.c` — a new item is admitted only if it fits the
  sector from its 4-byte aligned start to its end (the SDK checked the
  unaligned end of the previous item, which let an item end up to 3 bytes
  past the sector: on this outlet, at 0x80000, which is flash address 0);
  `nv_write_item()` refuses an item that would cross the sector end; the
  previous copy of an item is invalidated only after the new one was
  written successfully.
- `proj/drivers/drv_nv.h` — on 512 KB flash, NV module ids above
  `NV_MODULE_KEYPAIR` (the firmware's own modules) start at 0x74000.
- `zigbee/aps/aps_group.c` — `aps_group_entry_num` sits in its own `.bss`
  section and is also exported as a global symbol, for the firmware's
  replacement of `aps_group_entry_num_get()`.
- `zigbee/bdb/bdb.c`:
  - commissioning tick (`BDB_COMMISSION_TIME_INTV`) 1 s instead of 5 s;
    simple-descriptor and identify-query response timeouts 500 ms instead of
    5000 ms;
  - `bdb_task()` and `bdb_commissioningInfoSave()` are global (the firmware
    posts them itself); the latter copies the MAC extended address into the
    NIB before saving the network information;
  - finding and binding runs whether or not the node is on a network;
  - `bdb_binding()` sends no ZDO bind requests: it passes the matched
    destination and the source endpoint to the application's
    find-and-bind success callback (a second argument the SDK's callback type
    does not have);
  - when no identify-query response arrives, a fifth application callback
    (after `bdbFindBindSuccessCb` in `bdb_appCb_t`) is called with the
    endpoint;
  - finding and binding as target ends with status 11 (FINDORBIND_DONE)
    instead of SUCCESS;
  - commissioning status values from PARENT_LOST upwards are two higher than
    in `bdb.h` (13, 14, 15);
  - when starting network steering leaves BDB idle, NO_NETWORK is reported to
    the commissioning callback.
- `zigbee/common/zb_config.c` — `g_mPool` has its own 4-byte aligned `.bss`
  section and its buffer array is also exported as `zb_bufPool`; a
  compile-time check holds that layout.
- `zigbee/mac/mac_phy.c` — `rf_edDetect()` is global instead of static.
- `zigbee/zcl/zcl.c` — `zcl_getAttrSize()` sizes an array as the ZCL
  encodes it (element type, 2-byte count, elements); Configure Reporting's
  counting pass skips no reportable-change field for a discrete type;
  `zcl_cmdHandler()` marks every reporting entry with whether the command
  was addressed to this device rather than to a group or a broadcast;
  Configure Reporting saves the reporting table to NV only when a record
  changed an entry's configuration, and restarts a changed entry's report
  deadlines so its new intervals apply at once; `zcl_sendDfltRsp()` asks
  for no APS acknowledgement.
- `zigbee/zcl/zcl.h` — `reportCfgInfo_t` has the firmware's 40-byte layout:
  a millisecond countdown in front instead of the two interval counters,
  `used` moved up, and three bytes for the firmware's reporting state
  (see `src/include/zcl_reporting_tab.h`).
- `zigbee/zcl/general/zcl_group.c` — `zcl_group_cmdHandler()` is global; a
  command the Groups cluster does not handle goes to the cluster's
  application callback, if there is one, and is answered with SUCCESS.
- `zigbee/zcl/general/zcl_scene.c` — `zcl_scene_cmdHandler()` is global.
- `zigbee/zcl/measument_sensing/zcl_electrical_measurement.c` —
  `zcl_electricalMeasure_cmdHandler()` is static.
- `zigbee/zcl/smart_energy/zcl_metering.h` — the command functions are
  declared returning `status_t`, as `zcl_metering.c` defines them.
- `zigbee/zcl/zll_commissioning/zcl_zllTouchLinkDiscovery.c` —
  `reset2FactoryFlag` is cleared when the touchlink reset-to-factory-new
  request is sent, so each setting of the flag sends one request.

## Padding at the top of each `.c` file

On the `factory-original` branch, every `.c` file here starts with 22 lines of
padding (25 in `zcl_zll_commissioning.c`): a comment, then blank lines, with
Telink's file starting on the next line. The SDK reports errors with
`__LINE__`, and those line numbers end up in the firmware's error codes; the
padding makes them the same as in the outlet's factory firmware. On that
branch, keep the padding, and keep every line of a `.c` file where it is:
replace a removed line with a blank one.

## Building

Built by the firmware build; on its own, `cmake --build build/cmake --target
sdk` or `python build.py sdk` from the repository root.

## Licence

Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK").
Licensed under the Apache License, Version 2.0; see `LICENSE.txt` and the
notice at the top of each file. The modifications listed above and the build
files in this directory are distributed under the same licence.
