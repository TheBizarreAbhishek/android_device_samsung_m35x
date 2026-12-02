#!/system/bin/sh
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#	  http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

COUNT=0
while [ ! -e "/dev/block/mapper/vendor" ] && [ "$COUNT" -lt 15 ]; do
  sleep 1
  COUNT=$((COUNT + 1))
done

if [ ! -e "/dev/block/mapper/vendor" ]; then
  setprop "crypto.ready" "1"
  exit 0
fi

mkdir -p "/tmp/system"
if [ -e "/dev/block/mapper/system" ] && mount -o ro "/dev/block/mapper/system" "/tmp/system"; then
  SYS_REL=$(grep -m1 '^ro.build.version.release=' /tmp/system/system/build.prop 2>/dev/null | cut -d= -f2)
  SYS_PATCH=$(grep -m1 '^ro.build.version.security_patch=' /tmp/system/system/build.prop 2>/dev/null | cut -d= -f2)
  [ -n "$SYS_REL" ] && /system/bin/resetprop ro.build.version.release "$SYS_REL"
  [ -n "$SYS_PATCH" ] && /system/bin/resetprop ro.build.version.security_patch "$SYS_PATCH"
  umount "/tmp/system"
fi
rmdir "/tmp/system" 2>/dev/null

mkdir -p "/tmp/vendor";
if mount -o ro "/dev/block/mapper/vendor" "/tmp/vendor"; then
  VND_PATCH=$(grep -m1 '^ro.vendor.build.security_patch=' /tmp/vendor/build.prop 2>/dev/null | cut -d= -f2)
  [ -n "$VND_PATCH" ] && /system/bin/resetprop ro.vendor.build.security_patch "$VND_PATCH"

  mkdir -m 755 "/vendor/tee";
  mkdir -m 755 "/vendor/tee/driver";

  # Crypto Manager Driver
  cp -p "/tmp/vendor/tee/driver/00000000-0000-0000-0000-53626f786476" \
    "/vendor/tee/driver/00000000-0000-0000-0000-53626f786476";
  # ICCC Driver
  cp -p "/tmp/vendor/tee/driver/00000000-0000-0000-0000-494363447256" \
    "/vendor/tee/driver/00000000-0000-0000-0000-494363447256";
  # KeyMint TA
  cp -p "/tmp/vendor/tee/00000000-0000-0000-0000-4b45594d5354" \
    "/vendor/tee/00000000-0000-0000-0000-4b45594d5354";
  # TZ_ICCC TA
  cp -p "/tmp/vendor/tee/00000000-0000-0000-0000-0053545354ab" \
    "/vendor/tee/00000000-0000-0000-0000-0053545354ab";
  # Gatekeeper TA
  cp -p "/tmp/vendor/tee/00000000-0000-0000-0000-474154454b45" \
    "/vendor/tee/00000000-0000-0000-0000-474154454b45";
  # HWVault TA (Weaver / hermesd)
  cp -p "/tmp/vendor/tee/00000000-0000-0000-0000-487641557457" \
    "/vendor/tee/00000000-0000-0000-0000-487641557457";

  umount "/tmp/vendor";
fi

rm -r "/tmp/vendor";

# Ensure stock /vendor is not hiding ramdisk /vendor/lib64 & /vendor/tee
umount -l /vendor 2>/dev/null

setprop "crypto.ready" "1";

exit 0;