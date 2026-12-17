#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "defs.h"
#include "sched.h"

// SJF: pick the RUNNABLE process with the smallest declared job length.
// xv6 cannot predict run time, so the length comes from setjob(). Equal
// lengths fall back to FIFO order, so equal jobs behave exactly like FIFO.
// A process that never called setjob() has the longest length and runs last.
struct proc *
sched_pick_sjf(void)
{
  struct proc *best = 0;
  uint64 best_len = 0, best_key = 0;
  for (struct proc *p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->state == RUNNABLE &&
        (best == 0 || p->job_len < best_len ||
         (p->job_len == best_len &&
          (p->runnable_since < best_key ||
           (p->runnable_since == best_key && p->pid < best->pid))))) {
      best = p;
      best_len = p->job_len;
      best_key = p->runnable_since;
    }
    release(&p->lock);
  }
  return best;
}
