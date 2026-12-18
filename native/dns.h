// This phone checks a large local blocklist for every Android DNS lookup.
// Only apply a temporary scheduler hint to the thread that accepts lookups.
// There is no proxy or hostname cache, and no processing of other apps' data.
#include <dirent.h>
#include <limits.h>
#include <netdb.h>
#include <netinet/in.h>
#define MIN_UTIL 720U
#define WINDOW_MS 30000
struct dsched {
  uint32_t size, policy;
  uint64_t flags;
  int32_t nice;
  uint32_t priority;
  uint64_t runtime, deadline, period;
  uint32_t min, max;
};
static int netpid, listener, active, previous = -1;
static unsigned windows, denied;
static int64_t until;
static unsigned long long identity;
static int taskfile(int t, const char *f, char *b, int n) {
  char p[130];
  snprintf(p, sizeof p, "/proc/%d/task/%d/%s", netpid, t, f);
  return file(p, b, n);
}
static unsigned long long birth(int t) {
  char s[1024];
  if (!taskfile(t, "stat", s, sizeof s))
    return 0;
  char *a = strrchr(s, ')');
  if (!a)
    return 0;
  char *save = NULL, *v = strtok_r(a + 1, " ", &save);
  for (int k = 3; k < 22 && v; k++)
    v = strtok_r(NULL, " ", &save);
  return v ? strtoull(v, NULL, 10) : 0;
}
static long switches(int t) {
  char s[4096];
  if (!taskfile(t, "status", s, sizeof s))
    return -1;
  char *v = strstr(s, "\nvoluntary_ctxt_switches:");
  return v ? strtol(strchr(v, ':') + 1, NULL, 10) : -1;
}
static int named(int t) {
  char name[40];
  return taskfile(t, "comm", name, sizeof name) && !strcmp(name, "netd\n");
}
static int netservice(void) {
  char p[85], name[75] = {0};
  snprintf(p, sizeof p, "/proc/%d/exe", netpid);
  return netpid > 1 && readlink(p, name, sizeof name - 1) > 0 &&
         !strcmp(name, "/system/bin/netd");
}
static long long bytes(void) {
  char p[85], s[128];
  snprintf(p, sizeof p, "/proc/%d/io", netpid);
  return file(p, s, sizeof s) && !strncmp(s, "rchar:", 6)
             ? strtoll(s + 6, NULL, 10)
             : 0;
}
static void detect(void) {
  if (!netservice())
    return;
  char dir[90];
  snprintf(dir, sizeof dir, "/proc/%d/task", netpid);
  DIR *d = opendir(dir);
  if (!d)
    return;
  int id[48], n = 0;
  long val[48];
  struct dirent *e;
  while ((e = readdir(d)) != NULL && n < 48) {
    int t = atoi(e->d_name);
    if (t > 1 && named(t))
      id[n++] = t;
  }
  closedir(d);
  for (int trial = 0; trial < 4; trial++) {
    for (int j = 0; j < n; j++)
      val[j] = switches(id[j]);
    long long before = bytes();
    struct addrinfo *result = NULL,
                    h = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    if (getaddrinfo("localhost", NULL, &h, &result))
      return;
    freeaddrinfo(result);
    usleep(12000);
    if (!before || bytes() - before < 4000000)
      return;
    int left = 0;
    for (int j = 0; j < n; j++)
      if (val[j] > 0 && switches(id[j]) - val[j] >= 1)
        id[left++] = id[j];
    n = left;
    if (!n)
      return;
  }
  if (n == 1 && named(id[0])) {
    identity = birth(id[0]);
    if (identity)
      listener = id[0];
  }
}
static int change(unsigned old, unsigned next) {
  struct dsched a = {0};
  if (!listener || !netservice() || !named(listener) ||
      birth(listener) != identity ||
      syscall(SYS_sched_getattr, listener, &a, sizeof a, 0) ||
      a.size != sizeof a || a.nice || a.policy || a.flags || a.min != old ||
      a.max != 1024)
    return 0;
  a.min = next;
  // KEEP_POLICY | KEEP_PARAMS | UTIL_CLAMP_MIN. No priority, affinity or
  // governor writes.
  a.flags = 0x38;
  return !syscall(SYS_sched_setattr, listener, &a, 0);
}
static void release_dns(void) {
  if (active && !change(MIN_UTIL, 0))
    denied++;
  active = 0;
  until = 0;
}
static void dns_event(void) {
  if (!mode || !listener)
    return;
  int focus = preferred;
  if (focus < 0 || !top[focus]) {
    focus = -1;
    for (int i = 0; i < count; i++)
      if (top[i]) {
        focus = i;
        break;
      }
  }
  if (active && ms() >= until)
    release_dns();
  if (previous == focus)
    return;
  release_dns();
  previous = focus;
  if ((focus == 0 || focus == 3) && safe() && current(uid[focus]) == 2) {
    if (change(0, MIN_UTIL)) {
      active = 1;
      windows++;
      until = ms() + WINDOW_MS;
    } else
      denied++;
  }
}
static int bounded(int timeout) {
  if (active) {
    int64_t remain = until - ms();
    if (remain <= 0)
      return 0;
    if (timeout < 0 || timeout > remain)
      return (int)remain;
  }
  return timeout;
}
