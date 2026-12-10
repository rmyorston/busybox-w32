/*
 * Compatibility definitions for building busybox for 32-bit DOS (the
 * DOS/4GW extender) with Open Watcom.  Included at the top of libbb.h;
 * the missing functions are implemented in watcom/watcom_compat-dos.c,
 * the missing headers are in watcom/dos/.
 *
 * DOS has no processes (other than running a child program to
 * completion), pipes, users, links or terminal control.  Functions for
 * those exist so that the code compiles;  they fail with ENOSYS, or do
 * the closest thing DOS can.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef WATCOM_DOS_H
#define WATCOM_DOS_H 1

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
/* Open Watcom's DOS and Windows headers say 255 */
#undef EXIT_FAILURE
#define EXIT_FAILURE 1
#include <stdio.h>
#include "watcom_printf.h"
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <io.h>
#include <direct.h>
#include <process.h>
#include <time.h>
#include <limits.h>
#include <errno.h>

/* OW's libc has its own, incompatible, utoa/itoa */
#define utoa bb_utoa
#define itoa bb_itoa
/* ...and strrev(), which clashes with rev.c */
#define strrev bb_strrev

#ifndef LONG_BIT
# define LONG_BIT 32
#endif

/* OW's gid_t is a short, its uid_t a long:  some code relies on them
 * being the same type. */
typedef uid_t bb_dos_gid_t;
#define gid_t bb_dos_gid_t
typedef long blkcnt_t;
typedef long blksize_t;

/* ---- errno values DOS doesn't have ---- */
#ifndef ELOOP
# define ELOOP        90
#endif
#ifndef ENOTSUP
# define ENOTSUP      91
#endif
#ifndef EOPNOTSUPP
# define EOPNOTSUPP   ENOTSUP
#endif
#ifndef EAFNOSUPPORT
# define EAFNOSUPPORT 98
#endif
#ifndef ETIMEDOUT
# define ETIMEDOUT    92
#endif
#ifndef ENOTSOCK
# define ENOTSOCK     93
#endif
#ifndef ECONNREFUSED
# define ECONNREFUSED 94
#endif
#ifndef EINPROGRESS
# define EINPROGRESS  95
#endif
#ifndef EWOULDBLOCK
# define EWOULDBLOCK  EAGAIN
#endif
#ifndef ESTALE
# define ESTALE       96
#endif
#ifndef EOVERFLOW
# define EOVERFLOW    97
#endif

/* ---- file types and modes ---- */
/* OW defines S_IFLNK and S_IFSOCK as 0 for DOS:  give them values
 * of their own, which no file on DOS has. */
#undef S_IFLNK
#undef S_IFSOCK
#define S_IFLNK  0120000
#define S_IFSOCK 0140000
#undef S_ISLNK
#undef S_ISSOCK
#define S_ISLNK(m)  (((m) & S_IFMT) == S_IFLNK)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)
/* OW's struct stat lacks st_blocks and st_blksize, and st_ino is
 * always 0, which would make every file on a drive look like the same
 * file:  use our own, with an inode number made from the full path. */
struct bb_dos_stat {
	dev_t st_dev;
	ino_t st_ino;
	mode_t st_mode;
	nlink_t st_nlink;
	uid_t st_uid;
	gid_t st_gid;
	dev_t st_rdev;
	off_t st_size;
	time_t st_atime;
	time_t st_mtime;
	time_t st_ctime;
	long st_blksize;
	long st_blocks;
};
#define stat  bb_dos_stat
#define lstat bb_dos_lstat
#define fstat bb_dos_fstat
int bb_dos_stat(const char *path, struct bb_dos_stat *buf);
int bb_dos_lstat(const char *path, struct bb_dos_stat *buf);
int bb_dos_fstat(int fd, struct bb_dos_stat *buf);

