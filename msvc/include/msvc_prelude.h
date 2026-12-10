/*
 * Included before every source file when building with Microsoft
 * Visual C++ (see msvc/README).
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef MSVC_PRELUDE_H
#define MSVC_PRELUDE_H 1

/* MSVC doesn't understand GCC attributes */
#define __attribute__(x)
#define __extension__
#define __inline__ __inline

/* the same function, under its C11 Annex K name */
#define strtok_r strtok_s

/*
 * busybox-w32 needs a 64-bit off_t, as MinGW-w64 provides with
 * _FILE_OFFSET_BITS=64.  The UCRT's is always 32 bits:  stop
 * <sys/types.h> from defining it.  The file functions that use it are
 * replaced in msvc_win32.h.
 */
#define _OFF_T_DEFINED
typedef long _off_t;
typedef long long off_t;
typedef long long off64_t;

/* The UCRT's struct timespec is the same as MinGW-w64's */
#define _TIMESPEC_DEFINED

#include <sys/types.h>
#include <stdint.h>
#include <limits.h>

/* MinGW-w64's <limits.h> has these */
#ifndef PATH_MAX
# define PATH_MAX 260
#endif
#ifndef SSIZE_MAX
# define SSIZE_MAX INTPTR_MAX
#endif

/* POSIX types MinGW-w64 has, with the same definitions */
typedef intptr_t ssize_t;
typedef intptr_t pid_t;
typedef unsigned short mode_t;
typedef unsigned int useconds_t;

#endif
