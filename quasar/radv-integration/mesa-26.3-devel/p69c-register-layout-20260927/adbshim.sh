#!/system/bin/sh
# Lets quasar/scripts/test-{p6,abi}-device.sh run ON the phone: they call
#   "$adb" -s "$serial" shell "<cmd>"
# and this runs <cmd> locally instead of through a host adb.
shift 3
exec sh -c "$*"
