/*
 * Open Watcom compatibility for the MS Windows platform.
 *
 * The Windows build with Open Watcom uses the same code as the MinGW
 * build:  this file only fills gaps between what Open Watcom and the
 * MinGW-w64 runtime provide.  It's included at the top of libbb.h.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef WATCOM_WIN32_H
#define WATCOM_WIN32_H 1

/* Same as platform.h */
#ifndef _WIN32_WINNT
# define _WIN32_WINNT 0x502
#endif

#include <sys/types.h>
#include <sys/stat.h>
#include <stdlib.h>
/* Open Watcom's DOS and Windows headers say 255 */
#undef EXIT_FAILURE
#define EXIT_FAILURE 1
#define WATCOM_PRINTF_SPRINTF_ONLY 1
#include "watcom_printf.h"
#include <string.h>
#include <strings.h>
#include <signal.h>
#include <errno.h>
#include <limits.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>
/* MinGW gets struct timeval from <time.h> */
#include <winsock2.h>

/* mingw.h defines these types differently */
#define uid_t bb_uid_t
#define gid_t bb_gid_t
#define nlink_t bb_nlink_t

/* Clashes with Open Watcom's <process.h> */
#define getcmd bb_getcmd

/* Open Watcom's utoa() and itoa() take extra arguments */
#define utoa bb_utoa
#define itoa bb_itoa

/* MinGW-w64 has these POSIX supplement errno values */
#ifndef EADDRINUSE
# define EADDRINUSE      100
# define EADDRNOTAVAIL   101
# define EAFNOSUPPORT    102
# define EALREADY        103
# define EBADMSG         104
# define ECANCELED       105
# define ECONNABORTED    106
# define ECONNREFUSED    107
# define ECONNRESET      108
# define EDESTADDRREQ    109
# define EHOSTUNREACH    110
# define EIDRM           111
# define EINPROGRESS     112
# define EISCONN         113
# define ELOOP           114
# define EMSGSIZE        115
# define ENETDOWN        116
# define ENETRESET       117
# define ENETUNREACH     118
# define ENOBUFS         119
# define ENODATA         120
# define ENOLINK         121
# define ENOMSG          122
# define ENOPROTOOPT     123
# define ENOSR           124
# define ENOSTR          125
# define ENOTCONN        126
# define ENOTRECOVERABLE 127
# define ENOTSOCK        128
# define ENOTSUP         129
# define EOPNOTSUPP      130
# define EOVERFLOW       132
# define EOWNERDEAD      133
# define EPROTO          134
# define EPROTONOSUPPORT 135
# define EPROTOTYPE      136
# define ETIME           137
# define ETIMEDOUT       138
# define EWOULDBLOCK     140
#endif

#ifndef O_ACCMODE
# define O_ACCMODE (O_RDONLY|O_WRONLY|O_RDWR)
#endif

/* Open Watcom's spawnve() neither keeps argv[0] nor passes file
 * descriptors other than 0-2 to the child:  use a replacement that
 * behaves like MSVCRT's (see watcom/watcom_compat-win32.c). */
#define spawnve bb_watcom_spawnve

/* Unlike MSVCRT's, Open Watcom's _open_osfhandle() ignores _fmode and
 * opens in text mode unless told otherwise. */
static inline int bb_watcom_open_osfhandle(intptr_t h, int flags)
{
	if (!(flags & O_TEXT))
		flags |= O_BINARY;
	return _open_osfhandle(h, flags);
}
#define _open_osfhandle(h, f) bb_watcom_open_osfhandle(h, f)

/* In text mode Open Watcom's read() drops every CR;  MSVCRT's turns
 * only CR LF into LF.  Descriptors put in text mode stay in binary
 * mode, and bb_watcom_read() does what MSVCRT does. */
int bb_watcom_setmode(int fd, int mode);
#define _setmode(fd, mode) bb_watcom_setmode(fd, mode)
int bb_watcom_read(int fd, void *buf, unsigned count);
void bb_watcom_forget_fd(int fd);
intptr_t bb_watcom_spawnve(int mode, const char *path,
		char *const *argv, char *const *envp);
void bb_watcom_inherit_fds(void);
void bb_watcom_fix_tz(void);

/* OW's dirname() returns "." for any relative path */
#include <libgen.h>
#undef dirname
#define dirname bb_watcom_dirname
char *bb_watcom_dirname(char *path);
char **bb_watcom_argv(int *argcp, char **argv);

#ifndef P_DETACH
# define P_DETACH _P_DETACH
#endif

/* Open Watcom has different names for these */
#define _getc_nolock(f) getc(f)
#define wcsnicmp _wcsnicmp

/* Provided by watcom_compat-win32.c */
size_t strnlen(const char *s, size_t maxlen);
int ftruncate(int fd, off64_t length);

/* Open Watcom calls it 'timezone' */
#define _timezone timezone

#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
# define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800
#endif

/* MinGW's value */
#ifndef NSIG
# define NSIG 23
#endif

/* Open Watcom's <psapi.h> lacks this */
#define PENUM_PAGE_FILE_CALLBACK PENUM_PAGE_FILE_CALLBACKA

/* Open Watcom's <ws2def.h> lacks these */
#ifndef WSA_CMSG_SPACE
# define WSA_CMSGHDR_ALIGN(length) \
	(((length) + sizeof(WSACMSGHDR) - 1) & ~(sizeof(WSACMSGHDR) - 1))
# define WSA_CMSGDATA_ALIGN(length) \
	(((length) + sizeof(void *) - 1) & ~(sizeof(void *) - 1))
# define WSA_CMSG_FIRSTHDR(msg) \
	(((msg)->Control.len >= sizeof(WSACMSGHDR)) \
		? (LPWSACMSGHDR)(msg)->Control.buf : (LPWSACMSGHDR)NULL)
# define WSA_CMSG_NXTHDR(msg, cmsg) \
	(((cmsg) == NULL) ? WSA_CMSG_FIRSTHDR(msg) \
	: ((((PUCHAR)(cmsg) + WSA_CMSGHDR_ALIGN((cmsg)->cmsg_len) \
		+ sizeof(WSACMSGHDR)) > (PUCHAR)((msg)->Control.buf) \
		+ (msg)->Control.len) ? (LPWSACMSGHDR)NULL \
	: (LPWSACMSGHDR)((PUCHAR)(cmsg) + WSA_CMSGHDR_ALIGN((cmsg)->cmsg_len))))
# define WSA_CMSG_DATA(cmsg) \
	((PUCHAR)(cmsg) + WSA_CMSGDATA_ALIGN(sizeof(WSACMSGHDR)))
# define WSA_CMSG_SPACE(length) \
	(WSA_CMSGDATA_ALIGN(sizeof(WSACMSGHDR) + WSA_CMSGHDR_ALIGN(length)))
# define WSA_CMSG_LEN(length) \
	(WSA_CMSGDATA_ALIGN(sizeof(WSACMSGHDR)) + length)
#endif

#ifndef SSIZE_MAX
# define SSIZE_MAX INT_MAX
#endif

#endif /* WATCOM_WIN32_H */
