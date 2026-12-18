#define LIST_FILE "./package-test/list"
#define MODULE_DIR "./package-test/"
#define main watch_main
#include "../native/watch.c"
#undef main
#include <assert.h>
static void replace(int unrelated, int version, int id, int v2) {
  FILE *f = fopen("./package-test/list.tmp", "w");
  assert(f);
  for (int j = 0; j < 12; j++)
    fprintf(f, "com.other.%d 11600 0 /a a 3003 0 %d 1 test\n", j, unrelated);
  fprintf(f, "com.instagram.android %d 0 /a a 3003 0 %d 1 test\n", id, version);
  fprintf(f, "com.instagram.barcelona 10431 0 /a a 3003 0 %d 1 test\n", v2);
  assert(!fclose(f));
  assert(!rename("./package-test/list.tmp", LIST_FILE));
}
static void step(void) {
  struct pollfd pf = {notifyfd, POLLIN, 0};
  assert(poll(&pf, 1, 1200) == 1);
  changed();
  usleep(425000);
  update_work();
  assert(wd >= 0);
}
int main() {
  mode = 1;
  replace(1, 1, 10503, 100);
  start_updates();
  assert(wd >= 0 && installed[0].uid == 10503 && installed[0].version == 1 &&
         !pending);
  replace(2, 1, 10503, 100);
  step();
  assert(!pending);
  replace(3, 2, 10503, 100);
  step();
  assert(pending == 1);
  replace(3, 2, 10503, 102);
  step();
  assert(pending == 3);
  dispatch = ms() - 1;
  update_work();
  assert(verifier > 0 && !pending);
  for (int i = 0; i < 50 && verifier; i++) {
    usleep(100000);
    update_work();
  }
  assert(verifiedRuns == 1 && !updateFailures && !verifier);
  replace(4, 5, 10771, 102);
  step();
  assert(!pending);
  replace(5, 6, 10771, 102);
  step();
  assert(pending == 1);
  replace(5, 6, 0, 102);
  step();
  assert(!pending);
  printf("rename, unrelated version, combined update, verifier exit, reinstall "
         "and removal passed\n");
}
