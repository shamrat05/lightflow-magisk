#!/system/bin/sh
# Only scheduled telemetry from the three audited apps under the owner profile.
# Match both service and the existing job IDs. Skip running and unknown jobs.
set -eu
case "${1:-}" in audit|cancel) ;; *) exit 2;; esac
[ "$(getprop ro.product.model):$(getprop ro.build.version.sdk)" = RMX3741:35 ] || exit 0
svc=com.google.android.datatransport.runtime.scheduling.jobscheduling.JobInfoSchedulerService
if [ "$1" = cancel ]; then
 for h in firebaselogging.googleapis.com firebaselogging-pa.googleapis.com crashlyticsreports-pa.googleapis.com; do
  grep -F " $h" /system/etc/hosts | awk -v h="$h" '$1=="0.0.0.0"{for(i=2;i<=NF;i++)if($i==h)f=1}END{exit !f}' || exit 0
 done
fi
for target in com.x8bit.bitwarden com.twitter.android com.spacemail; do
 dumpsys -t 5 jobscheduler "$target" | awk -v svc="$svc" '$1=="JOB" && $2~/^#u0a[0-9]+\/-?[0-9]+:$/ {split($4,s,"/");split($2,k,"/");sub(/:$/,"",k[2]);if(s[2]==svc)print s[1],k[2]}' |
while read -r pkg job; do
 case "$pkg:$job" in
 com.x8bit.bitwarden:-1683082924|com.x8bit.bitwarden:-481742820|com.x8bit.bitwarden:476325040|com.twitter.android:-1066651239|com.twitter.android:122105953|com.twitter.android:920921333|com.spacemail:-1062523410) ;;
 *) continue;;
 esac
 [ "$target" = "$pkg" ] || continue
 echo "$pkg $job"
 [ "$1" = cancel ] || continue
 state=$(cmd jobscheduler get-job-state -u 0 "$pkg" "$job" 2>/dev/null) || continue
 case "$state" in *active*|*unknown*) continue;; esac
 cmd jobscheduler cancel -u 0 "$pkg" "$job"
done
done
