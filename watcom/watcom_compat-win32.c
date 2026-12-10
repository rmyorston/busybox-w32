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

/*
 * Process creation compatible with MSVCRT's spawnve():
 *
 * - the command line is argv[] joined with spaces (the caller has
 *   already quoted the arguments), argv[0] included;
 * - the file descriptor table is passed to the child in
 *   STARTUPINFO.lpReserved2, in the format MSVCRT uses:  an int count,
 *   count flag bytes, then count HANDLEs.  Children built with MSVCRT
 *   pick this up themselves, children built with Open Watcom do so in
 *   bb_watcom_inherit_fds().
 */
#define FD_FOPEN   0x01
#define FD_FPIPE   0x08
#define FD_FAPPEND 0x20
#define FD_FDEV    0x40
#define FD_FTEXT   0x80
#define MAX_INHERIT_FDS 256

static int win_error_to_errno(DWORD err)
{
	switch (err) {
	case ERROR_FILE_NOT_FOUND:
	case ERROR_PATH_NOT_FOUND:
	case ERROR_INVALID_DRIVE:
	case ERROR_BAD_PATHNAME:
		return ENOENT;
	case ERROR_ACCESS_DENIED:
		return EACCES;
	case ERROR_BAD_EXE_FORMAT:
	case ERROR_EXE_MARKED_INVALID:
		return ENOEXEC;
	case ERROR_NOT_ENOUGH_MEMORY:
	case ERROR_OUTOFMEMORY:
		return ENOMEM;
	case ERROR_FILENAME_EXCED_RANGE:
		return E2BIG;
	}
	return EINVAL;
}

static HANDLE fd_handle(int fd)
{
	HANDLE h = (HANDLE)_get_osfhandle(fd);
	DWORD flags;

	if (h == INVALID_HANDLE_VALUE || h == NULL)
		return INVALID_HANDLE_VALUE;
	/* only pass handles the child can actually inherit */
	if (!GetHandleInformation(h, &flags) || !(flags & HANDLE_FLAG_INHERIT))
		return INVALID_HANDLE_VALUE;
	return h;
}

intptr_t bb_watcom_spawnve(int mode, const char *path,
		char *const *argv, char *const *envp)
{
	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	char *cmdline, *envblock = NULL, *p;
	unsigned char *fdinfo;
	size_t len;
	int i, count;
	DWORD creation = 0;
	BOOL ok;

	/* command line */
	len = 1;
	for (i = 0; argv[i]; i++)
		len += strlen(argv[i]) + 1;
	cmdline = xmalloc(len);
	p = cmdline;
	for (i = 0; argv[i]; i++) {
		if (i)
			*p++ = ' ';
		p = stpcpy(p, argv[i]);
	}
	*p = '\0';

	/* environment block: "a=b\0c=d\0\0" */
	if (envp) {
		len = 1;
		for (i = 0; envp[i]; i++)
			len += strlen(envp[i]) + 1;
		envblock = p = xmalloc(len + 1);
		for (i = 0; envp[i]; i++)
			p = stpcpy(p, envp[i]) + 1;
		*p++ = '\0';
		*p = '\0';
	}

	/* file descriptor table */
	for (count = MAX_INHERIT_FDS; count > 0; count--)
		if (fd_handle(count - 1) != INVALID_HANDLE_VALUE)
			break;
	if (count < 3)
		count = 3;
	len = sizeof(int) + count * (1 + sizeof(HANDLE));
	fdinfo = xzalloc(len);
	memcpy(fdinfo, &count, sizeof(int));
	for (i = 0; i < count; i++) {
		HANDLE h = fd_handle(i);
		unsigned char flags = 0;

		if (h != INVALID_HANDLE_VALUE) {
			DWORD type = GetFileType(h);
			flags = FD_FOPEN;
			if (type == FILE_TYPE_PIPE)
				flags |= FD_FPIPE;
			else if (type == FILE_TYPE_CHAR)
				flags |= FD_FDEV;
			if (setmode(i, O_BINARY) == O_TEXT) {
				setmode(i, O_TEXT);
				flags |= FD_FTEXT;
			}
		}
		fdinfo[sizeof(int) + i] = flags;
		memcpy(fdinfo + sizeof(int) + count + i * sizeof(HANDLE),
				&h, sizeof(HANDLE));
	}

	memset(&si, 0, sizeof(si));
	si.cb = sizeof(si);
	si.cbReserved2 = (WORD)len;
	si.lpReserved2 = (LPBYTE)fdinfo;
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdInput = (HANDLE)_get_osfhandle(0);
	si.hStdOutput = (HANDLE)_get_osfhandle(1);
	si.hStdError = (HANDLE)_get_osfhandle(2);

	if (mode == P_DETACH)
		creation |= DETACHED_PROCESS;

	ok = CreateProcessA(path, cmdline, NULL, NULL, TRUE, creation,
				envblock, NULL, &si, &pi);
	if (!ok)
		errno = win_error_to_errno(GetLastError());
	free(cmdline);
	free(envblock);
	free(fdinfo);
	if (!ok)
		return -1;

	CloseHandle(pi.hThread);
	if (mode == P_NOWAIT || mode == P_NOWAITO)
		return (intptr_t)pi.hProcess;
	if (mode == P_DETACH) {
		CloseHandle(pi.hProcess);
		return 0;
	}
	{
		/* P_WAIT and P_OVERLAY */
		DWORD code = 0;
		WaitForSingleObject(pi.hProcess, INFINITE);
		GetExitCodeProcess(pi.hProcess, &code);
		CloseHandle(pi.hProcess);
		if (mode == P_OVERLAY)
			exit(code);
		return code;
	}
}

