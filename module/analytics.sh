#!/system/bin/sh
d=${0%/*}
case "$1" in apply|restore) ;; *) exit 2;; esac
# This device's original component settings. No shared alarm/push receiver.
[ "$(getprop ro.product.model):$(getprop ro.build.version.sdk)" = RMX3741:35 ] || exit 0
CLASSPATH="$d/analytics.jar" /system/bin/app_process /system/bin Components "$1" < "$d/analytics-original.conf" || exit 1

sh "$d/multiapp.sh" "$1" || exit 1
# Keep this policy independent from the shared delivery components of other apps.
pkg=com.lemon.lvoverseas
pm path --user 0 "$pkg" >/dev/null 2>&1 || exit 0
CLASSPATH="$d/analytics.jar" /system/bin/app_process /system/bin Components "$1" < "$d/capcut-original.conf" || exit 1
# The owner profile was in default (allowed) mode before this change.
state=$(cmd appops get --user 0 "$pkg" RUN_ANY_IN_BACKGROUND) || exit 1
case "$1:$state" in
  apply:*"RUN_ANY_IN_BACKGROUND: default"*|apply:*"Default mode: allow"*|apply:*"RUN_ANY_IN_BACKGROUND: allow"*)
    cmd appops set --user 0 "$pkg" RUN_ANY_IN_BACKGROUND ignore ;;
  restore:*"RUN_ANY_IN_BACKGROUND: ignore"*)
    cmd appops set --user 0 "$pkg" RUN_ANY_IN_BACKGROUND default ;;
esac
