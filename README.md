# Recovery Device Tree for Samsung Galaxy M35 5G (`SM-M356B` / `m35x`)

Multi-recovery device tree for the **Samsung Galaxy M35 5G** (`m35x`, Exynos 1380 / `s5e8835`) supporting Android 16 (OrangeFox, TWRP Classic, YARP, AERA) and legacy Android 12.1 (TWRP).

## Device Specifications

| Field | Value |
| --- | --- |
| **Device** | Samsung Galaxy M35 5G (`SM-M356B`) |
| **Codename** | `m35x` |
| **SoC** | Samsung Exynos 1380 (`s5e8835`) |
| **Display** | 1080×2340 (`portrait_hdpi`) |
| **Recovery Partition** | Dedicated `recovery` (`100663296` bytes / 96 MiB) |
| **Partition Layout** | Non-A/B (`AB_OTA_UPDATER := false`), Dynamic Partitions (`super`), `metadata` |
| **Encryption** | FBE v2 + `wrappedkey_v0` (TEEGRIS + KeyMint V2 + Keystore2 + Weaver `hermesd`) |

## Branches

| Branch | Recovery | Base / Manifest | UI | Status |
| --- | --- | --- | --- | --- |
| [`fox_16.0`](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x/tree/fox_16.0) | **OrangeFox 16** | `OrangeFox/Manifest` (`fox_16.0`, Android 16 / Lineage 23.2) | OrangeFox | **Verified working** (boot, zero red errors, full User 0 decrypt; flashlight fix in latest build) |
| [`twrp-16.0`](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x/tree/twrp-16.0) | **TWRP 16 (Classic UI)** | `TWRP-Test/platform_manifest_twrp_aosp` (`twrp-16.0`, recovery pinned to `0315dbb5` pre-YARP) | Classic XML | Testing (CI build running) |
| [`yarp-16.0`](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x/tree/yarp-16.0) | **YARP 16** | `TWRP-Test/platform_manifest_twrp_aosp` (`twrp-16.0`, LVGL `gui2`) | LVGL (`gui2`) | Testing (`keystore2.rc` `critical window=0` fix applied) |
| [`aera-16.0`](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x/tree/aera-16.0) | **AERA Recovery 16** | `AERA-Recovery/android_manifest` (`aera-16.0`) | LVGL (`AERA`) | Testing (`Weaver1.cpp` + 96 MiB config applied) |
| [`android-12.1`](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x/tree/android-12.1) | **TWRP 12.1** | `minimal-manifest-twrp/platform_manifest_twrp_aosp` (`twrp-12.1`) | Classic XML | Legacy fallback |

