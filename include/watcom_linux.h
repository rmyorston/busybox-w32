/*
 * Compatibility definitions for building busybox for Linux (i386) with
 * Open Watcom.  Included at the top of libbb.h; the missing functions
 * are implemented in watcom/watcom_compat-linux.c.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef WATCOM_LINUX_H
#define WATCOM_LINUX_H 1

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include "watcom_printf.h"
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/wait.h>

#ifndef WCOREDUMP
# define WCOREDUMP(s) ((s) & 0x80)
#endif

/* OW's libc has its own, incompatible, utoa/itoa */
#define utoa bb_utoa
#define itoa bb_itoa
/* ...and strrev(), which clashes with rev.c */
#define strrev bb_strrev

#ifndef LONG_BIT
# define LONG_BIT 32
#endif

#ifndef NSIG
# define NSIG _SIGMAX
#endif
typedef void (*sighandler_t)(int);

/* OW's library sigfillset()/sigemptyset() write 128 bytes, but its
 * <signal.h> declares an 8-byte sigset_t: use our own versions. */
static inline int bb_watcom_sigfillset(sigset_t *set)
{
	memset(set, 0xff, sizeof(*set));
	return 0;
}
static inline int bb_watcom_sigemptyset(sigset_t *set)
{
	memset(set, 0, sizeof(*set));
	return 0;
}
#define sigfillset(s)  bb_watcom_sigfillset(s)
#define sigemptyset(s) bb_watcom_sigemptyset(s)

#ifndef O_CLOEXEC
# define O_CLOEXEC 02000000
#endif
#ifndef AT_FDCWD
# define AT_FDCWD            -100
# define AT_SYMLINK_NOFOLLOW 0x100
# define AT_REMOVEDIR        0x200
# define AT_SYMLINK_FOLLOW   0x400
#endif
#ifndef UTIME_NOW
# define UTIME_NOW  ((1l << 30) - 1l)
# define UTIME_OMIT ((1l << 30) - 2l)
#endif

/* Linux i386 system call interface: int 0x80, up to five arguments */
long bb_watcom_syscall0(long nr);
#pragma aux bb_watcom_syscall0 = "int 0x80" __parm [__eax] __value [__eax]
long bb_watcom_syscall1(long nr, long a);
#pragma aux bb_watcom_syscall1 = "int 0x80" __parm [__eax] [__ebx] __value [__eax]
long bb_watcom_syscall2(long nr, long a, long b);
#pragma aux bb_watcom_syscall2 = "int 0x80" __parm [__eax] [__ebx] [__ecx] __value [__eax]
long bb_watcom_syscall3(long nr, long a, long b, long c);
#pragma aux bb_watcom_syscall3 = "int 0x80" __parm [__eax] [__ebx] [__ecx] [__edx] __value [__eax]
long bb_watcom_syscall4(long nr, long a, long b, long c, long d);
#pragma aux bb_watcom_syscall4 = "int 0x80" __parm [__eax] [__ebx] [__ecx] [__edx] [__esi] __value [__eax]
long bb_watcom_syscall5(long nr, long a, long b, long c, long d, long e);
#pragma aux bb_watcom_syscall5 = "int 0x80" __parm [__eax] [__ebx] [__ecx] [__edx] [__esi] [__edi] __value [__eax]
/* convert a raw syscall result into the usual -1/errno convention */
long bb_watcom_sysret(long r);

/* OW's dirname() mishandles relative paths and repeated slashes */
#include <libgen.h>
#define dirname bb_watcom_dirname
char *bb_watcom_dirname(char *path);

/* OW's strftime() lacks %k %l %P %s and has a non-POSIX %c/%x */
#include <time.h>
#define strftime bb_watcom_strftime
size_t bb_watcom_strftime(char *buf, size_t max, const char *fmt, const struct tm *tm);

