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

// Forks n children in order (job i burns millions[i] million iterations),
// then reaps them with wait_stat and checks they finished in fork order.
static void
run(char *title, int n, int *millions, int *io)
{
  int pids[MAXKIDS];
  printf("\n=== %s ===\n", title);

  for (int i = 0; i < n; i++) {
    int pid = fork();
    if (pid < 0) {
      printf("fifotest: fork failed\n");
      exit(1);
    }
    if (pid == 0) {
      if (io[i]) {
        for (int r = 0; r < 4; r++) {
          cpu_work(millions[i] / 4);
          pause(1);
        }
      } else {
        cpu_work(millions[i]);
      }
      exit(0);
    }
    pids[i] = pid;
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
    if (pid != pids[k])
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
  printf("  finished in creation (FIFO) order: %s\n", in_order ? "YES" : "NO");
}

int
main(int argc, char *argv[])
{
  setpolicy(1);
  int m = 100;
  if (argc > 1)
    m = atoi(argv[1]);
  if (m < 8)
    m = 8;
  int s = m / 5;

  int e1[4] = {m, m, m, m};
  int io1[4] = {0, 0, 0, 0};
  run("Test 1: 4 identical CPU-bound jobs", 4, e1, io1);

  int e2[4] = {m, s, s, s};
  int io2[4] = {0, 0, 0, 0};
  run("Test 2: 1 long job first, then 3 short jobs (convoy effect)", 4, e2,
      io2);

  int e3[3] = {m, m, s};
  int io3[3] = {0, 0, 1};
  run("Test 3: 2 CPU-bound jobs, then an I/O-like job", 3, e3, io3);

  printf("\nfifotest: done (times in microseconds)\n");
  setpolicy(0);
  exit(0);
}
