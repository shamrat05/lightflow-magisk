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
static void test_targets(void) {
  const char *valid[] = {"10550", "10270", "10503", "10370"};
  const char *args[count];
  int32_t ids[count];
  for (int mask = 0; mask < 16; mask++) {
    for (int i = 0; i < count; i++)
      args[i] = (mask & (1 << i)) ? valid[i] : "0";
    int n = targets(args, ids);
    int j = 0;
    for (int i = 0; i < count; i++) {
      assert(uid[i] == atoi(args[i]));
      if (uid[i])
        assert(j < n && ids[j++] == uid[i]);
    }
    assert(j == n);
  }
  const char *bad[] = {"",      "-1",    "1000",    "10000x",
                       "20000", "10370", "99910503"};
  for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
    args[2] = bad[i];
    assert(targets(args, ids) == -1);
  }
  assert(targets(valid, ids) == 4);
}
int main(void) {
  test_targets();
  mode = 1;
  replace(1, 1, 10503, 100);
  start_updates();
  assert(wd >= 0 && installed[0].uid == 10503 && installed[0].version == 1 &&
         !pending);
  assert(!uid[0] && !uid[1] && uid[2] == 10503 && !uid[3]);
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
  preferred = 2;
  top[2] = 1;
  replace(4, 5, 10771, 102);
  step();
  assert(!pending);
  assert(!uid[2] && !top[2] && preferred == -1);
  replace(5, 6, 10771, 102);
  step();
  assert(pending == 1);
  replace(5, 6, 0, 102);
  step();
  assert(!pending);
  printf("rename, unrelated version, combined update, verifier exit, reinstall "
         "and removal passed\n");
}
