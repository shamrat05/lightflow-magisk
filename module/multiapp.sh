#!/system/bin/sh
# Limit the unused MultiApp YouTube copy only. Keep the owner app unchanged.
case "$(getprop ro.product.model):$(getprop ro.build.version.sdk)" in RMX3741:35) ;; *) exit 0;; esac
pkg=com.google.android.youtube
pm list users | grep -q 'UserInfo{999:MultiApp:' || exit 0
pm list packages -U --user 999 "$pkg" | grep -q '^package:com.google.android.youtube uid:9991[0-9]*$' || exit 0
op=RUN_ANY_IN_BACKGROUND
state=$(cmd appops get --user 999 "$pkg" "$op") || exit 1
case "$1:$state" in
 apply:*"RUN_ANY_IN_BACKGROUND: default"*|apply:*"Default mode: allow"*) cmd appops set --user 999 "$pkg" "$op" ignore ;;
 restore:*"RUN_ANY_IN_BACKGROUND: ignore"*) cmd appops set --user 999 "$pkg" "$op" default ;;
esac