#ifndef S_ISVTX
# define S_ISVTX 01000
#endif
#ifndef O_NOCTTY
# define O_NOCTTY   0
#endif
#ifndef O_NONBLOCK
# define O_NONBLOCK 0
#endif
#ifndef O_NDELAY
# define O_NDELAY   O_NONBLOCK
#endif
#ifndef O_DIRECTORY
# define O_DIRECTORY 0
#endif
#ifndef O_NOFOLLOW
# define O_NOFOLLOW 0
#endif
#ifndef O_CLOEXEC
# define O_CLOEXEC  0
#endif
#ifndef O_SYNC
# define O_SYNC     0
#endif
#ifndef F_GETFD
# define F_GETFD 1
# define F_SETFD 2
# define F_GETFL 3
# define F_SETFL 4
# define F_DUPFD 0
#endif
#ifndef FD_CLOEXEC
# define FD_CLOEXEC 1
#endif
int fcntl(int fd, int cmd, ...);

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

/* ---- signals ---- */
/* DOS (OW) has SIGABRT 1, SIGFPE 2, SIGILL 3, SIGINT 4, SIGSEGV 5,
 * SIGTERM 6, SIGBREAK 7 and a few more up to _SIGMAX (12).  The other
 * POSIX signals get numbers above those:  they can't be raised by
 * anything but raise()/kill() to ourselves. */
#define SIGHUP    13
#define SIGQUIT   14
#define SIGTRAP   15
#define SIGKILL   16
#define SIGBUS    17
/* SIGUSR1 (8) and SIGUSR2 (9) are DOS (OW) signals */
#define SIGPIPE   20
#define SIGALRM   21
#define SIGCHLD   22
#define SIGCONT   23
#define SIGSTOP   24
#define SIGTSTP   25
#define SIGTTIN   26
#define SIGTTOU   27
#define SIGURG    28
#define SIGXCPU   29
#define SIGXFSZ   30
#define SIGVTALRM 31
#define SIGPROF   32
#define SIGWINCH  33
#define SIGIO     34
#define SIGPOLL   SIGIO
#define SIGPWR    35
#define SIGSYS    36
#define NSIG      37
typedef void (*sighandler_t)(int);
#define signal(s, h) bb_dos_signal(s, h)
sighandler_t bb_dos_signal(int sig, sighandler_t handler);
#define raise(s) bb_dos_raise(s)
int bb_dos_raise(int sig);

typedef unsigned long long sigset_t;
struct sigaction {
	sighandler_t sa_handler;
	sigset_t sa_mask;
	int sa_flags;
};
#define sa_sigaction sa_handler
#define SA_RESTART   0x10000000
#define SA_NOCLDSTOP 1
#define SA_NODEFER   0x40000000
#define SA_RESETHAND 0x80000000
#define SA_SIGINFO   4
#define SIG_BLOCK    0
#define SIG_UNBLOCK  1
#define SIG_SETMASK  2
int sigaction(int sig, const struct sigaction *act, struct sigaction *old);
int sigprocmask(int how, const sigset_t *set, sigset_t *old);
#define sigemptyset(s)    (*(s) = 0, 0)
#define sigfillset(s)     (*(s) = ~0ULL, 0)
#define sigaddset(s, n)   (*(s) |= 1ULL << (n), 0)
#define sigdelset(s, n)   (*(s) &= ~(1ULL << (n)), 0)
#define sigismember(s, n) ((*(s) >> (n)) & 1)
int sigsuspend(const sigset_t *mask);
#define sigisemptyset(s)  (*(s) == 0)
int kill(pid_t pid, int sig);
int killpg(pid_t pgrp, int sig);
unsigned alarm(unsigned seconds);
int pause(void);

/* ---- processes ---- */
/* DOS runs a child program to completion (spawn), and that's all.
 *
 * vfork() is emulated:  the "child" runs first, in our process, with
 * the file descriptors saved.  When it calls exec*(), the program is
 * run to completion;  when that, or _exit(), ends the "child", the
 * descriptors are restored and vfork() returns again, in the "parent",
 * with a made-up process ID whose exit status waitpid() reports.  As
 * with a real vfork(), the child must not return from the function
 * that called vfork().  fork() fails. */