> **Note:** Official `minimal-manifest-twrp` stops at `twrp-14.1`. The `twrp-16.0` branch pins `bootable/recovery` to commit [`0315dbb5`](https://github.com/TWRP-Test/android_bootable_recovery/commit/0315dbb53c47a0532546b7056f6af71b4dc0ddab) (last classic TWRP 16 UI before `gui2`/YARP), while `yarp-16.0` tracks the newer LVGL `gui2` fork (**Yet Another Recovery Project**).

## Working Features (Verified on `fox_16.0`)

- Display, Touch, ADB, MTP, Fastbootd
- `/data` FBE v2 + `wrappedkey_v0` metadata decryption (TEEGRIS + KeyMint V2 + Keystore2)
- Lockscreen Pattern / PIN / Password unlock via Samsung Weaver (`hermesd` / `android.hardware.weaver@1.0`)
- Verified User 0 (`/data/user/0` + `/data/media/0`) and Secure Folder (User 150) key verification
- Dynamic OS version & security patch detection from installed ROM
- Zero harmless red boot errors (`AB_OTA_UPDATER := false`, `TW_EXCLUDE_APEX := true`)
- Flashlight support via `/tmp/torch` symlink to `/sys/class/camera/flash/rear_flash` (`fox_16.0` / `aera-16.0`)

## Flashing Instructions

1. Download the release **`.tar`** artifact (`ofox.tar`, `twrp.tar`, `yarp.tar`, or `aera.tar`) and verify against `SHA256SUMS`.
2. Reboot the phone into **Download Mode**.
3. Open **Odin**, load the `.tar` file into the **`AP`** slot, and **uncheck Auto-Reboot**.
4. Flash, then hold **Power + Volume Down** until the screen turns black and immediately switch to **Power + Volume Up** to boot straight into recovery.

> **Important:** Do **not** flash `OrangeFox*.zip` or `AERA*.zip` with Odin — always use the `.tar` archive. After formatting `/data`, let Android complete its first boot before writing files into `/data/media/0` so User 0 CE encryption policy can be applied properly.

## Build Instructions

All Android 16 branches build automatically via GitHub Actions (`.github/workflows/main.yml`) on `workflow_dispatch` or changes to `version.mk`.

### OrangeFox 16 (`fox_16.0`)

```bash
repo init --depth=1 --no-repo-verify -u https://gitlab.com/OrangeFox/Manifest.git -b fox_16.0
repo sync -c --no-clone-bundle --no-tags --force-sync -j$(nproc --all)
git clone https://github.com/TheBizarreAbhishek/android_device_samsung_m35x.git -b fox_16.0 device/samsung/m35x
# Note: apply the Weaver1.cpp patch from .github/workflows/main.yml before building
export ALLOW_MISSING_DEPENDENCIES=true
source device/samsung/m35x/vendorsetup.sh m35x
source build/envsetup.sh
lunch twrp_m35x-bp2a-eng
mka adbd recoveryimage
```

### TWRP 16 Classic (`twrp-16.0`) & YARP 16 (`yarp-16.0`)

```bash
repo init --depth=1 --no-repo-verify -u https://github.com/TWRP-Test/platform_manifest_twrp_aosp.git -b twrp-16.0
repo sync -c --no-clone-bundle --no-tags --force-sync -j$(nproc --all)
# For twrp-16.0 (Classic UI), pin bootable/recovery to 0315dbb53c47a0532546b7056f6af71b4dc0ddab and remove external/lvgl.
# For both branches, remove `critical window=0` from bootable/recovery/etc/init/keystore2.rc (prevents Download Mode reboot).
git clone https://github.com/TheBizarreAbhishek/android_device_samsung_m35x.git -b twrp-16.0 device/samsung/m35x
export ALLOW_MISSING_DEPENDENCIES=true
source build/envsetup.sh
lunch twrp_m35x-bp2a-eng
mka adbd recoveryimage
```

### AERA Recovery 16 (`aera-16.0`)

```bash
repo init --depth=1 --no-repo-verify -u https://github.com/AERA-Recovery/android_manifest.git -b aera-16.0
repo sync -c --no-clone-bundle --no-tags --force-sync -j$(nproc --all)
git clone https://github.com/TheBizarreAbhishek/android_device_samsung_m35x.git -b aera-16.0 device/samsung/m35x
# Note: apply the Weaver1.cpp patch from .github/workflows/main.yml before building
export ALLOW_MISSING_DEPENDENCIES=true
source device/samsung/m35x/vendorsetup.sh m35x
source build/envsetup.sh
lunch twrp_m35x-bp2a-eng
mka adbd recoveryimage
```

### TWRP 12.1 Legacy (`android-12.1`)

```bash
repo init --depth=1 -u https://github.com/minimal-manifest-twrp/platform_manifest_twrp_aosp.git -b twrp-12.1
repo sync -j$(nproc --all) --force-sync
git clone https://github.com/TheBizarreAbhishek/android_device_samsung_m35x.git -b android-12.1 device/samsung/m35x
export ALLOW_MISSING_DEPENDENCIES=true
source build/envsetup.sh
lunch twrp_m35x-eng
mka recoveryimage
```

## Key Android 16 Fixes (`m35x`)

- **Isolated vendor linker namespaces:** `ld.config.m35x.txt` copied over `/linkerconfig/ld.config.txt`, `vndk-v33/` keeps `libbinder.so` and excludes duplicate LL-NDK libraries (`libbinder_ndk.so`, `liblog.so`, `libvndksupport.so`, `libcgrouprc.so`).
- **KeyMint & GateKeeper:** `vendor.keymint-default` launched with `/system/bin/env -i` so it respects `/linkerconfig/ld.config.txt`; `android.hidl.manager@1.2::IServiceManager/default` declared in `system/etc/vintf/manifest.xml`.
- **Samsung Weaver (`hermesd`):** `system/vold/Weaver1.cpp` checks `AServiceManager_isDeclared()` before waiting on AIDL `IWeaver` and falls back to HIDL `weaver@1.0` via `tryGetService()`.
- **No spurious Download Mode reboot:** `critical window=0` stripped from `etc/init/keystore2.rc` on `twrp-16.0` and `yarp-16.0`.
- **Clean Format Data & boot:** Removed `TW_PREPARE_DATA_MEDIA_EARLY := true`, set `AB_OTA_UPDATER := false` and `TW_EXCLUDE_APEX := true`.
- **Flashlight bridge:** `OF_FL_PATH1` / `AERA_FL_PATH1` pointed at `/tmp/torch` with symlinked `brightness` → `/sys/class/camera/flash/rear_flash` and `max_brightness = 1`.

## Credits

- **[SavedByLight](https://github.com/SavedByLight/android_device_samsung_m35x):** Base TWRP device tree for `m35x`
- **[OrangeFox](https://gitlab.com/OrangeFox/Manifest), [TWRP-Test / YARP](https://github.com/TWRP-Test), [AERA Recovery](https://github.com/AERA-Recovery), [TeamWin](https://github.com/minimal-manifest-twrp):** Recovery sources and manifests
- **[TheBizarreAbhishek (Abhishek Babu)](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x):** Android 16 bring-up, FBE v2 + `wrappedkey_v0` + KeyMint V2 + Weaver decryption fixes, flashlight bridge, multi-recovery workflows, and maintenance

## License

```text
#
# Copyright (C) 2025-2026 The Android Open Source Project
# Copyright (C) 2025 SebaUbuntu's TWRP device tree generator
#
# SPDX-License-Identifier: Apache-2.0
#
```
