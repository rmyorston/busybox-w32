/* sys/time.h for Open Watcom's DOS library */
#ifndef WATCOM_DOS_SYS_TIME_H
#define WATCOM_DOS_SYS_TIME_H 1
#include <time.h>
struct timeval {
	time_t tv_sec;
	long tv_usec;
};
struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};
int gettimeofday(struct timeval *tv, void *tz);
int settimeofday(const struct timeval *tv, const struct timezone *tz);
struct itimerval {
	struct timeval it_interval;
	struct timeval it_value;
};
#define ITIMER_REAL 0
int setitimer(int which, const struct itimerval *nv, struct itimerval *ov);
#define timerclear(t) ((t)->tv_sec = (t)->tv_usec = 0)
#endif
