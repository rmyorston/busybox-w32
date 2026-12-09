/* <sys/time.h> for Microsoft Visual C++ */
#ifndef MSVC_SYS_TIME_H
#define MSVC_SYS_TIME_H 1
#include <time.h>
#include <winsock2.h>	/* struct timeval */
struct timezone {
	int tz_minuteswest;
	int tz_dsttime;
};
int gettimeofday(struct timeval *tv, void *tz);
#endif
