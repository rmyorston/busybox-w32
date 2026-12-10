/* sys/wait.h for Open Watcom's DOS library:  only the macros, for the
 * exit status of a program run with spawn() */
#ifndef WATCOM_DOS_SYS_WAIT_H
#define WATCOM_DOS_SYS_WAIT_H 1
#include <sys/types.h>
#define WNOHANG    1
#define WUNTRACED  2
#define WCONTINUED 8
#define WEXITSTATUS(s)  (((s) >> 8) & 0xff)
#define WTERMSIG(s)     ((s) & 0x7f)
#define WSTOPSIG(s)     WEXITSTATUS(s)
#define WIFEXITED(s)    (WTERMSIG(s) == 0)
#define WIFSIGNALED(s)  (((signed char)(((s) & 0x7f) + 1) >> 1) > 0)
#define WIFSTOPPED(s)   (((s) & 0xff) == 0x7f)
#define WIFCONTINUED(s) ((s) == 0xffff)
#define WCOREDUMP(s)    ((s) & 0x80)
#define W_EXITCODE(ret, sig) ((ret) << 8 | (sig))
pid_t waitpid(pid_t pid, int *status, int options);
#endif