#include <setjmp.h>
pid_t fork(void);
jmp_buf *bb_dos_vfork_begin(void);
pid_t bb_dos_vfork_end(void);
#define vfork() (setjmp(*bb_dos_vfork_begin()) ? bb_dos_vfork_end() : 0)
#define _exit(n) bb_dos__exit(n)
#define exit(n) bb_dos_exit(n)
void bb_dos__exit(int status);
void bb_dos_exit(int status);
pid_t waitpid(pid_t pid, int *status, int options);
pid_t wait(int *status);
pid_t wait3(int *status, int options, void *rusage);
pid_t wait4(pid_t pid, int *status, int options, void *rusage);
pid_t getppid(void);
pid_t getpgrp(void);
pid_t getpgid(pid_t pid);
pid_t getsid(pid_t pid);
pid_t setsid(void);
int setpgid(pid_t pid, pid_t pgid);
int setpgrp(void);
pid_t tcgetpgrp(int fd);
int tcsetpgrp(int fd, pid_t pgrp);
/* pipe() is a temporary file:  whatever was written to fd[1] can be
 * read from fd[0] (only) once the writer is done, which suits the way
 * programs run one after another.  The file is deleted when both ends
 * are closed. */
int pipe(int fd[2]);
int nice(int inc);
int getpriority(int which, int who);
int setpriority(int which, int who, int prio);
#ifndef PRIO_PROCESS
# define PRIO_PROCESS 0
# define PRIO_PGRP    1
# define PRIO_USER    2
#endif

/* exec*() run the program to completion, then end the vfork() child,
 * or (when not in one) exit with the program's exit status.  Our own
 * busybox.exe (also as /proc/self/exe) gets argv[0] as an extra first
 * argument, as DOS doesn't pass argv[0], and gets long or awkward
 * command lines through a file, as DOS limits them to 126 characters.
 * Shell scripts (#!) are run with busybox sh, batch files with
 * COMMAND.COM. */
#define execv(p, a)     bb_dos_execve(p, a, NULL, 0)
#define execve(p, a, e) bb_dos_execve(p, a, e, 0)
#define execvp(p, a)    bb_dos_execve(p, a, NULL, 1)
/* Change the ':' separators in a Unix style PATH to ';', leaving drive
 * letters (C:) alone */
void bb_dos_fix_pathvar(char *path);
/* PATH with .com, .exe or .bat added as needed, if that's a program:
 * a malloced string, or NULL */
char *bb_dos_program_path(const char *path);
int bb_dos_execve(const char *path, char *const argv[], char *const envp[], int search);
int execlp(const char *file, const char *arg0, ...);
/* popen() and pclose() use a temporary file */
FILE *popen(const char *command, const char *mode);
int pclose(FILE *fp);
int chroot(const char *path);

/* ---- users:  everybody is root ---- */
uid_t getuid(void);
uid_t geteuid(void);
gid_t getgid(void);
gid_t getegid(void);
int setuid(uid_t uid);
int seteuid(uid_t uid);
int setgid(gid_t gid);
int setegid(gid_t gid);
int setresuid(uid_t r, uid_t e, uid_t s);
int setresgid(gid_t r, gid_t e, gid_t s);
int getgroups(int n, gid_t *list);
int setgroups(size_t n, const gid_t *list);
int initgroups(const char *user, gid_t group);
int chown(const char *path, uid_t uid, gid_t gid);
int lchown(const char *path, uid_t uid, gid_t gid);
int fchown(int fd, uid_t uid, gid_t gid);
int fchmod(int fd, mode_t mode);
int bb_dos_chmod(const char *path, mode_t mode);
#undef chmod
#define chmod(p, m) bb_dos_chmod(p, m)
mode_t umask(mode_t mask);
char *getlogin(void);
int getlogin_r(char *buf, size_t size);
char *getpass(const char *prompt);

/* ---- files ---- */
int link(const char *oldpath, const char *newpath);
int symlink(const char *target, const char *linkpath);
ssize_t readlink(const char *path, char *buf, size_t size);
int mknod(const char *path, mode_t mode, dev_t dev);
int mkfifo(const char *path, mode_t mode);
int fsync(int fd);
int fdatasync(int fd);
void sync(void);
int ftruncate(int fd, off_t length);
int truncate(const char *path, off_t length);
int fchdir(int fd);
char *realpath(const char *path, char *resolved);
/* Temporary file names made from "dir/fileXXXXXX" templates must be
 * valid 8.3 names, or DOS truncates them, possibly to the name of an
 * existing file:  these make the last component "XXXXXX.TMP" (or as
 * much of that as fits) first. */