/* Open Watcom wants an offset after the zone name in TZ, and takes US
 * Eastern time when there isn't one:  make TZ=UTC mean UTC0. */
void bb_watcom_fix_tz(void)
{
	const char *tz = getenv("TZ");

	if (tz && *tz && !strpbrk(tz, "0123456789"))
		putenv(xasprintf("TZ=%s0", tz));
	tzset();
}

/* Recreate the file descriptors (>= 3) a parent passed in lpReserved2 */
void bb_watcom_inherit_fds(void)
{
	STARTUPINFOA si;
	unsigned char *info;
	int count, fd;

	/* binmode.obj sets the default for files we open, but the
	 * standard streams are set up before it takes effect */
	setmode(0, O_BINARY);
	setmode(1, O_BINARY);
	setmode(2, O_BINARY);

	GetStartupInfoA(&si);
	if (!si.lpReserved2 || si.cbReserved2 < sizeof(int))
		return;
	info = si.lpReserved2;
	memcpy(&count, info, sizeof(int));
	if (count <= 3 || count > MAX_INHERIT_FDS * 8
	 || si.cbReserved2 < sizeof(int) + count * (1 + sizeof(HANDLE)))
		return;

	for (fd = 3; fd < count; fd++) {
		unsigned char flags = info[sizeof(int) + fd];
		HANDLE h;
		int newfd;

		memcpy(&h, info + sizeof(int) + count + fd * sizeof(HANDLE),
				sizeof(HANDLE));
		if (!(flags & FD_FOPEN) || h == INVALID_HANDLE_VALUE || h == NULL)
			continue;
		if ((HANDLE)_get_osfhandle(fd) != INVALID_HANDLE_VALUE)
			continue; /* already in use */
		/* MSVCRT doesn't say which way the handle goes: allow both */
		newfd = _open_osfhandle((intptr_t)h, O_RDWR |
				((flags & FD_FTEXT) ? O_TEXT : O_BINARY) |
				((flags & FD_FAPPEND) ? O_APPEND : 0));
		if (newfd < 0 || newfd == fd)
			continue;
		dup2(newfd, fd);
		close(newfd);
	}
}

/*
 * Open Watcom's startup code splits the command line differently from
 * MSVCRT:  it sets argv[0] to the module's path rather than the name we
 * were run as (busybox needs that, e.g. "sh" when a shell spawns a
 * subshell), mishandles backslashes before a double quote and drops
 * empty arguments.  Split the command line again with MSVCRT's rules,
 * which are what busybox's own spawn code (quote_arg()) and other
 * programs such as GNU make expect.
 */
