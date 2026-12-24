#!/usr/bin/env bash
# AERA Recovery build options for the Samsung Galaxy M35 5G (SM-M356B, m35x).

FDEVICE="m35x"

aera_get_target_device() {
  local chkdev
  chkdev=$(echo "$BASH_SOURCE" | grep -w "$FDEVICE")
  if [ -n "$chkdev" ]; then
    AERA_BUILD_DEVICE="$FDEVICE"
  else
    chkdev=$(set | grep BASH_ARGV | grep -w "$FDEVICE")
    [ -n "$chkdev" ] && AERA_BUILD_DEVICE="$FDEVICE"
  fi
}

if [ -z "${1:-}" ] && [ -z "${AERA_BUILD_DEVICE:-}" ]; then
  aera_get_target_device
fi

if [ "${1:-}" = "$FDEVICE" ] || [ "${AERA_BUILD_DEVICE:-}" = "$FDEVICE" ]; then
  export LC_ALL="C"
  export ALLOW_MISSING_DEPENDENCIES=true
  export AERA_BUILD_DEVICE="m35x"
  export AERA_PRODUCT_PREFIX="AERA"
  export AERA_BUILD_TYPE="Beta"
  export AERA_BUILD_STATUS="Unofficial"
  export AERA_VANILLA_BUILD=1
  export AERA_MAINTAINER="Abhishek Babu"
  export OF_MAINTAINER="Abhishek Babu"
  export AERA_TARGET_DEVICES="m35x"
  export AERA_AB_DEVICE=0
  export AERA_VIRTUAL_AB_DEVICE=0
  export AERA_SKIP_DECRYPTED_ADOPTED_STORAGE=1
  export AERA_RECOVERY_INSTALL_PARTITION="/dev/block/by-name/recovery"
  export AERA_RECOVERY_SYSTEM_PARTITION="/dev/block/mapper/system"
  export AERA_RECOVERY_VENDOR_PARTITION="/dev/block/mapper/vendor"
  export AERA_SCREEN_H=2340
  export AERA_STATUS_H=122
  export AERA_STATUS_INDENT_LEFT=80
  export AERA_STATUS_INDENT_RIGHT=80
  export AERA_HIDE_NOTCH=1
  export AERA_USE_GREEN_LED=0
  export AERA_PASSWORD_BACKUP_PARTITION="/cache"
  export AERA_FLASHLIGHT_ENABLE=1
  export AERA_FL_PATH1="/tmp/torch"
  export OF_FL_PATH1="/tmp/torch"
  export AERA_QUICK_BACKUP_LIST="/boot;/dtbo;"
  export AERA_USE_BASH_SHELL=1
  export AERA_ASH_IS_BASH=1
  export AERA_USE_TAR_BINARY=1
  export AERA_USE_XZ_UTILS=1
  export AERA_USE_SED_BINARY=1
  export AERA_USE_LZ4_BINARY=1
  export AERA_USE_ZSTD_BINARY=1
  export AERA_USE_GREP_BINARY=1
  export AERA_USE_BUSYBOX_BINARY=1
  export AERA_ENABLE_LPTOOLS=1
  export AERA_USE_DMSETUP=1
  export AERA_ENABLE_ROOT_MANAGER=1
  # Fit comfortably inside m35x's 96 MiB recovery partition.
  export AERA_DELETE_AROMAFM=1
  export AERA_DELETE_MAGISK_ADDON=1
  unset AERA_MAINTAINER_PATCH_VERSION
fi
