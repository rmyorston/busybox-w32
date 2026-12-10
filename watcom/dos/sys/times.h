/* sys/times.h for DOS */
#ifndef WATCOM_DOS_SYS_TIMES_H
#define WATCOM_DOS_SYS_TIMES_H 1
#include <time.h>
struct tms {
	clock_t tms_utime;
	clock_t tms_stime;
	clock_t tms_cutime;
	clock_t tms_cstime;
};
clock_t times(struct tms *t);
#endif
