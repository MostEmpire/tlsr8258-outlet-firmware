# Known issues

Defects and questionable behaviour found by code review of the firmware and its SDK sources, to fix
on the `master` branch.

**None of these is fixed on `factory-original`, on purpose.** That branch
keeps the factory firmware's behaviour, defects included, and its build
is checked against a fixed reference image, so fixing any item changes it. After a fix, the firmware needs a hardware test on the
outlet.

Each item is also described in a comment at the code it concerns. "Telink"
means the behaviour matches Telink's own library or SDK code, so the outlet's
factory firmware has it too.

Status of every item: **found by code review, not yet confirmed by a test.**
Severity is a first estimate: **high** (security, memory corruption, hangs),
**medium** (wrong protocol behaviour), **low** (cosmetic, unreachable,
misleading names).
The other libraries' issues are in their own repositories: `libsoftfp`
(SF-*), `libzb` (ZB-*) and `libdrv` (DRV-*). SDK paths are under
`external/SDK/`.

---

## SDK modifications (external/SDK)

### SDK-1 Stale identify timer in `bdb_findBindIdentifyTimeout` — medium
`zigbee/bdb/bdb.c`. Telink's SDK clears `g_bdbCtx.identifyTimer` before
returning −1 when the Identify Time attribute cannot be read; the modified
code returns without clearing it, leaving a stale timer handle.

### SDK-2 Factory reset keeps ZCL state — medium
`proj/drivers/drv_nv.c`, `nv_resetToFactoryNew` resets only NV modules 0–2;
ZCL (scenes, reporting), OTA, APP and KEYPAIR survive a factory reset.
Decide whether that is intended.

### SDK-3 Array attributes sized like strings — low
`zigbee/zcl/zcl.c`, `zcl_getAttrSize` sizes `ZCL_DATA_TYPE_ARRAY` as one length
byte plus data, not the Zigbee array encoding (element type + 2-byte count).

### SDK-4 Boolean/enum attributes use reportable-change checks — low
`zigbee/zcl/zcl.c`, `zcl_analogDataType` treats boolean, bitmap and enum types as analog, so
reporting compares them against a reportable change. The comment in
`src/sdk_overrides/zcl_reporting.c` (around line 523) says reportable change
has no meaning for a boolean, which no longer matches.

---

## Firmware sources (src/)

### FW-1 Stale comment on the unicast flag — low
`src/include/zcl_reporting_tab.h` says the unicast flag is set for
`mode >= 2`; `zcl.c` sets it for `mode != 1` (mode 0 counts as unicast).
