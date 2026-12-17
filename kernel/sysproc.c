#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "sched.h"
#include "vm.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0; // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p, 0);
}

// wait_stat(int *status, struct pstat *st): like wait(), but also copies
// the reaped child's scheduling statistics out to st.
uint64
sys_wait_stat(void)
{
  uint64 status, st;
  argaddr(0, &status);
  argaddr(1, &st);
  return kwait(status, st);
}

// setjob(n): declare this process's job length (inherited by children).
// n <= 0 restores the default (longest, scheduled last).
uint64
sys_setjob(void)
{
  int n;
  argint(0, &n);
  struct proc *p = myproc();
  acquire(&p->lock);
  p->job_len = n > 0 ? (uint64)n : ~0UL;
  release(&p->lock);
  return 0;
}

// setpolicy(n): select RR, FIFO or SJF; returns the previous policy.
// Takes effect at the next scheduling decision, so no reboot is needed.
uint64
sys_setpolicy(void)
{
  int n;
  argint(0, &n);
  int old = sched_policy;
  if (n >= SCHED_RR && n <= SCHED_SJF)
    sched_policy = n;
  if (old == SCHED_RR && sched_policy != SCHED_RR) {
    // The scheduler may be in the middle of a pass of the RR loop, which
    // would start the processes created next in table order. Sleep one
    // tick so that pass ends and the new policy is in force.
    uint ticks0;
    acquire(&tickslock);
    ticks0 = ticks;
    while (ticks == ticks0) {
      sleep_prepare(&ticks);
      release(&tickslock);
      sleep();
      acquire(&tickslock);
    }
    release(&tickslock);
  }
  return old;
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if (t == SBRK_EAGER || n < 0) {
    if (growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if (addr + n < addr)
      return -1;
    if (addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if (n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while (ticks - ticks0 < n) {
    if (killed(myproc())) {
      release(&tickslock);
      return -1;
    }
    sleep_prepare(&ticks);
    release(&tickslock);
    sleep();
    acquire(&tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}
