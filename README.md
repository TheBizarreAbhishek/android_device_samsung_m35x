# Android device tree for Samsung Galaxy M35 5G (`SM-M356B` / `m35x`)

## Device Specifications
- **SoC:** Samsung Exynos 1380 (`s5e8835`)
- **Codename:** `m35x` (`SM-M356B`)
- **Partition Layout:** Dynamic Partitions (`super`), `BOARD_USES_METADATA_PARTITION := true`

## Working Features
- Touch, Display, ADB, MTP, Fastbootd
- `/data` FBE v2 + `wrappedkey_v0` Metadata Decryption (TEEGRIS + KeyMint V2 + Keystore2)
- Lockscreen Pattern / PIN / Password unlock via Samsung Weaver (`hermesd` / `android.hardware.weaver@1.0`)
- Dynamic OS version & security patch auto-detection from installed ROM (`system` / `vendor`)

## How to Build
### Sync `twrp-12.1`
```bash
repo init --depth=1 -u https://github.com/minimal-manifest-twrp/platform_manifest_twrp_aosp.git -b twrp-12.1
repo sync -j$(nproc --all) --force-sync
```

### Clone Device Tree
```bash
git clone https://github.com/TheBizarreAbhishek/android_device_samsung_m35x.git -b android-12.1 device/samsung/m35x
```

### Build
```bash
export ALLOW_MISSING_DEPENDENCIES=true
source build/envsetup.sh
lunch twrp_m35x-eng
mka recoveryimage
```

## Credits
- **[SavedByLight](https://github.com/SavedByLight/android_device_samsung_m35x):** Base TWRP device tree for `m35x`
- **[TheBizarreAbhishek (Abhishek Babu)](https://github.com/TheBizarreAbhishek/android_device_samsung_m35x):** FBE v2 + `wrappedkey_v0` + KeyMint V2 + Weaver (`/data` decryption) fixes and maintenance

```
#
# Copyright (C) 2025-2026 The Android Open Source Project
# Copyright (C) 2025 SebaUbuntu's TWRP device tree generator
#
# SPDX-License-Identifier: Apache-2.0
#
```
