/*
 * Functions the MinGW-w64 runtime provides but Open Watcom doesn't.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#include "libbb.h"

size_t strnlen(const char *s, size_t maxlen)
{
	const char *end = memchr(s, '\0', maxlen);
	return end ? (size_t)(end - s) : maxlen;
}

#undef mktemp
char *mktemp(char *template)
{
	return _mktemp(template);
}

int ftruncate(int fd, off64_t length)
{
	HANDLE h = (HANDLE)_get_osfhandle(fd);
	LARGE_INTEGER pos, len;

	if (h == INVALID_HANDLE_VALUE) {
		errno = EBADF;
		return -1;
	}

	/* Save the current position, set the end of the file, restore */
	pos.QuadPart = 0;
	len.QuadPart = length;
	if (!SetFilePointerEx(h, pos, &pos, FILE_CURRENT) ||
			!SetFilePointerEx(h, len, NULL, FILE_BEGIN) ||
			!SetEndOfFile(h)) {
		errno = err_win_to_posix();
		return -1;
	}
	SetFilePointerEx(h, pos, NULL, FILE_BEGIN);
	return 0;
}
