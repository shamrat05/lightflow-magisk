// Observe Android's atomic package list replacement, with no idle timer.
#include <sys/inotify.h>
#include <sys/wait.h>
#ifndef LIST_FILE
#define LIST_FILE "/data/system/packages.list"
#endif
#ifndef MODULE_DIR
#define MODULE_DIR "/data/adb/modules/lightflow/"
#endif
static const char *watched[] = {"com.instagram.android",
                                "com.instagram.barcelona", "com.facebook.orca",
                                "com.facebook.lite", "com.lemon.lvoverseas"};
struct entry {
  unsigned uid;
  unsigned long long version;
};
static struct entry installed[5];
static unsigned pending, verifiedRuns, updateFailures;
static int notifyfd = -1, wd = -1, attempts;
static int64_t recheck, dispatch;
static int snapshot(int initial) {
  struct entry seen[5] = {0};
  bool present[count] = {false};
  FILE *in = fopen(LIST_FILE, "re");
  if (!in)
    return 0;
  char line[4096];
  int rows = 0;
  while (fgets(line, sizeof line, in)) {
    if (!strchr(line, '\n')) {
      fclose(in);
      return 0;
    }
    char *save, *pkg = strtok_r(line, " ", &save);
    if (!pkg)
      continue;
    rows++;
    for (int i = 0; i < count; i++)
      if (uid[i] && save && !strcmp(pkg, names[i]) &&
          strtol(save, NULL, 10) == uid[i])
        present[i] = true;
    for (int i = 0; i < 5; i++)
      if (!strcmp(pkg, watched[i])) {
        char *u = strtok_r(NULL, " ", &save), *v = NULL;
        for (int k = 3; k <= 8; k++)
          v = strtok_r(NULL, " ", &save);
        if (!u || !v)
          continue;
        seen[i].uid = strtoul(u, NULL, 10);
        seen[i].version = strtoull(v, NULL, 10);
      }
  }
  int good = rows > 10 && !ferror(in);
  fclose(in);
  if (!good)
    return 0;
  // Drop stale identities after uninstall. Re-enrol only via owner lookup at
  // startup.
  for (int i = 0; i < count; i++) {
    if (uid[i] && !present[i]) {
      uid[i] = top[i] = 0;
      if (preferred == i)
        preferred = -1;
    }
  }
  for (int i = 0; i < 5; i++) {
    if (!initial && seen[i].uid >= 10000 && seen[i].uid == installed[i].uid &&
        seen[i].version && installed[i].version &&
        seen[i].version != installed[i].version) {
      pending |= 1u << i;
      if (!dispatch)
        dispatch = ms() + 15000;
    }
    if (!seen[i].uid || seen[i].uid != installed[i].uid)
      pending &= ~(1u << i);
    installed[i] = seen[i];
  }
  return 1;
}
static void arm(int initial) {
  if (wd < 0)
    wd = inotify_add_watch(notifyfd, LIST_FILE,
                           IN_DELETE_SELF | IN_MOVE_SELF | IN_CLOSE_WRITE |
                               IN_ATTRIB);
  if (wd >= 0 && snapshot(initial)) {
    attempts = 0;
    recheck = 0;
    return;
  }
  if (++attempts <= 4)
    recheck = ms() + 1500;
  else {
    updateFailures++;
    recheck = 0;
  }
}
static void start_updates(void) {
  if (!mode)
    return;
  notifyfd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
  if (notifyfd >= 0)
    arm(1);
}
static void changed(void) {
  char buf[4096] __attribute__((aligned(8)));
  ssize_t len;
  while ((len = read(notifyfd, buf, sizeof buf)) > 0) {
    for (ssize_t n = 0; n < len;) {
      struct inotify_event *e = (struct inotify_event *)(buf + n);
      if (e->wd == wd && (e->mask & (IN_MOVE_SELF | IN_DELETE_SELF |
                                     IN_IGNORED | IN_ATTRIB))) {
        if (!(e->mask & IN_IGNORED))
          inotify_rm_watch(notifyfd, wd);
        wd = -1;
      }
      n += sizeof(*e) + e->len;
    }
  }
  recheck = ms() + 400;
}
static pid_t verifier;
static void update_work(void) {
  if (recheck && ms() >= recheck)
    arm(0);
  if (verifier) {
    int s = 0;
    pid_t exited = waitpid(verifier, &s, WNOHANG);
    if (exited == verifier) {
      if (WIFEXITED(s) && WEXITSTATUS(s) == 0)
        verifiedRuns++;
      else
        updateFailures++;
      verifier = 0;
    }
  }
  if (dispatch && ms() >= dispatch && !verifier) {
    dispatch = 0;
    if (!pending)
      return;
    char mask[12];
    snprintf(mask, sizeof mask, "%u", pending);
    pending = 0;
    pid_t child = fork();
    if (child == 0) {
      for (int i = 3; i < 1024; i++)
        close(i);
      execl("/system/bin/sh", "sh", MODULE_DIR "on-update.sh", mask,
            (char *)NULL);
      _exit(127);
    }
    if (child > 0)
      verifier = child;
    else
      updateFailures++;
  }
}
static int update_wait(int old) {
  int64_t due = recheck;
  if (dispatch && (!due || dispatch < due) && !verifier)
    due = dispatch;
  if (verifier && (!due || due > ms() + 1000))
    due = ms() + 1000;
  if (!due)
    return old;
  int64_t rem = due - ms();
  return rem <= 0 ? 0 : (old < 0 || old > rem ? (int)rem : old);
}
