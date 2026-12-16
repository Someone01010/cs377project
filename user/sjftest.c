#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/pstat.h"
#include "user/user.h"

#define MAXKIDS 8

static unsigned long
cpu_work(int millions)
{
  volatile unsigned long x = 0;
  for (long i = 0; i < (long)millions * 1000000L; i++)
    x += i;
  return x;
}

static int
us(uint64 t)
{
  return (int)(t / (TIMEBASE_HZ / 1000000UL));
}

static void
num(int v, int w)
{
  int digits = 1;
  for (int t = v; t >= 10; t /= 10)
    digits++;
  for (int i = digits; i < w; i++)
    printf(" ");
  printf("%d", v);
}

// Forks n jobs in order. Each declares its length with setjob() before fork
// (the child inherits it; the parent then resets). SJF should finish them
// shortest first, ties in creation order.
static void
run(char *title, int n, int *millions)
{
  int pids[MAXKIDS], expect[MAXKIDS];
  printf("\n=== %s ===\n", title);

  for (int i = 0; i < n; i++) {
    setjob(millions[i]);
    int pid = fork();
    if (pid < 0) {
      printf("sjftest: fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      cpu_work(millions[i]);
      exit(0);
    }
    pids[i] = pid;
  }
  setjob(0);

  // Expected order: selection sort by (length, creation index).
  int used[MAXKIDS] = {0};
  for (int k = 0; k < n; k++) {
    int b = -1;
    for (int j = 0; j < n; j++)
      if (!used[j] && (b < 0 || millions[j] < millions[b]))
        b = j;
    used[b] = 1;
    expect[k] = pids[b];
  }

  printf(
    "  done#  pid  job(M)  turnaround  response       cpu      wait   #sched\n");
  int in_order = 1, sum = 0;
  // Reap all children, then order them by exit time (reap order can differ
  // from completion order when the parent only runs after the children).
  struct pstat all[MAXKIDS];
  for (int k = 0; k < n; k++) {
    int status;
    if (wait_stat(&status, &all[k]) < 0) {
      printf("test: wait_stat failed\n");
      exit(1);
    }
  }
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0 && all[b].etime < all[b - 1].etime; b--) {
      struct pstat tmp = all[b];
      all[b] = all[b - 1];
      all[b - 1] = tmp;
    }
  for (int k = 0; k < n; k++) {
    struct pstat st = all[k];
    int pid = st.pid;
    if (pid != expect[k])
      in_order = 0;
    int job = 0;
    for (int j = 0; j < n; j++)
      if (pids[j] == pid)
        job = millions[j];
    sum += us(st.etime - st.ctime);
    num(k + 1, 7);
    num(pid, 5);
    num(job, 8);
    num(us(st.etime - st.ctime), 12);
    num(us(st.first_run - st.ctime), 10);
    num(us(st.run_time), 10);
    num(us(st.wait_time), 10);
    num((int)st.nsched, 9);
    printf("\n");
  }
  printf("  average turnaround: %d us\n", sum / n);
  printf("  finished shortest-job-first: %s\n", in_order ? "YES" : "NO");
}

int
main(int argc, char *argv[])
{
  setpolicy(2);
  int m = 100;
  if (argc > 1)
    m = atoi(argv[1]);
  if (m < 8)
    m = 8;
  int s = m / 5;

  int e1[4] = {m, s, s, s};
  run("Test 1: 1 long job created first, then 3 short jobs", 4, e1);

  int e2[4] = {m, m / 2, m / 4, m / 8};
  run("Test 2: lengths created longest to shortest", 4, e2);

  int e3[4] = {m, m, m, m};
  run("Test 3: equal lengths (ties fall back to FIFO)", 4, e3);

  printf("\nsjftest: done (times in microseconds)\n");
  setpolicy(0);
  exit(0);
}