/* functions missing from OW's Linux libc */
int getgroups(int n, gid_t *list);
int setgroups(size_t n, const gid_t *list);
pid_t getsid(pid_t pid);
pid_t getpgid(pid_t pid);
int killpg(pid_t pgrp, int sig);
int fchdir(int fd);
int fdatasync(int fd);
int getpagesize(void);
int utimes(const char *path, const struct timeval tv[2]);
int utimensat(int dirfd, const char *path, const struct timespec ts[2], int flags);
int futimens(int fd, const struct timespec ts[2]);
pid_t wait3(int *status, int options, void *rusage);
pid_t wait4(pid_t pid, int *status, int options, void *rusage);
char *mktemp(char *template);
char *realpath(const char *path, char *resolved);
char *strndup(const char *s, size_t n);
char *ptsname(int fd);
int grantpt(int fd);
int unlockpt(int fd);
size_t strnlen(const char *s, size_t maxlen);
char *strptime(const char *buf, const char *fmt, struct tm *tm);
ssize_t pread(int fd, void *buf, size_t count, off_t offset);
int posix_fallocate(int fd, off_t offset, off_t len);
int socketpair(int domain, int type, int protocol, int sv[2]);
int setresuid(uid_t r, uid_t e, uid_t s);
int setresgid(gid_t r, gid_t e, gid_t s);
int setpgrp(void);
int sethostname(const char *name, size_t len);
long gethostid(void);
int getlogin_r(char *buf, size_t size);
char *getusershell(void);
void setusershell(void);
void endusershell(void);
int acct(const char *filename);
int mount(const char *source, const char *target, const char *type,
		unsigned long flags, const void *data);
int umount2(const char *target, int flags);
int pivot_root(const char *new_root, const char *put_old);
int unshare(int flags);
int setns(int fd, int nstype);
int syncfs(int fd);
int sched_setaffinity(pid_t pid, size_t size, const void *mask);
int sched_getaffinity(pid_t pid, size_t size, void *mask);
unsigned if_nametoindex(const char *name);
int inet_pton(int af, const char *src, void *dst);
int getpriority(int which, int who);
int setpriority(int which, int who, int prio);
struct dirent;
int scandir(const char *dir, struct dirent ***namelist,
		int (*filter)(const struct dirent *),
		int (*compar)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);
#ifndef PRIO_PROCESS
# define PRIO_PROCESS 0
# define PRIO_PGRP    1
# define PRIO_USER    2
#endif
#ifndef MNT_FORCE
# define MNT_FORCE  1
# define MNT_DETACH 2
# define MNT_EXPIRE 4
#endif
#ifndef SO_RCVBUFFORCE
# define SO_RCVBUFFORCE 33
#endif

/* IPv4-only name resolution on top of gethostbyname() */
struct addrinfo {
	int ai_flags;
	int ai_family;
	int ai_socktype;
	int ai_protocol;
	socklen_t ai_addrlen;
	struct sockaddr *ai_addr;
	char *ai_canonname;
	struct addrinfo *ai_next;
};
#define AI_PASSIVE      0x01
#define AI_CANONNAME    0x02
#define AI_NUMERICHOST  0x04
#define AI_NUMERICSERV  0x400
#define NI_NUMERICHOST  0x01
#define NI_NUMERICSERV  0x02
#define NI_NOFQDN       0x04
#define NI_NAMEREQD     0x08
#define NI_DGRAM        0x10
#define NI_MAXHOST      1025
#define NI_MAXSERV      32
#define EAI_BADFLAGS    -1
#define EAI_NONAME      -2
#define EAI_AGAIN       -3
#define EAI_FAIL        -4
#define EAI_FAMILY      -6
#define EAI_SOCKTYPE    -7
#define EAI_SERVICE     -8
#define EAI_MEMORY      -10
#define EAI_SYSTEM      -11
#define EAI_OVERFLOW    -12
int getaddrinfo(const char *node, const char *service,
		const struct addrinfo *hints, struct addrinfo **res);
void freeaddrinfo(struct addrinfo *res);
int getnameinfo(const struct sockaddr *sa, socklen_t salen,
		char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags);
const char *gai_strerror(int err);
const char *inet_ntop(int af, const void *src, char *dst, socklen_t size);

#endif /* WATCOM_LINUX_H */