char **bb_watcom_argv(int *argcp, char **argv)
{
	const char *cmd = GetCommandLineA();
	char **nargv;
	char *buf, *d;
	int argc = 0;

	if (!cmd)
		return argv;

	/* each argument needs at most its own length plus a NUL, and
	 * there are at most strlen(cmd)/2 + 1 of them */
	buf = d = xmalloc(2 * strlen(cmd) + 2);
	nargv = xzalloc((strlen(cmd) / 2 + 2) * sizeof(*nargv));

	while (*cmd == ' ' || *cmd == '\t')
		cmd++;

	/* argv[0]:  up to the first blank or, if quoted, the closing
	 * quote;  backslashes are not special */
	nargv[argc++] = d;
	if (*cmd == '"') {
		for (cmd++; *cmd && *cmd != '"'; )
			*d++ = *cmd++;
		if (*cmd)
			cmd++;
	} else {
		while (*cmd && *cmd != ' ' && *cmd != '\t')
			*d++ = *cmd++;
	}
	*d++ = '\0';

	for (;;) {
		int inquote = 0;

		while (*cmd == ' ' || *cmd == '\t')
			cmd++;
		if (!*cmd)
			break;

		nargv[argc++] = d;
		while (*cmd) {
			if (!inquote && (*cmd == ' ' || *cmd == '\t'))
				break;
			if (*cmd == '\\') {
				int n = 0;

				while (*cmd == '\\') {
					cmd++;
					n++;
				}
				if (*cmd == '"') {
					/* 2n backslashes + quote:  n backslashes,
					 * and the quote is special;  2n+1:  n
					 * backslashes and a literal quote */
					memset(d, '\\', n / 2);
					d += n / 2;
					if (n & 1)
						*d++ = *cmd++;
				} else {
					memset(d, '\\', n);
					d += n;
				}
			} else if (*cmd == '"') {
				cmd++;
				if (inquote && *cmd == '"')
					/* "" in a quoted string is a literal quote */
					*d++ = *cmd++;
				else
					inquote = !inquote;
			} else {
				*d++ = *cmd++;
			}
		}
		*d++ = '\0';
	}
	nargv[argc] = NULL;
	*argcp = argc;
	return nargv;
}

/* --- MSVCRT style text mode reads (see watcom_win32.h) --- */

#undef read

#define TEXT_FDS 64
static struct {
	HANDLE h;	/* the handle the descriptor had when marked */
	int pending;	/* a byte read ahead after a CR, or -1 */
} text_fd[TEXT_FDS];

static int is_text_fd(int fd)
{
	if (fd < 0 || fd >= TEXT_FDS || !text_fd[fd].h)
		return 0;
	if ((HANDLE)_get_osfhandle(fd) != text_fd[fd].h) {
		/* closed behind our back (fclose()), and reused */
		text_fd[fd].h = NULL;
		return 0;
	}
	return 1;
}

void bb_watcom_forget_fd(int fd)
{
	if (fd >= 0 && fd < TEXT_FDS)
		text_fd[fd].h = NULL;
}

#undef _setmode
int bb_watcom_setmode(int fd, int mode)
{
	int old = is_text_fd(fd) ? O_TEXT : O_BINARY;

	if (setmode(fd, O_BINARY) == -1)
		return -1;
	if (fd >= 0 && fd < TEXT_FDS) {
		text_fd[fd].h = (mode & O_TEXT) ? (HANDLE)_get_osfhandle(fd) : NULL;
		text_fd[fd].pending = -1;
	}
	return old;
}

int bb_watcom_read(int fd, void *buf, unsigned count)
{
	char *b = buf;
	int n = 0, r, i, j;
	unsigned char c;

	if (!is_text_fd(fd) || count == 0)
		return read(fd, buf, count);
	if (text_fd[fd].pending >= 0) {
		b[n++] = (char)text_fd[fd].pending;
		text_fd[fd].pending = -1;
	}
	if ((unsigned)n < count) {
		r = read(fd, b + n, count - n);
		if (r < 0 && n == 0)
			return r;
		if (r > 0)
			n += r;
	}
	for (i = j = 0; i < n; i++) {
		if (b[i] == '\r') {
			if (i + 1 < n) {
				if (b[i + 1] == '\n')
					continue;	/* CR LF:  keep the LF */
			} else if (read(fd, &c, 1) == 1) {
				if (c == '\n') {
					b[j++] = '\n';
					continue;
				}
				text_fd[fd].pending = c;
			}
		}
		b[j++] = b[i];
	}
	return j;
}

/* dirname(), with '/' or '\\' as separators and an optional drive */
#define IS_SEP(c) ((c) == '/' || (c) == '\\')
char *bb_watcom_dirname(char *path)
{
	static char dot[] = ".";
	char *start, *p;

	if (!path || !*path)
		return dot;
	start = path;
	if (isalpha((unsigned char)path[0]) && path[1] == ':')
		start += 2;
	p = start + strlen(start);
	while (p > start + 1 && IS_SEP(p[-1]))	/* trailing separators */
		p--;
	while (p > start && !IS_SEP(p[-1]))	/* the last component */
		p--;
	if (p == start) {			/* no directory in it */
		if (start == path)
			return dot;
		if (!*start)			/* C: */
			return path;
		start[0] = '.';			/* C:file -> C:. */
		start[1] = '\0';
		return path;
	}
	while (p > start + 1 && IS_SEP(p[-1]))
		p--;
	*p = '\0';
	return path;
}
