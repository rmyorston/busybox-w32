/*
 * Functions missing from both of Open Watcom's POSIX-like C libraries,
 * the Linux one and the DOS one, written in plain C.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#if ENABLE_WATCOM_DOS
# include "watcom_dos.h"
#else
# include "watcom_linux.h"
#endif
#include <errno.h>
#include <time.h>
#include <dirent.h>

#undef mktemp	/* the DOS port wraps it */
char *mktemp(char *template)
{
	static const char letters[] =
		"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
	static unsigned long counter;
	size_t len = strlen(template);
	unsigned tries;

	if (len < 6 || strcmp(template + len - 6, "XXXXXX") != 0) {
		errno = EINVAL;
		template[0] = '\0';
		return template;
	}
	for (tries = 0; tries < 1000; tries++) {
		struct stat st;
		unsigned long v = (unsigned long)getpid() * 7919ul
				+ (unsigned long)time(NULL) + counter++ * 104729ul;
		int i;
		for (i = 1; i <= 6; i++) {
			template[len - i] = letters[v % 62];
			v /= 62;
		}
		if (lstat(template, &st) != 0 && errno == ENOENT)
			return template;
	}
	errno = EEXIST;
	template[0] = '\0';
	return template;
}

char *strndup(const char *s, size_t n)
{
	size_t len = 0;
	while (len < n && s[len])
		len++;
	char *p = malloc(len + 1);
	if (p) {
		memcpy(p, s, len);
		p[len] = '\0';
	}
	return p;
}

size_t strnlen(const char *s, size_t maxlen)
{
	size_t len = 0;
	while (len < maxlen && s[len])
		len++;
	return len;
}

int alphasort(const struct dirent **a, const struct dirent **b)
{
	return strcoll((*a)->d_name, (*b)->d_name);
}

int scandir(const char *path, struct dirent ***namelist,
		int (*filter)(const struct dirent *),
		int (*compar)(const struct dirent **, const struct dirent **))
{
	DIR *dir;
	struct dirent *de, **list = NULL;
	size_t n = 0, alloc = 0;

	dir = opendir(path);
	if (!dir)
		return -1;
	while ((de = readdir(dir)) != NULL) {
		struct dirent *copy;
		if (filter && !filter(de))
			continue;
		if (n == alloc) {
			struct dirent **tmp;
			alloc = alloc ? alloc * 2 : 32;
			tmp = realloc(list, alloc * sizeof(*list));
			if (!tmp)
				goto fail;
			list = tmp;
		}
		copy = malloc(sizeof(*de));
		if (!copy)
			goto fail;
		memcpy(copy, de, sizeof(*de));
		list[n++] = copy;
	}
	closedir(dir);
	if (compar && n > 1)
		qsort(list, n, sizeof(*list),
			(int (*)(const void *, const void *))compar);
	*namelist = list;
	return n;
 fail:
	while (n)
		free(list[--n]);
	free(list);
	closedir(dir);
	errno = ENOMEM;
	return -1;
}

/* POSIX dirname() */
char *bb_watcom_dirname(char *path)
{
	char *p;

	if (!path || !*path)
		return (char *)".";
	p = path + strlen(path) - 1;
	while (p > path && *p == '/')	/* trailing slashes */
		p--;
	while (p >= path && *p != '/')	/* last component */
		p--;
	if (p < path)
		return (char *)".";
	while (p > path && *p == '/')	/* slashes before it */
		p--;
	p[1] = '\0';
	return path;
}

/* strftime() with the formats OW lacks expanded beforehand */
#undef strftime
size_t bb_watcom_strftime(char *buf, size_t max, const char *fmt, const struct tm *tm)
{
	const char *orig = fmt;
	char newfmt[512];
	char *d = newfmt;
	char *end = newfmt + sizeof(newfmt) - 24;

	while (*fmt && d < end) {
		if (fmt[0] != '%' || !fmt[1]) {
			*d++ = *fmt++;
			continue;
		}
		switch (fmt[1]) {
		case 'k':
			d += sprintf(d, "%2d", tm->tm_hour);
			break;
		case 'l':
			d += sprintf(d, "%2d", tm->tm_hour % 12 ? tm->tm_hour % 12 : 12);
			break;
		case 'P':
			d += sprintf(d, "%s", tm->tm_hour < 12 ? "am" : "pm");
			break;
		case 's': {
			struct tm copy = *tm;
			d += sprintf(d, "%ld", (long)mktime(&copy));
			break;
		}
		case 'c':
			d += sprintf(d, "%%a %%b %%e %%H:%%M:%%S %%Y");
			break;
		case 'x':
			d += sprintf(d, "%%m/%%d/%%y");
			break;
		default:
			*d++ = fmt[0];
			*d++ = fmt[1];
			break;
		}
		fmt += 2;
	}
	if (*fmt) /* format too long to rewrite: use it as is */
		return strftime(buf, max, orig, tm);
	*d = '\0';
	return strftime(buf, max, newfmt, tm);
}
