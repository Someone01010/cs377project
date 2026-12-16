#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "defs.h"
#include "sched.h"

// FIFO: pick the RUNNABLE process that has been ready the longest.
// Equal ready times go to the lower pid so the choice is deterministic.
struct proc *
sched_pick_fifo(void)
{
  struct proc *best = 0;
  uint64 best_key = 0;
  for (struct proc *p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->state == RUNNABLE &&
        (best == 0 || p->runnable_since < best_key ||
         (p->runnable_since == best_key && p->pid < best->pid))) {
      best = p;
      best_key = p->runnable_since;
    }
    release(&p->lock);
  }
  return best;
}