#define mktemp(t)  bb_dos_mktemp(t)
#define mkstemp(t) bb_dos_mkstemp(t)
char *bb_dos_mktemp(char *template);
int bb_dos_mkstemp(char *template);
int utimes(const char *path, const struct timeval tv[2]);
int utimensat(int dirfd, const char *path, const struct timespec ts[2], int flags);
int futimens(int fd, const struct timespec ts[2]);
ssize_t pread(int fd, void *buf, size_t count, off_t offset);
int getpagesize(void);
#define _SC_ARG_MAX      0
#define _SC_CHILD_MAX    1
#define _SC_CLK_TCK      2
#define _SC_NGROUPS_MAX  3
#define _SC_OPEN_MAX     4
#define _SC_PAGESIZE     30
#define _SC_PAGE_SIZE    _SC_PAGESIZE
#define _SC_NPROCESSORS_CONF 83
#define _SC_NPROCESSORS_ONLN 84
long sysconf(int name);
int gethostname(char *name, size_t len);
int sethostname(const char *name, size_t len);
long gethostid(void);
char *ttyname(int fd);
char *ptsname(int fd);
int ioctl(int fd, int req, ...);
#define mkdir(p, m) bb_dos_mkdir(p, m)
int bb_dos_mkdir(const char *path, mode_t mode);
#define dup2(f, f2) bb_dos_dup2(f, f2)
#define dup(f)      bb_dos_dup(f)
#define close(f)    bb_dos_close(f)
int bb_dos_dup(int fd);
int bb_dos_close(int fd);
#define fclose(f)   bb_dos_fclose(f)
int bb_dos_fclose(FILE *fp);
/* chdir() to another drive changes the current drive too */
#define chdir(p) bb_dos_chdir(p)
int bb_dos_chdir(const char *path);
/* getcwd() with forward slashes, as busybox-w32 has */
#define getcwd(b, n) bb_dos_getcwd(b, n)
char *bb_dos_getcwd(char *buf, size_t size);
/* DOS rename() doesn't replace an existing file */
/* /dev/null and /dev/tty are NUL and CON on DOS */
#define open(...) bb_dos_open(__VA_ARGS__)
int bb_dos_open(const char *path, int flags, ...);
#define fopen(p, m) bb_dos_fopen(p, m)
FILE *bb_dos_fopen(const char *path, const char *mode);
const char *bb_dos_devname(const char *path);

#define rename(o, n) bb_dos_rename(o, n)
int bb_dos_rename(const char *oldpath, const char *newpath);
int bb_dos_dup2(int fd, int fd2);

/* ---- strings, time and the like ---- */
struct tm *localtime_r(const time_t *t, struct tm *tm);
struct tm *gmtime_r(const time_t *t, struct tm *tm);
int clock_settime(clockid_t id, const struct timespec *ts);
#define fseeko fseek
#define ftello ftell
char *strndup(const char *s, size_t n);
size_t strnlen(const char *s, size_t maxlen);
char *strptime(const char *buf, const char *fmt, struct tm *tm);
struct dirent;
int scandir(const char *dir, struct dirent ***namelist,
		int (*filter)(const struct dirent *),
		int (*compar)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);

/* at startup:  console output in text mode, a POSIX-like argv[0],
 * arguments from a file */
void bb_dos_init(int *argcp, char ***argvp);
/* the full path of busybox.exe, as DOS gave it */
extern const char *bb_dos_exe;
/* Without pipes, filters work on temporary files.  bb_dos_tmpfd()
 * creates one, open for reading and writing, which is deleted when
 * the last descriptor for it is closed, or at exit. */
int bb_dos_tmpfd(void);
/* run a program to completion with its stdin and stdout redirected,
 * return its exit status (as a wait() status) or -1 */
int bb_dos_spawn_redir(int in_fd, int out_fd, const char *path,
		const char *const *argv);

/* OW's dirname() mishandles relative paths and repeated slashes */
#include <libgen.h>
#define dirname bb_watcom_dirname
char *bb_watcom_dirname(char *path);

/* OW's strftime() lacks %k %l %P %s and has a non-POSIX %c/%x */
#define strftime bb_watcom_strftime
size_t bb_watcom_strftime(char *buf, size_t max, const char *fmt, const struct tm *tm);

#endif /* WATCOM_DOS_H */
