#!/system/bin/sh
set -eu
# Magisk can use a relative script path. /proc/PID/exe is always absolute.
script=$(readlink -f "$0") || exit 1
d=${script%/*}
stage=lock
if [ "${1:-}" = boot ]; then
 trap 'rc=$?; if [ "$rc" -ne 0 ]; then echo "Frame helper startup failed at $stage (exit $rc)" >&2; fi' EXIT
fi
s=/data/adb/lightflow
umask 077
mkdir -p "$s"
bin=$d/frame-watch
pidfile=$s/frame-watch.pid
log=$s/frame-watch.log
exec 8>"$s/frame-watch.lock"
flock -x 3 3>&8
alive(){
 p=$(cat "$pidfile" 2>/dev/null) || return 1
 case "$p" in ''|*[!0-9]*|0|1) return 1;;esac
 [ "$(readlink /proc/$p/exe)" = "$bin" ]
}
stop(){
 if alive;then
  kill -TERM "$p"
  i=0
  while alive;do i=$((i+1)); [ "$i" -lt 30 ] || return 1; sleep .1;done
 fi
 rm -f "$pidfile"
}
case "${1:-status}" in
 status)
  if alive;then
   echo "Foreground frame helper active (PID $p)"
   kill -USR1 "$p";sleep .08
   tail -1 "$log"
  else echo 'Foreground frame helper inactive';fi
  exit;;
 stop) stop;exit;;
 off) touch "$s/frame-watch.off";stop;exit;;
 on) rm -f "$s/frame-watch.off";;
 boot) [ ! -e "$s/frame-watch.off" ] || exit 0;;
 *)exit 2;;
esac
if alive;then
 if [ "${1:-}" = boot ];then
  stage=registration
  grep -q '^registered safe=' "$log" || exit 1
 fi
 exit 0
fi
stage=module
[ ! -e "$d/disable" ] && [ ! -e "$d/remove" ] ||exit 1
stage=device
[ "$(getprop ro.product.model):$(getprop ro.build.version.sdk)" = RMX3741:35 ] ||exit 1
stage=thermal
[ "$(cat /sys/class/thermal/thermal_zone37/type)" = shell_front ] ||exit 1
[ "$(cat /sys/class/thermal/thermal_zone9/type)" = mtktscpu ] ||exit 1
stage=interface
codes=$(CLASSPATH="$d/frame-check.jar" app_process /system/bin Codes)
[ "$codes" = '4 8 4 2 1 17 20 5 0' ] || exit 1
# Fixed slots keep the DNS-only X target separate from frame targets.
stage=packages
# Binder cannot accept Magisk log file descriptors. Keep stderr and stdin private.
packages=$(pm list packages --user 0 -U </dev/null 2>/dev/null) || exit 1
[ -n "$packages" ] || exit 1
set --
for pkg in com.google.android.youtube com.facebook.katana com.instagram.android com.twitter.android;do
 uid=$(printf '%s\n' "$packages" | awk -v p="package:$pkg" '$1==p {print $2}')
 case "$uid" in
  '') set -- "$@" 0;;
  uid:1[0-9][0-9][0-9][0-9]) set -- "$@" "${uid#uid:}";;
  *) exit 1;;
 esac
done
unset packages
netpid=$(pidof netd 2>/dev/null || echo 0)
case "$netpid" in *[!0-9]*|'') netpid=0;;esac
stage=launch
/system/bin/nohup "$bin" run "$1" "$2" "$3" "$netpid" "$4" </dev/null >"$log" 2>&1 8>&- &
pid=$!
echo "$pid" >"$pidfile"
stage=registration
for attempt in 1 2 3 4 5 6 7 8 9 10;do
 sleep .2
 if alive && grep -q '^registered safe=' "$log";then exit 0;fi
done
alive && grep -q '^registered safe=' "$log" || exit 1
