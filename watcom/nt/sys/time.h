/* <sys/time.h> for Open Watcom on Windows */
#ifndef WATCOM_SYS_TIME_H
#define WATCOM_SYS_TIME_H 1

#include <time.h>
/* struct timeval comes from winsock */
#include <winsock2.h>

struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};

int gettimeofday(struct timeval *tv, void *tz);

#endif
