/*
 * Functions that MinGW-w64's runtime has and Microsoft's doesn't.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#include "libbb.h"
#include <intrin.h>

int ftruncate(int fd, off_t length)
{
	errno_t err = _chsize_s(fd, length);

	if (err) {
		errno = err;
		return -1;
	}
	return 0;
}

int ffs(int i)
{
	unsigned long bit;

	if (!_BitScanForward(&bit, (unsigned long)i))
		return 0;
	return bit + 1;
}

static int is_sep(char c)
{
	return c == '/' || c == '\\';
}

/*
 * POSIX dirname() and basename(), as in MinGW-w64:  both kinds of slash
 * are separators, and a drive prefix ("C:") is kept.
 */
char *dirname(char *path)
{
	char *p, *end;

	if (!path || !*path)
		return (char *)".";

	p = path;
	if (isalpha((unsigned char)p[0]) && p[1] == ':')
		p += 2;
	if (!*p)
		return path;

	/* remove trailing separators, then the last component */
	end = p + strlen(p) - 1;
	while (end > p && is_sep(*end))
		end--;
	while (end >= p && !is_sep(*end))
		end--;

	if (end < p) {
		/* no separator:  "file" or "C:file" */
		if (p == path)
			return (char *)".";
		p[0] = '.';
		p[1] = '\0';
		return path;
	}

	/* remove the separators before the last component */
	while (end > p && is_sep(*end))
		end--;
	end[1] = '\0';
	return path;
}

char *basename(char *path)
{
	char *p, *end;

	if (!path || !*path)
		return (char *)".";

	p = path;
	if (isalpha((unsigned char)p[0]) && p[1] == ':')
		p += 2;

	/* remove trailing separators */
	end = p + strlen(p) - 1;
	while (end > p && is_sep(*end))
		*end-- = '\0';
	if (end >= p && is_sep(*end))
		return p;	/* the root */

	while (end > p && !is_sep(end[-1]))
		end--;
	return end;
}
