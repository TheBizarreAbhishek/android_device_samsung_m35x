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
rmdir "/tmp/system" 2>/dev/null || true

# Stage TAs into /tmp/tee first so a read-only stock /vendor mount from
# recovery cannot make mkdir/cp into /vendor/tee fail with EROFS/EBUSY.
rm -rf "/tmp/tee"
mkdir -p "/tmp/tee/driver" "/tmp/vendor"
if mount -o ro "/dev/block/mapper/vendor" "/tmp/vendor"; then
  VND_PATCH=$(grep -m1 '^ro.vendor.build.security_patch=' /tmp/vendor/build.prop 2>/dev/null | cut -d= -f2)
  [ -n "$VND_PATCH" ] && /system/bin/resetprop ro.vendor.build.security_patch "$VND_PATCH"

  for ta in \
    "driver/00000000-0000-0000-0000-53626f786476" \
    "driver/00000000-0000-0000-0000-494363447256" \
    "00000000-0000-0000-0000-4b45594d5354" \
    "00000000-0000-0000-0000-0053545354ab" \
    "00000000-0000-0000-0000-474154454b45" \
    "00000000-0000-0000-0000-487641557457"; do
    if [ -f "/tmp/vendor/tee/$ta" ]; then
      cp -p "/tmp/vendor/tee/$ta" "/tmp/tee/$ta"
    fi
  done

  umount "/tmp/vendor"
fi
rmdir "/tmp/vendor" 2>/dev/null || rm -rf "/tmp/vendor"

# Ensure stock /vendor is not hiding ramdisk /vendor/lib64 & /vendor/tee
umount -l /vendor 2>/dev/null || true

# Copy staged TAs into ramdisk /vendor/tee (retry briefly if /vendor was mounted read-only)
mkdir -p "/vendor/tee/driver" 2>/dev/null || { umount -l /vendor 2>/dev/null || true; sleep 0.2; mkdir -p "/vendor/tee/driver"; }
chmod 755 "/vendor/tee" "/vendor/tee/driver" 2>/dev/null || true
cp -pf /tmp/tee/driver/* "/vendor/tee/driver/" 2>/dev/null || true
for f in /tmp/tee/00000000-*; do
  [ -f "$f" ] && cp -pf "$f" "/vendor/tee/" 2>/dev/null || true
done
rm -rf "/tmp/tee"

# Fail-safe: verify KeyMint TA is actually present in ramdisk /vendor/tee before starting TEE
if [ ! -f "/vendor/tee/00000000-0000-0000-0000-4b45594d5354" ]; then
  echo "extract_ta: WARNING: /vendor/tee KeyMint TA missing!" > /dev/kmsg
fi

setprop "crypto.ready" "1"

exit 0
