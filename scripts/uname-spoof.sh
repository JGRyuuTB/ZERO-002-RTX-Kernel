#!/system/bin/sh
# Usage (root): sh uname-spoof.sh [list | off | <n|name> | custom <rel> | version <str>]
N=/proc/uname_spoof
[ -e "$N" ] || { echo "Kernel without uname spoof"; exit 1; }
case "$1" in
  ""|list) cat "$N";;
  *) echo "$*" > "$N" && echo "uname -r: $(uname -r)";;
esac
