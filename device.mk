#
# Copyright (C) 2025 The Android Open Source Project
# Copyright (C) 2025 SebaUbuntu's TWRP device tree generator
#
# SPDX-License-Identifier: Apache-2.0
#

LOCAL_PATH := device/samsung/m35x

# Dynamic partitions
PRODUCT_USE_DYNAMIC_PARTITIONS := true
PRODUCT_SOONG_NAMESPACES += device/samsung/m35x

# fastbootd
PRODUCT_PACKAGES += \
    android.hardware.fastboot@1.0-impl-mock \
    fastbootd

# Crypto / Keymint dependencies
PRODUCT_PACKAGES += \
    android.hardware.keymaster@4.0 \
    android.hardware.keymaster@4.1 \
    libhardware_legacy \
    libjsoncpp \
    libkeymaster4_1support \
    libkeymaster4support \
    m35x_decrypt \
    gk_verify \
    crash_dump