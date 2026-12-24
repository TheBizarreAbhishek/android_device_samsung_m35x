#!/usr/bin/env bash
# OrangeFox build options for the Samsung Galaxy M35 5G (SM-M356B, m35x).

FDEVICE="m35x"

fox_get_target_device() {
  local chkdev
  chkdev=$(echo "$BASH_SOURCE" | grep -w "$FDEVICE")
  if [ -n "$chkdev" ]; then
    FOX_BUILD_DEVICE="$FDEVICE"
  else
    chkdev=$(set | grep BASH_ARGV | grep -w "$FDEVICE")
    [ -n "$chkdev" ] && FOX_BUILD_DEVICE="$FDEVICE"
  fi
}

if [ -z "${1:-}" ] && [ -z "${FOX_BUILD_DEVICE:-}" ]; then
  fox_get_target_device
fi

if [ "${1:-}" = "$FDEVICE" ] || [ "${FOX_BUILD_DEVICE:-}" = "$FDEVICE" ]; then
  export ALLOW_MISSING_DEPENDENCIES=true
  export FOX_BUILD_DEVICE="m35x"
  export FOX_BUILD_TYPE="Unofficial"
  export FOX_VANILLA_BUILD=1
  export OF_MAINTAINER="Abhishek Babu"
  export OF_MAINTAINER_AVATAR="device/samsung/m35x/maintainer.png"
  export FOX_TARGET_DEVICES="m35x"
  export FOX_AB_DEVICE=0
  export FOX_VIRTUAL_AB_DEVICE=0
  unset OF_SKIP_FBE_DECRYPTION
  export OF_SKIP_DECRYPTED_ADOPTED_STORAGE=1
  export FOX_USE_TWRP_RECOVERY_IMAGE_BUILDER=1
  export FOX_RECOVERY_INSTALL_PARTITION="/dev/block/by-name/recovery"
  export FOX_RECOVERY_SYSTEM_PARTITION="/dev/block/mapper/system"
  export FOX_RECOVERY_VENDOR_PARTITION="/dev/block/mapper/vendor"
  export OF_SCREEN_H=2340
  export OF_STATUS_H=122
  export OF_STATUS_INDENT_LEFT=80
  export OF_STATUS_INDENT_RIGHT=80
  export OF_HIDE_NOTCH=1
  export OF_USE_GREEN_LED=0
  export OF_PASSWORD_BACKUP_PARTITION="/cache"
  export OF_FLASHLIGHT_ENABLE=1
  export OF_FL_PATH1="/tmp/torch"
  export OF_QUICK_BACKUP_LIST="/boot;/dtbo;"
  export FOX_USE_BASH_SHELL=1
  export FOX_ASH_IS_BASH=1
  export FOX_USE_TAR_BINARY=1
  export FOX_USE_XZ_UTILS=1
  export FOX_USE_SED_BINARY=1
  export OF_ENABLE_LPTOOLS=1
fi
