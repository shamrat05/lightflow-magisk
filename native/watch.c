#define _GNU_SOURCE
#include <android/binder_ibinder.h>
#include <android/binder_parcel.h>
#include <android/binder_status.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/perf_event.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
// Platform-only exports aren't in the NDK link stubs. Fail closed when absent.
#include <dlfcn.h>
static AIBinder *(*getService)(const char *);
static int (*setupPoll)(int *);
static int (*handleCommands)(void);
static AIBinder *am, *power;
enum { count = 4 };
static int uid[4], top[4], preferred = -1, indexNow = -1, fd = -1, tid = -1,
                           mode = 0, ringSize;
static void *ring;
static const char *names[] = {"com.google.android.youtube",
                              "com.facebook.katana", "com.instagram.android",
                              "com.twitter.android"};
static int64_t last, run, stall, sw, boosttime = -9999;
static unsigned reports, boosts, late, starts, errors, blocked, events;
static int64_t ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}
static int file(const char *path, char *s, int n) {
  int f = open(path, O_RDONLY | O_CLOEXEC);
  if (f < 0)
    return 0;
  int r = read(f, s, n - 1);
  close(f);
  if (r < 1)
    return 0;
  s[r] = 0;
  return 1;
}
static long num(const char *path) {
  char b[64];
  return file(path, b, sizeof b) ? strtol(b, NULL, 10) : -1;
}
static int scheddata(int64_t *a, int64_t *b, int64_t *c) {
  char path[80], s[130];
  snprintf(path, sizeof path, "/proc/%d/schedstat", tid);
  return file(path, s, sizeof s) &&
         sscanf(s, "%" SCNd64 " %" SCNd64 " %" SCNd64, a, b, c) == 3;
}
static int target(int i, int p) {
  char path[110], s[1024];
  snprintf(path, sizeof path, "/proc/%d/status", p);
  if (!file(path, s, sizeof s))
    return 0;
  char *u = strstr(s, "\nUid:");
  if (!u || atoi(u + 5) != uid[i])
    return 0;
  snprintf(path, sizeof path, "/proc/%d/cmdline", p);
  if (!file(path, s, sizeof s) || strcmp(s, names[i]))
    return 0;
  snprintf(path, sizeof path, "/proc/%d/cgroup", p);
  return file(path, s, sizeof s) && strstr(s, ":cpu:/top-app\n");
}
static void stop(void) {
  if (fd >= 0) {
    close(fd);
    munmap(ring, ringSize);
  }
  fd = -1;
  tid = -1;
  indexNow = -1;
}
static int attach(int i) {
  char path[90], procs[1024];
  snprintf(path, sizeof path, "/dev/cpuctl/top-app/cgroup.procs");
  if (!file(path, procs, sizeof procs))
    return 0;
  for (char *line = strtok(procs, "\n"); line; line = strtok(NULL, "\n")) {
    int p = atoi(line);
    if (p < 2 || !target(i, p))
      continue;
    tid = p;
    if (!scheddata(&run, &stall, &sw))
      return 0;
    struct perf_event_attr e = {.type = PERF_TYPE_SOFTWARE,
                                .size = sizeof e,
                                .config = PERF_COUNT_SW_CONTEXT_SWITCHES,
                                .sample_period = 80,
                                .sample_type = PERF_SAMPLE_TIME,
                                .wakeup_events = 1,
                                .exclude_hv = 1};
    fd = syscall(SYS_perf_event_open, &e, p, -1, -1, PERF_FLAG_FD_CLOEXEC);
    if (fd < 0) {
      perror("performance counter");
      return -1;
    }
    ringSize = 2 * getpagesize();
    ring = mmap(NULL, ringSize, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ring == MAP_FAILED) {
      close(fd);
      fd = -1;
      perror("counter map");
      return -1;
    }
    indexNow = i;
    last = ms();
    starts++;
    if (!mode)
      fprintf(stderr, "attached %d %d\n", i, p);
    return 1;
  }
  return 0;
}
static void *create(void *x) { return x; }
static void destroy(void *x) { (void)x; }
static binder_status_t receive(AIBinder *b, transaction_code_t code,
                               const AParcel *in, AParcel *out) {
  (void)b;
  (void)out;
  if (AIBinder_getCallingUid() != 1000 || code != 4)
    return STATUS_UNKNOWN_TRANSACTION;
  int32_t u, s;
  if (AParcel_readInt32(in, &u) || AParcel_readInt32(in, &s))
    return STATUS_BAD_VALUE;
  for (int i = 0; i < count; i++)
    if (uid[i] && uid[i] == u) {
      top[i] = (s == 2);
      if (top[i])
        preferred = i;
      events++;
      if (!mode)
        fprintf(stderr, "event %d %d\n", i, s);
    }
  return STATUS_OK;
}
static AIBinder *service(const char *name, const char *desc) {
  AIBinder *s = getService(name);
  if (!s || !AIBinder_associateClass(
                s, AIBinder_Class_define(desc, create, destroy, receive)))
    exit(4);
  return s;
}
static AParcel *begin(AIBinder *b) {
  AParcel *p = NULL;
  if (AIBinder_prepareTransaction(b, &p))
    exit(5);
  return p;
}
static int call(AIBinder *b, int code, AParcel *in, int get) {
  AParcel *out = NULL;
  AStatus *st = NULL;
  int32_t r = -1;
  int err = AIBinder_transact(b, code, &in, &out, 0);
  if (!err && !AParcel_readStatusHeader(out, &st) && AStatus_isOk(st)) {
    if (get) {
      if (AParcel_readInt32(out, &r))
        r = -1;
    } else
      r = 0;
  } else {
    fprintf(stderr, "binder %d err %d exception %d\n", code, err,
            st ? AStatus_getExceptionCode(st) : 0);
    errors++;
  }
  if (st)
    AStatus_delete(st);
  if (out)
    AParcel_delete(out);
  return r;
}
// Only send installed app UIDs to Binder. Keep the local slots stable.
static int targets(const char *args[], int32_t ids[]) {
  int n = 0;
  for (int i = 0; i < count; i++) {
    const char *s = args[i];
    uid[i] = 0;
    if (!strcmp(s, "0"))
      continue;
    if (strlen(s) != 5 || s[0] != '1' || strspn(s, "0123456789") != 5)
      return -1;
    uid[i] = atoi(s);
    for (int j = 0; j < n; j++)
      if (ids[j] == uid[i])
        return -1;
    ids[n++] = uid[i];
  }
  return n;
}
static int register_targets(const int32_t *ids, int n) {
  AIBinder *cb = AIBinder_new(AIBinder_Class_define("android.app.IUidObserver",
                                                    create, destroy, receive),
                              &events);
  AParcel *in = begin(am);
  if (AParcel_writeStrongBinder(in, cb) || AParcel_writeInt32(in, 1) ||
      AParcel_writeInt32(in, 2) ||
      AParcel_writeString(in, "com.android.shell", 17) ||
      AParcel_writeInt32Array(in, ids, n))
    return -1;
  return call(am, 4, in, 0);
}
static int current(int u) {
  AParcel *in = begin(am);
  if (AParcel_writeInt32(in, u) ||
      AParcel_writeString(in, "com.android.shell", 17))
    return -1;
  return call(am, 8, in, 1);
}
static int safe(void) {
  long b = num("/sys/class/power_supply/battery/temp"),
       l = num("/sys/class/power_supply/battery/capacity");
  long t = num("/sys/class/thermal/thermal_zone37/temp"),
       c = num("/sys/class/thermal/thermal_zone9/temp");
  return b > 0 && b < 385 && l >= 20 && t > 0 && t < 38500 && c > 0 &&
         c < 70000 && call(power, 17, begin(power), 1) == 1 &&
         call(power, 20, begin(power), 1) == 0;
}
#include "dns.h"
#include "updates.h"
static void boost(void) {
  AParcel *in = begin(power);
  AParcel *out = NULL;
  if (AParcel_writeInt32(in, 0) || AParcel_writeInt32(in, 120) ||
      AIBinder_transact(power, 5, &in, &out, FLAG_ONEWAY))
    errors++;
  else
    boosts++;
  if (out)
    AParcel_delete(out);
}
static void sample(void) {
  struct perf_event_mmap_page *m = ring;
  __atomic_store_n(&m->data_tail,
                   __atomic_load_n(&m->data_head, __ATOMIC_ACQUIRE),
                   __ATOMIC_RELEASE);
  int64_t now = ms(), a, b, c;
  if (now - last < 120)
    return;
  if (!scheddata(&a, &b, &c)) {
    stop();
    return;
  }
  int64_t cpu = (a - run) / 1000000, delay = (b - stall) / 1000000,
          dt = now - last;
  run = a;
  stall = b;
  sw = c;
  last = now;
  reports++;
  if (!mode && reports <= 40)
    fprintf(stderr, "sample dt=%ld cpu=%ld wait=%ld\n", (long)dt, (long)cpu,
            (long)delay);
  if (dt < 1000 && delay >= 12 && cpu >= 20 && delay * 5 >= cpu &&
      now - boosttime >= 3000) {
    late++;
    boosttime = now;
    if (target(indexNow, tid) && safe()) {
      if (mode && current(uid[indexNow]) == 2)
        boost();
    } else
      blocked++;
  }
}
static volatile sig_atomic_t status = 0, done = 0;
static void signaler(int n) {
  if (n == SIGUSR1)
    status = 1;
  else
    done = 1;
}
static void print(void) {
  fprintf(stderr,
          "target=%d events=%u sessions=%u samples=%u delayed=%u requests=%u "
          "blocked=%u errors=%u dns_tid=%d dns_active=%d windows=%u skipped=%u "
          "version_watch=%d update_checks=%u update_errors=%u apps=%d%d%d%d\n",
          indexNow, events, starts, reports, late, boosts, blocked, errors,
          listener, active, windows, denied, wd >= 0, verifiedRuns,
          updateFailures, !!uid[0], !!uid[1], !!uid[2], !!uid[3]);
}
int main(int argc, char **argv) {
  if (argc != 7)
    return 1;
  netpid = atoi(argv[5]);
  const char *args[] = {argv[2], argv[3], argv[4], argv[6]};
  int32_t ids[count];
  int n = targets(args, ids);
  if (n < 0)
    return 2;
  detect();
  atexit(release_dns);
  mode = !strcmp(argv[1], "run");
  signal(SIGTERM, signaler);
  signal(SIGUSR1, signaler);
  getService = dlsym(RTLD_DEFAULT, "AServiceManager_checkService");
  setupPoll = dlsym(RTLD_DEFAULT, "ABinderProcess_setupPolling");
  handleCommands = dlsym(RTLD_DEFAULT, "ABinderProcess_handlePolledCommands");
  if (!getService || !setupPoll || !handleCommands)
    return 3;
  int bf = -1;
  if (setupPoll(&bf) || bf < 0)
    return 3;
  am = service("activity", "android.app.IActivityManager");
  power = service("power", "android.os.IPowerManager");
  if (n && register_targets(ids, n))
    return 6;
  for (int i = 0; i < count; i++) {
    if (!uid[i])
      continue;
    int s = current(uid[i]);
    if (!mode)
      fprintf(stderr, "state %d %d\n", i, s);
    top[i] = s == 2;
  }
  fprintf(stderr, "registered safe=%d dns_tid=%d\n", safe(), listener);
  if (errors)
    return 7;
  start_updates();
  int retry = 0;
  while (!done) {
    dns_event();
    update_work();
    if (status) {
      status = 0;
      print();
    }
    if (indexNow >= 0 && (!top[indexNow] || (preferred >= 0 && top[preferred] &&
                                             preferred != indexNow)))
      stop();

    if (indexNow < 0 && retry < 8) {
      for (int i = 0; i < 3; i++)
        if (top[i] && (preferred < 0 || !top[preferred] || preferred == i)) {
          int ret = attach(i);
          if (ret < 0)
            return 8;
          if (ret > 0)
            break;
        }
      retry++;
    }
    struct pollfd pf[3] = {
        {bf, POLLIN, 0}, {fd, POLLIN, 0}, {notifyfd, POLLIN, 0}};
    int timeout =
        indexNow < 0 && retry < 8 && (top[0] || top[1] || top[2]) ? 140 : -1;
    int r = poll(pf, 3, update_wait(bounded(timeout)));
    if (r < 0) {
      if (errno == EINTR)
        continue;
      break;
    }
    if (pf[2].revents & POLLIN)
      changed();
    if (pf[0].revents & POLLIN) {
      if (handleCommands())
        break;
      retry = 0;
    }
    if (pf[0].revents & (POLLHUP | POLLERR))
      break;
    if (pf[1].revents & (POLLHUP | POLLERR)) {
      stop();
      retry = 8;
    } else if (fd >= 0 && top[indexNow] && (pf[1].revents & POLLIN))
      sample();
  }
  release_dns();
  stop();
  print();
  return 0;
}
