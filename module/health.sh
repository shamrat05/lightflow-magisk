#!/system/bin/sh
# One snapshot per action. Never wake the device on a schedule.
d=${0%/*}
state=/data/adb/lightflow
umask 077
[ "$(getprop ro.product.model)" = RMX3741 ] || exit 0
mkdir -p "$state" || exit 1
echo 'LightFlow performance check'
awk '/^MemAvailable:/{printf "Available memory %.0f MiB\n",$2/1024}/^SwapTotal:/{s=$2}/^SwapFree:/{if(s)printf "Swap used %.0f%%\n",100-100*$2/s}' /proc/meminfo
awk '{printf "ZRAM physical %.0f MiB\n",$3/1048576}' /sys/block/zram0/mm_stat
boot=$(cat /proc/sys/kernel/random/boot_id) || exit 1
up=$(cut -d. -f1 /proc/uptime)
read_psi(){ awk '/^some/{split($5,a,"=");print a[2]}' "$1"; }
mem=$(read_psi /proc/pressure/memory)
io=$(read_psi /proc/pressure/io)
counts=$(dumpsys -t 4 activity lmk |awk '/Total number of kills:/{all=$NF} /below oom_adj 900:/{print all,$NF}')
lmk=${counts% *}
priority=${counts#* }
fault=$(awk '/^pgmajfault /{print $2}' /proc/vmstat)
for n in "$up" "$mem" "$io" "$lmk" "$fault" "$priority"; do case "$n" in ''|*[!0-9]*) exit 1;; esac; done
f="$state/steady-last"
if [ -s "$f" ] && read -r b t m i l a p < "$f" && [ -n "$p" ] && [ "$b" = "$boot" ] && [ "$up" -gt "$t" ]; then
 awk -v dt="$((up-t))" -v m="$((mem-m))" -v i="$((io-i))" -v l="$((lmk-l))" -v a="$((fault-a))" -v p="$((priority-p))" 'BEGIN{if (p>=0 && l>=0 && m>=0 && i>=0)printf "Last %d s including sleep: memory stalls %.2f%%, I/O stalls %.2f%%, low-memory kills %d (%d at oom_adj <= 900), major faults/s %.1f\n",dt,m/dt/10000,i/dt/10000,l,p,a/dt}'
fi
printf '%s\n' "$boot $up $mem $io $lmk $fault $priority" > "$f.new" && mv "$f.new" "$f"
echo "Screen timeout $(settings get system screen_off_timeout) ms"
dumpsys -t 5 wifi | awk '/^ *ScanAlwaysAvailable (true|false)/{print "Wi-Fi scan while off " $NF}'
echo "Owner CapCut background $(cmd appops get --user 0 com.lemon.lvoverseas RUN_ANY_IN_BACKGROUND 2>/dev/null |tail -1)"
echo "MultiApp YouTube background $(cmd appops get --user 999 com.google.android.youtube RUN_ANY_IN_BACKGROUND 2>/dev/null |tail -1)"
echo "Matched queued transport jobs $(sh "$d/telemetry.sh" audit | wc -l)"
