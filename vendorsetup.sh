#
# OrangeFox build environment variables for Samsung Galaxy M35 5G (m35x)
#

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

if [ -z "$1" ] && [ -z "$FOX_BUILD_DEVICE" ]; then
  fox_get_target_device
fi

if [ "$1" = "$FDEVICE" ] || [ "$FOX_BUILD_DEVICE" = "$FDEVICE" ]; then
  export ALLOW_MISSING_DEPENDENCIES=true
  export FOX_BUILD_DEVICE="m35x"
  export OF_MAINTAINER="Abhishek Babu"
  export FOX_AB_DEVICE=0
  export FOX_VIRTUAL_AB_DEVICE=0
  export FOX_USE_TWRP_RECOVERY_IMAGE_BUILDER=1
fi
