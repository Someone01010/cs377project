#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"
#include "proc.h"
#include "defs.h"
#include "sched.h"

static int cursor;

struct proc *
sched_pick_rr(void)
{
  for (int k = 1; k <= NPROC; k++) {
    int i = (cursor + k) % NPROC;
    struct proc *p = &proc[i];
    acquire(&p->lock);
    int ok = p->state == RUNNABLE;
    release(&p->lock);
    if (ok) {
      cursor = i;
      return p;
    }
  }
  return 0;
}
