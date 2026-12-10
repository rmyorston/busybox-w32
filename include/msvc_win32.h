/*
 * Microsoft Visual C++ compatibility for the MS Windows platform.
 *
 * The MSVC build uses the same code as the MinGW build:  this file only
 * fills gaps between what the Universal C Runtime and the MinGW-w64
 * runtime provide.  It's included at the top of libbb.h.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef MSVC_WIN32_H
#define MSVC_WIN32_H 1

/* Same as platform.h */
#ifndef _WIN32_WINNT
# define _WIN32_WINNT 0x502
#endif

#include <sys/types.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <signal.h>
#include <errno.h>
#include <limits.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>
#include <direct.h>
/* MinGW gets struct timeval from <time.h> */
#include <winsock2.h>

/* MinGW-w64's <sys/stat.h> has these */
#ifndef S_IRUSR
# define S_IRUSR _S_IREAD
# define S_IWUSR _S_IWRITE
# define S_IXUSR _S_IEXEC
#endif
#ifndef S_IFBLK
# define S_IFBLK 0x3000
#endif
#ifndef S_IFIFO
# define S_IFIFO _S_IFIFO
#endif

#ifndef O_ACCMODE
# define O_ACCMODE (O_RDONLY|O_WRONLY|O_RDWR)
#endif
#ifndef S_ISDIR
# define S_ISDIR(m)  (((m) & S_IFMT) == S_IFDIR)
# define S_ISREG(m)  (((m) & S_IFMT) == S_IFREG)
# define S_ISCHR(m)  (((m) & S_IFMT) == S_IFCHR)
# define S_ISBLK(m)  (((m) & S_IFMT) == S_IFBLK)
# define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#endif

/* The UCRT's creat() rejects any mode bits but _S_IREAD and _S_IWRITE
 * (as an invalid parameter);  open() is mingw_open(), which converts
 * the mode. */
#undef creat
#define creat(name, mode) open(name, O_WRONLY | O_CREAT | O_TRUNC, mode)

#endif
