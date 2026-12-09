/* sched.h for DOS (struct sched_param is in OW's <sys/types.h>) */
#ifndef WATCOM_DOS_SCHED_H
#define WATCOM_DOS_SCHED_H 1
#include <sys/types.h>
#define SCHED_OTHER 0
#define SCHED_FIFO  1
#define SCHED_RR    2
int sched_yield(void);
#endif
