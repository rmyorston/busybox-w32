/*
 * <unistd.h> for Microsoft Visual C++:  the parts MinGW-w64's has.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef MSVC_UNISTD_H
#define MSVC_UNISTD_H 1

#include <io.h>
#include <process.h>
#include <direct.h>
#include <stdlib.h>
#include <getopt.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#ifndef SEEK_SET
# define SEEK_SET 0
# define SEEK_CUR 1
# define SEEK_END 2
#endif

int ftruncate(int fd, off_t length);

#endif
