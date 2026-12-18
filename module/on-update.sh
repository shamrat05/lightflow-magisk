#!/system/bin/sh
set -eu
d=${0%/*}
case "${1:-}" in ''|*[!0-9]*)exit 2;;esac
[ "$1" -ge 1 ] && [ "$1" -le 31 ] ||exit 2
[ "$(getprop ro.product.model):$(getprop ro.build.version.sdk)" = RMX3741:35 ]||exit 1
[ ! -e "$d/disable" ] && [ ! -e "$d/remove" ] && [ ! -e /data/adb/lightflow/frame-watch.off ] ||exit 0
# Preserve missing components and owner overrides via the existing checked helper.
{
 bit=1
 for pkg in com.instagram.android com.instagram.barcelona com.facebook.orca com.facebook.lite com.lemon.lvoverseas; do
  if [ $((bit & $1)) -ne 0 ];then
   awk -v p="$pkg/" 'index($1,p)==1' "$d/analytics-original.conf" "$d/capcut-original.conf"
  fi
  bit=$((bit*2))
 done
} | CLASSPATH="$d/analytics.jar" timeout -k 1 12 app_process /system/bin Components apply
