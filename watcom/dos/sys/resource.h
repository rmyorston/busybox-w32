/* sys/resource.h for DOS */
#ifndef WATCOM_DOS_SYS_RESOURCE_H
#define WATCOM_DOS_SYS_RESOURCE_H 1
#include <sys/time.h>
typedef unsigned long rlim_t;
struct rlimit {
	rlim_t rlim_cur;
	rlim_t rlim_max;
};
#define RLIM_INFINITY  (~0UL)
#define RLIMIT_CPU     0
#define RLIMIT_FSIZE   1
#define RLIMIT_DATA    2
#define RLIMIT_STACK   3
#define RLIMIT_CORE    4
#define RLIMIT_NOFILE  7
#define RLIMIT_AS      9
struct rusage {
	struct timeval ru_utime;
	struct timeval ru_stime;
	long ru_maxrss;
	long ru_minflt;
	long ru_majflt;
	long ru_nvcsw;
	long ru_nivcsw;
};
#define RUSAGE_SELF     0
#define RUSAGE_CHILDREN -1
int getrlimit(int res, struct rlimit *rl);
int setrlimit(int res, const struct rlimit *rl);
int getrusage(int who, struct rusage *ru);
#endif
