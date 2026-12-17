// Scheduling policies, selected at run time with setpolicy().
#define SCHED_RR   0
#define SCHED_FIFO 1
#define SCHED_SJF  2

extern int sched_policy;

#include "param.h"
struct proc;
extern struct proc proc[NPROC];
struct proc *sched_pick_fifo(void);
struct proc *sched_pick_sjf(void);
