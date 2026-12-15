# Betaflight — FPV Sky Rings Edition

This repository is a transparent, auditable fork of **[betaflight/betaflight](https://github.com/betaflight/betaflight)** (currently based on **`2026.12.2`**) with the **Sky Rings 3D AR FPV Racing OSD Engine** embedded cleanly behind the `ENABLE_OSD_SKY_RINGS` build flag.

* **Zero changes to flight-critical control loops:** PID, gyro, DShot/mixer, ESC telemetry, RX, and failsafe code are 100% untouched upstream Betaflight.
* **Self-contained game engine:** All Sky Rings C code lives inside [`src/main/osd/sky_rings/`](src/main/osd/sky_rings/).
* **Fully opt-out:** Building with `EXTRA_FLAGS="-DENABLE_OSD_SKY_RINGS=0"` compiles out every hook to vanilla Betaflight.

---

## Auditing the Diff Against Upstream Betaflight

You can also view the complete diff directly on GitHub: [Compare `2026.12.2...sky-rings`](https://github.com/bgraham11/betaflight-skyrings/compare/2026.12.2...sky-rings).

Anyone can verify every single line changed outside `src/main/osd/sky_rings/` in one command:

```bash
git diff 2026.12.2..HEAD -- ':!src/main/osd/sky_rings' ':!.github/workflows/sky-rings*' ':!SKY_RINGS.md' ':!sky_rings_targets.json'
```

### Upstream Files Touched (All Guarded by `#if ENABLE_OSD_SKY_RINGS`)

| File | Purpose |
| :--- | :--- |
| `src/main/target/common_post.h` | Defines `ENABLE_OSD_SKY_RINGS` (defaults to `1` when `USE_OSD && USE_GPS`, else `0`). |
| `src/main/pg/pg_ids.h` | Reserves `PG_OSD_SKY_RINGS_CONFIG` (`650`) for EEPROM course persistence across battery swaps. |
| `mk/source.mk` | Registers `src/main/osd/sky_rings/*.c` in `COMMON_SRC` and `SIZE_OPTIMISED_SRC` (`-Os`). |
| `src/main/osd/osd.c` | Initializes Sky Rings, steps state, draws 3D gates onto the 53x20 HD OSD canvas at `OSD_STATE_COMMIT`, and displays `COURSE TIME` in post-flight OSD stats. |
| `src/main/osd/osd_elements.c` | Keeps Home Arrow & Home Distance active using Sky Rings' `[H]` launchpad origin. |
| `src/main/msp/msp.c` | Dispatches custom MSP commands `240..246` (track upload, status, session/lap/trace download, ghost splits) over USB & Bluetooth. |
| `src/main/msp/msp_box.c` | Exposes `BOXUSER1` (AUX5 Reset Attempt) and `BOXUSER2` (AUX6 Toggle Game UI) in Betaflight Modes. |
| `src/main/io/gps.h` / `src/main/io/gps.c` | Exports `GPS_calculateDistanceAndDirectionToHome()` and maintains early disarmed `[H]` home fix lock. |
| `src/main/flight/imu.c` | Resets `gpsHeadingInitialized` while disarmed so GPS Course-Over-Ground yaw re-aligns cleanly on each pack/takeoff. |

---

## Building From Source

```bash
# 1. Hydrate board configs and required submodules
make configs
git submodule update --init lib/modules/dronecan/libcanard lib/modules/mavlink

# 2. Install ARM GNU Toolchain 13.3.Rel1 (first time only)
make arm_sdk_install

# 3. Verify Betaflight sanity checks
make checks

# 4. Build for your flight controller (example: SpeedyBee F405 V3)
make -j$(nproc) SPEEDYBEEF405V3 EXTRA_FLAGS="-DUSE_GPS -DUSE_GPS_RESCUE -DUSE_OSD_HD -DENABLE_OSD_SKY_RINGS=1"
```

The compiled `.hex` is written to `obj/betaflight_2026.12.2_<MCU>_<TARGET>.hex`.

To build a vanilla Betaflight binary without Sky Rings for A/B comparison:

```bash
make -j$(nproc) SPEEDYBEEF405V3 EXTRA_FLAGS="-DENABLE_OSD_SKY_RINGS=0"
```

---

## Supported Pre-Built FC Targets

Pre-built `.hex` files with `SHA256SUMS.txt` are published in **GitHub Releases** via [`.github/workflows/sky-rings-release.yml`](.github/workflows/sky-rings-release.yml) for every board listed in [`sky_rings_targets.json`](sky_rings_targets.json).

---

## License

Licensed under the **GNU General Public License v3.0 (GPL-3.0)** in compliance with upstream Betaflight. See [`LICENSE`](LICENSE).
