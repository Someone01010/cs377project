#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/pstat.h"
#include "user/user.h"

#define MAXJOBS 16
#define UNIT 10

struct job {
  int units;
  int io;
  char *kind;
};

static unsigned long
cpu_work(int units)
{
  volatile unsigned long x = 0;
  for (long i = 0; i < (long)units * UNIT * 1000000L; i++)
    x += i;
  return x;
}

static void
child_body(struct job *j)
{
  if (j->io) {
    int rounds = 4;
    for (int r = 0; r < rounds; r++) {
      cpu_work(j->units / rounds);
      pause(1);
    }
  } else {
    cpu_work(j->units);
  }
  exit(0);
}

static int
us(uint64 t)
{
  return (int)(t / (TIMEBASE_HZ / 1000000UL));
}

static int
spawn(struct job *j)
{
  setjob(j->units);
  int pid = fork();
  if (pid < 0) {
    printf("evaltest: fork failed\n");
    exit(1);
  }
  if (pid == 0)
    child_body(j);
  setjob(1);
  return pid;
}

static void
report(int pol, char *wl, int rep, int idx, struct job *j, int pid,
       struct pstat *st)
{
  int ta = us(st->etime - st->ctime);
  int resp = us(st->first_run - st->ctime);
  printf("D %d %s %d %d %s %d %d %d %d %d %d %d %d\n", pol, wl, rep, idx,
         j->kind, j->units, pid, ta, resp, us(st->run_time),
         us(st->wait_time), us(st->sleep_time), (int)st->nsched);
}

static void
batch(int pol, char *wl, int rep, int n, struct job *jobs)
{
  int pids[MAXJOBS];
  for (int i = 0; i < n; i++)
    pids[i] = spawn(&jobs[i]);
  for (int k = 0; k < n; k++) {
    struct pstat st;
    int status;
    int pid = wait_stat(&status, &st);
    for (int i = 0; i < n; i++)
      if (pids[i] == pid)
        report(pol, wl, rep, i, &jobs[i], pid, &st);
  }
}

// Creates one long job, then keeps KALIVE short jobs alive until nshort
// short jobs have been launched.
#define MAXSHORT 48
#define KALIVE 3

static void
stream(int pol, char *wl, int rep, int nshort)
{
  struct job lng = {40, 0, "L"};
  struct job sht = {3, 0, "S"};
  int pids[MAXSHORT + 1];
  struct job *jobs[MAXSHORT + 1];
  int launched = 0, alive = 0, done = 0;

  pids[0] = spawn(&lng);
  jobs[0] = &lng;
  while (done < nshort + 1) {
    while (alive < KALIVE && launched < nshort) {
      launched++;
      pids[launched] = spawn(&sht);
      jobs[launched] = &sht;
      alive++;
    }
    struct pstat st;
    int status;
    int pid = wait_stat(&status, &st);
    for (int i = 0; i <= launched; i++)
      if (pids[i] == pid) {
        report(pol, wl, rep, i, jobs[i], pid, &st);
        if (i > 0)
          alive--;
      }
    done++;
  }
}

int
main(int argc, char *argv[])
{
  if (argc < 3) {
    printf("usage: evaltest policy(0=rr,1=fifo,2=sjf) reps\n");
    exit(1);
  }
  int pol = atoi(argv[1]);
  int reps = atoi(argv[2]);
  setpolicy(pol);
  setjob(1);
  if (argc > 3) {
    static char *names[4] = {"stream6", "stream12", "stream24", "stream48"};
    int ns[4] = {6, 12, 24, 48};
    for (int rep = 0; rep < reps; rep++)
      for (int k = 0; k < 4; k++)
        stream(pol, names[k], rep, ns[k]);
    printf("# done\n");
    setpolicy(0);
    exit(0);
  }
  printf("# policy %d reps %d unit %dM\n", pol, reps, UNIT);

  struct job w_uniform[6];
  for (int i = 0; i < 6; i++)
    w_uniform[i] = (struct job){12, 0, "C"};

  int lens[8] = {10, 4, 16, 2, 12, 6, 14, 8};
  struct job w_mixed[8];
  for (int i = 0; i < 8; i++)
    w_mixed[i] = (struct job){lens[i], 0, "C"};

  struct job w_convoy[6] = {{40, 0, "L"}, {3, 0, "S"}, {3, 0, "S"},
                            {3, 0, "S"},  {3, 0, "S"}, {3, 0, "S"}};

  struct job w_io[6] = {{12, 0, "C"}, {12, 0, "C"}, {12, 0, "C"},
                        {4, 1, "I"},  {4, 1, "I"},  {4, 1, "I"}};

  for (int rep = 0; rep < reps; rep++) {
    batch(pol, "uniform", rep, 6, w_uniform);
    batch(pol, "mixed", rep, 8, w_mixed);
    batch(pol, "convoy", rep, 6, w_convoy);
    batch(pol, "iomix", rep, 6, w_io);
    stream(pol, "stream", rep, 12);
  }
  printf("# done\n");
  setpolicy(0);
  exit(0);
}
