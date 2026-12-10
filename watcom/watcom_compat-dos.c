/*
 * Functions missing from the Open Watcom DOS C library, for busybox
 * built for the DOS/4GW extender.  See include/watcom_dos.h.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#include "watcom_dos.h"
#include <stdarg.h>
#include <ctype.h>
#include <conio.h>
#include <utime.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <termios.h>
#include <pwd.h>
#include <grp.h>
#include <dos.h>
#include <sys/utsname.h>
#include <sys/times.h>
#include <sched.h>
#include <net/if.h>

#undef stat
#undef lstat
#undef fstat
/* the real functions, which the wrappers below use */
#undef close
#undef dup
#undef dup2
#undef exit
#undef _exit
#undef execv
#undef execve
#undef execvp
#undef chdir
#undef vfork

static int same_path(const char *a, const char *b);

/* vfork() emulation:  the "child" can vfork() again (up to VFORK_MAX
 * levels);  descriptors 0..SAVE_NFD-1 are saved out of the way, at
 * SAVE_BASE and up. */
#define VFORK_MAX 8
#define SAVE_NFD  20
#define SAVE_BASE 60

static int nosys(void)
{
	errno = ENOSYS;
	return -1;
}

/* Files are opened in binary mode (binmode.obj is linked in), as
 * busybox expects, and so are stdin, stdout and stderr, except on the
 * console, which needs text mode to get CR LF line ends.  argv[0] is the full path of the program, in upper case and
 * with backslashes:  make "C:\\BIN\\LS.EXE" into "c:/bin/ls" so that
 * the applet is found. */
const char *bb_dos_exe = "busybox.exe";

/* Arguments passed in a file by spawn_self():  --bb-args=FILE */
static void args_from_file(int *argcp, char ***argvp)
{
	char **argv = *argvp;
	char *buf, *p, **nargv;
	long size;
	int fd, n;

	fd = open(argv[1] + 10, O_RDONLY | O_BINARY);
	if (fd < 0)
		return;
	size = lseek(fd, 0, SEEK_END);
	lseek(fd, 0, SEEK_SET);
	buf = malloc(size + 1);
	if (!buf || read(fd, buf, size) != size) {
		close(fd);
		free(buf);
		return;
	}
	close(fd);
	buf[size] = '\0';
	for (n = 0, p = buf; p < buf + size; p += strlen(p) + 1)
		n++;
	nargv = malloc((n + 2) * sizeof(*nargv));
	if (!nargv)
		return;
	nargv[0] = argv[0];
	for (n = 1, p = buf; p < buf + size; p += strlen(p) + 1)
		nargv[n++] = p;
	nargv[n] = NULL;
	*argcp = n;
	*argvp = nargv;
}

void bb_dos_init(int *argcp, char ***argvp)
{
	char **argv;
	char *s;
	int fd;

	/* binmode.obj doesn't change the standard handles */
	for (fd = 0; fd <= 2; fd++)
		setmode(fd, isatty(fd) ? O_TEXT : O_BINARY);
	if (*argcp == 2 && strncmp((*argvp)[1], "--bb-args=", 10) == 0)
		args_from_file(argcp, argvp);
	argv = *argvp;
	if (argv[0])
		bb_dos_exe = strdup(argv[0]);
	/* OW assumes US Eastern time without TZ, or with a TZ that has no
	 * offset (TZ=UTC):  take the DOS clock to be UTC instead, unless
	 * told otherwise */
	s = getenv("TZ");
	if (!s || !*s)
		putenv((char *)"TZ=UTC0");
	else if (!strpbrk(s, "0123456789"))
		putenv(xasprintf("TZ=%s0", s));
	tzset();
	/* COMMAND.COM can't redirect stderr:  BB_STDERR=FILE does */
	s = getenv("BB_STDERR");
	if (s && *s) {
		fd = open(s, O_WRONLY | O_CREAT | O_APPEND | O_TEXT, 0666);
		if (fd >= 0) {
			dup2(fd, STDERR_FILENO);
			close(fd);
		}
	}
	if (!argv[0])
		return;
	for (s = argv[0]; *s; s++) {
		*s = tolower((unsigned char)*s);
		if (*s == '\\')
			*s = '/';
	}
	s = strrchr(argv[0], '.');
	if (s && !strchr(s, '/') && (strcmp(s, ".exe") == 0 || strcmp(s, ".com") == 0))
		*s = '\0';
}

/* --- temporary file names --- */

static void dos_template(char *template)
{
	size_t len = strlen(template);
	char *base = template + len;

	while (base > template && base[-1] != '/' && base[-1] != '\\'
	 && base[-1] != ':')
		base--;
	len -= base - template;
	if (len < 6 || strcmp(template + strlen(template) - 6, "XXXXXX") != 0)
		return;	/* not a template:  mktemp() rejects it */
	if (len >= 10)
		strcpy(base, "XXXXXX.TMP");
	else
		strcpy(base, "XXXXXX");
}

/* fill in the XXXXXX with a name that doesn't exist yet */
static char *fill_template(char *template)
{
	static const char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
	static unsigned long counter;
	char *x = strstr(template, "XXXXXX");
	int tries;

	if (!x) {
		errno = EINVAL;
		template[0] = '\0';
		return template;
	}
	for (tries = 0; tries < 1000; tries++) {
		struct stat st;
		unsigned long v = (unsigned long)time(NULL) * 7919ul
				+ clock() + counter++ * 104729ul;
		int i;

		for (i = 0; i < 6; i++) {
			x[i] = chars[v % 36];
			v /= 36;
		}
		if (stat(template, &st) != 0 && errno == ENOENT)
			return template;
		memcpy(x, "XXXXXX", 6);
	}
	errno = EEXIST;
	template[0] = '\0';
	return template;
}

char *bb_dos_mktemp(char *template)
{
	dos_template(template);
	return fill_template(template);
}

int bb_dos_mkstemp(char *template)
{
	char *save;
	int tries;

	dos_template(template);
	save = strdup(template);
	if (!save) {
		errno = ENOMEM;
		return -1;
	}
	for (tries = 0; tries < 100; tries++) {
		int fd;

		strcpy(template, save);
		if (!*fill_template(template))
			break;
		fd = open(template, O_RDWR | O_CREAT | O_EXCL | O_BINARY, 0600);
		if (fd >= 0 || errno != EEXIST) {
			free(save);
			return fd;
		}
	}
	free(save);
	return -1;
}

/* --- file descriptors, and temporary files in place of pipes --- */

/* A temporary file and the descriptors open for it:  it's deleted when
 * the last one is closed.  For a pipe, the descriptors are marked as
 * read or write ends. */
#define TMP_MAXFD 16
struct tmpfile {
	struct tmpfile *next;
	int is_pipe;
	int nfd;
	int fd[TMP_MAXFD];
	char is_write[TMP_MAXFD];
	char name[1];
};
static struct tmpfile *tmpfiles;

static struct tmpfile *tmp_of(int fd, int *idx)
{
	struct tmpfile *t;
	int i;

	for (t = tmpfiles; t; t = t->next)
		for (i = 0; i < t->nfd; i++)
			if (t->fd[i] == fd) {
				if (idx)
					*idx = i;
				return t;
			}
	return NULL;
}

static void tmp_add(struct tmpfile *t, int fd, int is_write)
{
	if (t->nfd < TMP_MAXFD) {
		t->fd[t->nfd] = fd;
		t->is_write[t->nfd] = is_write;
		t->nfd++;
	}
}

static void remove_tmpfiles(void)
{
	struct tmpfile *t;
	int i;

	for (t = tmpfiles; t; t = t->next) {
		for (i = 0; i < t->nfd; i++)
			close(t->fd[i]);
		unlink(t->name);
	}
}

static struct tmpfile *new_tmpfile(void)
{
	const char *dir = getenv("TMP");
	struct tmpfile *t;
	size_t len;
	int tries;

	if (!dir || !*dir)
		dir = getenv("TEMP");
	if (!dir || !*dir)
		dir = ".";
	len = strlen(dir);
	t = calloc(1, sizeof(*t) + len + 14);
	if (!t) {
		errno = ENOMEM;
		return NULL;
	}
	for (tries = 0; tries < 100; tries++) {
		static unsigned n;
		int fd;

		sprintf(t->name, "%s%sBB%06X.TMP", dir,
			(dir[len - 1] == '/' || dir[len - 1] == '\\'
				|| dir[len - 1] == ':') ? "" : "/",
			(unsigned)(time(NULL) + clock() + n++) & 0xffffff);
		fd = open(t->name, O_RDWR | O_CREAT | O_EXCL | O_BINARY, 0600);
		if (fd >= 0) {
			if (!tmpfiles)
				atexit(remove_tmpfiles);
			tmp_add(t, fd, 1);
			t->next = tmpfiles;
			tmpfiles = t;
			return t;
		}
		if (errno != EEXIST)
			break;
	}
	free(t);
	return NULL;
}

int bb_dos_tmpfd(void)
{
	struct tmpfile *t = new_tmpfile();
	return t ? t->fd[0] : -1;
}

int pipe(int fd[2])
{
	struct tmpfile *t = new_tmpfile();
	int rd, wr;

	if (!t)
		return -1;
	/* As with a real pipe, the read end gets the lower descriptor:
	 * callers may have closed 0 to get the read end there. */
	close(t->fd[0]);
	t->nfd = 0;
	rd = open(t->name, O_RDONLY | O_BINARY);
	wr = rd < 0 ? -1 : open(t->name, O_WRONLY | O_BINARY);
	if (wr < 0) {
		if (rd >= 0)
			close(rd);
		unlink(t->name);
		tmpfiles = t->next;	/* new_tmpfile() put it first */
		free(t);
		return -1;
	}
	t->is_pipe = 1;
	tmp_add(t, rd, 0);
	tmp_add(t, wr, 1);
	fd[0] = rd;
	fd[1] = wr;
	return 0;
}

/* Without SHARE, each open file keeps its own idea of the file's
 * size, so a read end opened before anything was written would see an
 * empty file:  once the writing is done, open the read ends afresh. */
static void reopen_read_ends(struct tmpfile *t)
{
	int i;

	for (i = 0; i < t->nfd; i++) {
		int fd;

		if (t->is_write[i])
			continue;
		fd = open(t->name, O_RDONLY | O_BINARY);
		if (fd >= 0) {
			if (dup2(fd, t->fd[i]) != 0)
				;	/* keep the old one */
			close(fd);
		}
	}
}

/* fd has been closed:  forget it, and remove its file when it was the
 * last descriptor of a temporary file */
static int forget_fd(int fd, int r);

int bb_dos_close(int fd)
{
	return forget_fd(fd, close(fd));
}

#undef fclose
int bb_dos_fclose(FILE *fp)
{
	int fd = fp ? fileno(fp) : -1;

	return forget_fd(fd, fclose(fp));
}

static int forget_fd(int fd, int r)
{
	struct tmpfile **pp, *t;
	int i, was_write, writers;

	for (pp = &tmpfiles; (t = *pp) != NULL; pp = &t->next) {
		for (i = 0; i < t->nfd; i++)
			if (t->fd[i] == fd)
				goto found;
	}
	return r;
 found:
	was_write = t->is_write[i];
	t->nfd--;
	t->fd[i] = t->fd[t->nfd];
	t->is_write[i] = t->is_write[t->nfd];
	if (t->nfd == 0) {
		*pp = t->next;
		unlink(t->name);
		free(t);
		return r;
	}
	if (t->is_pipe && was_write) {
		for (writers = i = 0; i < t->nfd; i++)
			writers += t->is_write[i];
		if (!writers)
			reopen_read_ends(t);
	}
	return r;
}

int bb_dos_dup(int fd)
{
	struct tmpfile *t;
	int i, n = dup(fd);

	if (n >= 0 && (t = tmp_of(fd, &i)) != NULL)
		tmp_add(t, n, t->is_write[i]);
	return n;
}

/* OW's DOS dup2() returns 0, not the new descriptor, on success */
int bb_dos_dup2(int fd, int fd2)
{
	struct tmpfile *t;
	int i, check;

	if (fd == fd2)
		return fcntl(fd, F_GETFD) < 0 ? -1 : fd2;
	check = dup(fd);
	if (check < 0)
		return -1;	/* fd isn't open:  leave fd2 alone */
	close(check);
	if (tmp_of(fd2, NULL))
		bb_dos_close(fd2);
	if (dup2(fd, fd2) != 0)
		return -1;
	t = tmp_of(fd, &i);
	if (t)
		tmp_add(t, fd2, t->is_write[i]);
	return fd2;
}

/* --- signals --- */

#undef signal
#undef raise

/* handlers of the signals DOS doesn't know */
static sighandler_t handlers[NSIG];
static sigset_t blocked;

sighandler_t bb_dos_signal(int sig, sighandler_t handler)
{
	sighandler_t old;

	if (sig <= 0 || sig >= NSIG || sig == SIGKILL || sig == SIGSTOP) {
		errno = EINVAL;
		return SIG_ERR;
	}
	if (sig <= _SIGMAX)
		return signal(sig, handler);
	old = handlers[sig];
	handlers[sig] = handler;
	return old ? old : SIG_DFL;
}

int bb_dos_raise(int sig)
{
	sighandler_t h;

	if (sig <= 0 || sig >= NSIG) {
		errno = EINVAL;
		return -1;
	}
	if (sig <= _SIGMAX)
		return raise(sig);
	h = handlers[sig];
	if (h == SIG_IGN)
		return 0;
	if (h == NULL || h == SIG_DFL) {
		switch (sig) {
		case SIGCHLD: case SIGCONT: case SIGURG: case SIGWINCH:
		case SIGTSTP: case SIGTTIN: case SIGTTOU: case SIGSTOP:
			return 0;	/* ignored, or nothing to stop */
		}
		fflush(NULL);
		_exit(128 + sig);
	}
	h(sig);
	return 0;
}

int sigaction(int sig, const struct sigaction *act, struct sigaction *old)
{
	sighandler_t prev;

	if (!act) {
		/* query:  set and restore */
		prev = bb_dos_signal(sig, SIG_DFL);
		if (prev == SIG_ERR)
			return -1;
		bb_dos_signal(sig, prev);
	} else {
		prev = bb_dos_signal(sig, act->sa_handler);
		if (prev == SIG_ERR)
			return -1;
	}
	if (old) {
		memset(old, 0, sizeof(*old));
		old->sa_handler = prev;
	}
	return 0;
}

/* Nothing interrupts us asynchronously except Ctrl-C/Ctrl-Break,
 * so blocking is only recorded. */
int sigprocmask(int how, const sigset_t *set, sigset_t *old)
{
	if (old)
		*old = blocked;
	if (set) {
		switch (how) {
		case SIG_BLOCK:   blocked |= *set;  break;
		case SIG_UNBLOCK: blocked &= ~*set; break;
		case SIG_SETMASK: blocked = *set;   break;
		default:
			errno = EINVAL;
			return -1;
		}
	}
	return 0;
}

int sigsuspend(const sigset_t *mask)
{
	(void)mask;
	errno = EINTR;
	return -1;
}

int kill(pid_t pid, int sig)
{
	if (pid != 0 && pid != getpid() && pid != -getpid()) {
		errno = ESRCH;
		return -1;
	}
	return sig ? bb_dos_raise(sig) : 0;
}

int killpg(pid_t pgrp, int sig)
{
	return kill(pgrp, sig);
}

unsigned alarm(unsigned seconds)
{
	(void)seconds;
	return 0;
}

int pause(void)
{
	errno = EINTR;
	return -1;
}

/* --- processes:  see include/watcom_dos.h --- */

pid_t fork(void)
{
	return nosys();
}

/* Run a program to completion:  real mode INT 22h (the terminate
 * address) is changed by DOS when a child runs, which DOS/32A warns
 * about when we exit, so put it back.  (The DOS extenders map the
 * first megabyte, and so the real mode interrupt vector table, at the
 * same linear addresses.) */
static int do_spawn(const char *path, const char *const *argv,
		const char *const *envp)
{
	volatile unsigned long *int22 = (volatile unsigned long *)(0x22 * 4);
	unsigned long save_int22 = *int22;
	int r;

	fflush(NULL);
	r = spawnve(P_WAIT, path, argv, envp);
	*int22 = save_int22;
	return r;
}

int bb_dos_spawn_redir(int in_fd, int out_fd, const char *path,
		const char *const *argv)
{
	int save_in, save_out, r;

	save_in = dup(STDIN_FILENO);
	save_out = dup(STDOUT_FILENO);
	if (save_in < 0 || save_out < 0
	 || dup2(in_fd, STDIN_FILENO) != 0 || dup2(out_fd, STDOUT_FILENO) != 0) {
		r = -1;
	} else {
		/* the child gets binary mode stdin/stdout */
		setmode(STDIN_FILENO, O_BINARY);
		setmode(STDOUT_FILENO, O_BINARY);
		r = do_spawn(path, argv, (const char *const *)environ);
	}
	if (save_in >= 0) {
		dup2(save_in, STDIN_FILENO);
		close(save_in);
	}
	if (save_out >= 0) {
		dup2(save_out, STDOUT_FILENO);
		close(save_out);
	}
	if (r < 0)
		return -1;
	return (r & 0xff) << 8;
}

struct vfork_ctx {
	jmp_buf jb;
	pid_t pid;
	int status;
	char saved[SAVE_NFD];
	char cwd[_MAX_PATH];
};
static struct vfork_ctx vfork_ctx[VFORK_MAX];
static int vfork_depth;
static pid_t next_pid = 1000;

/* exit statuses not yet collected by waitpid() */
#define MAX_ZOMBIES 64
static struct zombie {
	pid_t pid;
	int status;
} zombies[MAX_ZOMBIES];
static int nzombies;

static int handles_grown;

jmp_buf *bb_dos_vfork_begin(void)
{
	struct vfork_ctx *c;
	int fd, base;

	if (!handles_grown) {
		/* Room for the descriptors that vfork() saves.  Only when
		 * needed:  DOSBox-X doesn't give back the memory for a
		 * bigger handle table, and runs out after a few hundred
		 * programs that ask for one. */
		_grow_handles(SAVE_BASE + VFORK_MAX * SAVE_NFD + 10);
		handles_grown = 1;
	}
	if (vfork_depth >= VFORK_MAX) {
		static const char msg[] = "vfork: too deeply nested\r\n";
		write(STDERR_FILENO, msg, sizeof(msg) - 1);
		_exit(127);
	}
	fflush(NULL);
	base = SAVE_BASE + vfork_depth * SAVE_NFD;
	c = &vfork_ctx[vfork_depth++];
	c->pid = next_pid++;
	c->status = 0;
	for (fd = 0; fd < SAVE_NFD; fd++)
		c->saved[fd] = bb_dos_dup2(fd, base + fd) == base + fd;
	/* The current directory (and drive) belong to DOS, not to the
	 * program:  a cd in the "child", or in a program it runs, would
	 * stick.  Put it back in bb_dos_vfork_end(). */
	if (!getcwd(c->cwd, sizeof(c->cwd)))
		c->cwd[0] = '\0';
	return &c->jb;
}

pid_t bb_dos_vfork_end(void)
{
	struct vfork_ctx *c = &vfork_ctx[vfork_depth - 1];
	int fd, base = SAVE_BASE + (vfork_depth - 1) * SAVE_NFD;

	fflush(NULL);
	for (fd = 0; fd < SAVE_NFD; fd++) {
		if (c->saved[fd]) {
			bb_dos_dup2(base + fd, fd);
			bb_dos_close(base + fd);
		} else {
			bb_dos_close(fd);
		}
	}
	for (fd = 0; fd <= 2; fd++)
		setmode(fd, isatty(fd) ? O_TEXT : O_BINARY);
	if (c->cwd[0])
		bb_dos_chdir(c->cwd);
	vfork_depth--;
	if (nzombies < MAX_ZOMBIES) {
		zombies[nzombies].pid = c->pid;
		zombies[nzombies].status = c->status;
		nzombies++;
	}
	return c->pid;
}

/* the vfork() "child" is done:  back to the "parent" */
static void vfork_child_done(int status)
{
	struct vfork_ctx *c = &vfork_ctx[vfork_depth - 1];

	c->status = status;
	longjmp(c->jb, 1);
}

void bb_dos__exit(int status)
{
	if (vfork_depth)
		vfork_child_done((status & 0xff) << 8);
	remove_tmpfiles();	/* _exit() doesn't run atexit() handlers */
	_exit(status);
}

void bb_dos_exit(int status)
{
	if (vfork_depth) {
		fflush(NULL);
		vfork_child_done((status & 0xff) << 8);
	}
	exit(status);
}

pid_t waitpid(pid_t pid, int *status, int options)
{
	int i;

	(void)options;
	for (i = 0; i < nzombies; i++) {
		if (pid <= 0 || zombies[i].pid == pid) {
			pid = zombies[i].pid;
			if (status)
				*status = zombies[i].status;
			zombies[i] = zombies[--nzombies];
			return pid;
		}
	}
	errno = ECHILD;
	return -1;
}

pid_t wait3(int *status, int options, void *rusage)
{
	(void)rusage;
	return waitpid(-1, status, options);
}

pid_t wait4(pid_t pid, int *status, int options, void *rusage)
{
	(void)rusage;
	return waitpid(pid, status, options);
}

pid_t wait(int *status)
{
	return waitpid(-1, status, 0);
}

/* -- exec -- */

static int has_ext(const char *name, const char *ext)
{
	size_t n = strlen(name), e = strlen(ext);
	return n > e && stricmp(name + n - e, ext) == 0;
}

static int is_file(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static int is_script(const char *path)
{
	char buf[2];
	int fd = open(path, O_RDONLY | O_BINARY);
	int r = 0;

	if (fd >= 0) {
		r = read(fd, buf, 2) == 2 && buf[0] == '#' && buf[1] == '!';
		close(fd);
	}
	return r;
}

/* Try DIR/NAME, DIR/NAME.COM, .EXE and .BAT (DIR may be empty):  NAME
 * itself only if it's a program or a #! script.  The result is in buf. */
static int try_dir(char *buf, const char *dir, size_t dlen, const char *name)
{
	static const char *const exts[] = { "", ".com", ".exe", ".bat" };
	size_t len = strlen(name);
	unsigned i;

	memcpy(buf, dir, dlen);
	if (dlen && buf[dlen - 1] != '/' && buf[dlen - 1] != '\\'
	 && buf[dlen - 1] != ':')
		buf[dlen++] = '/';
	for (i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
		strcpy(buf + dlen, name);
		strcpy(buf + dlen + len, exts[i]);
		if (!is_file(buf))
			continue;
		if (i == 0 && !has_ext(buf, ".com") && !has_ext(buf, ".exe")
		 && !has_ext(buf, ".bat") && !is_script(buf))
			continue;
		return 1;
	}
	return 0;
}

/* Find the program to run, in the current directory and then on the
 * PATH, or only where NAME says if it has a directory part.  Returns a
 * malloced path. */
char *bb_dos_program_path(const char *path)
{
	char *buf = malloc(strlen(path) + 8);

	if (buf && try_dir(buf, "", 0, path))
		return buf;
	free(buf);
	return NULL;
}

void bb_dos_fix_pathvar(char *p)
{
	while (*p) {
		/* at the start of an element:  skip the drive */
		if (isalpha((unsigned char)p[0]) && p[1] == ':')
			p += 2;
		while (*p && *p != ':' && *p != ';')
			p++;
		if (*p)
			*p++ = ';';
	}
}

static char *find_program(const char *name, int search)
{
	const char *path = NULL, *p;
	char *buf;

	if (search && !strpbrk(name, "/\\:"))
		path = getenv("PATH");
	buf = malloc(strlen(name) + (path ? strlen(path) : 0) + 8);
	if (!buf)
		return NULL;
	if (try_dir(buf, "", 0, name))
		return buf;
	for (p = path; p && *p; ) {
		size_t dlen = strcspn(p, ";");

		if (dlen && try_dir(buf, p, dlen, name))
			return buf;
		p += dlen;
		if (*p == ';')
			p++;
	}
	free(buf);
	errno = ENOENT;
	return NULL;
}

static int is_own_exe(const char *path)
{
	return strcmp(path, "/proc/self/exe") == 0 || same_path(path, bb_dos_exe);
}

/* does an argument need quoting on a DOS command line? */
static int awkward(const char *s)
{
	return !*s || strpbrk(s, " \t\"<>|") != NULL;
}

/* Run our own busybox.exe with the applet name argv0 and the arguments
 * argv[1..]:  through a file when they won't fit on the command line */
static int spawn_self(const char *argv0, char *const argv[],
		const char *const *envp)
{
	const char *args[64];
	const char *applet = argv0 + strlen(argv0);
	char applet_buf[16];
	size_t len = 0;
	int n = 0, i, needs_file = 0, r;
	char *dot;

	/* "C:/BIN/LS.EXE" -> "ls" */
	while (applet > argv0 && applet[-1] != '/' && applet[-1] != '\\'
	 && applet[-1] != ':')
		applet--;
	snprintf(applet_buf, sizeof(applet_buf), "%s", applet);
	for (dot = applet_buf; *dot; dot++)
		*dot = tolower((unsigned char)*dot);
	dot = strrchr(applet_buf, '.');
	if (dot && (strcmp(dot, ".exe") == 0 || strcmp(dot, ".com") == 0))
		*dot = '\0';

	for (i = 1; argv[i]; i++) {
		len += strlen(argv[i]) + 1;
		if (awkward(argv[i]))
			needs_file = 1;
	}
	if (len + strlen(applet_buf) + 1 > 120 || i + 2 > 63)
		needs_file = 1;

	args[n++] = bb_dos_exe;
	if (!needs_file) {
		if (strcmp(applet_buf, "busybox") != 0)
			args[n++] = applet_buf;
		for (i = 1; argv[i]; i++)
			args[n++] = argv[i];
		args[n] = NULL;
		return do_spawn(bb_dos_exe, args, envp);
	} else {
		/* the arguments go in a file, NUL terminated:  the child
		 * reads it in bb_dos_init() */
		struct tmpfile *t = new_tmpfile();
		char *opt;
		int fd;

		if (!t)
			return -1;
		fd = t->fd[0];
		write(fd, applet_buf, strlen(applet_buf) + 1);
		for (i = 1; argv[i]; i++)
			write(fd, argv[i], strlen(argv[i]) + 1);
		opt = malloc(strlen(t->name) + 12);
		if (!opt) {
			bb_dos_close(fd);
			return -1;
		}
		sprintf(opt, "--bb-args=%s", t->name);
		/* done writing:  close it, or the child might not see it all */
		close(fd);
		t->fd[0] = open(t->name, O_RDONLY | O_BINARY);
		args[n++] = opt;
		args[n] = NULL;
		r = do_spawn(bb_dos_exe, args, envp);
		free(opt);
		if (t->fd[0] >= 0)
			bb_dos_close(t->fd[0]);
		else
			unlink(t->name);
		return r;
	}
}

/* Run another program:  quote awkward arguments the way the C
 * libraries of DOS compilers expect */
static int spawn_other(const char *path, const char *const *argv,
		const char *const *envp)
{
	const char *args[64];
	char *quoted[64];
	size_t len = 0;
	int n, r;

	for (n = 0; argv[n] && n < 63; n++) {
		const char *a = argv[n];

		quoted[n] = NULL;
		if (n && awkward(a)) {
			char *q = malloc(strlen(a) * 2 + 3), *d = q;
			if (!q)
				goto nomem;
			*d++ = '"';
			for (; *a; a++) {
				if (*a == '"')
					*d++ = '\\';
				*d++ = *a;
			}
			*d++ = '"';
			*d = '\0';
			quoted[n] = q;
			a = q;
		}
		args[n] = a;
		if (n)
			len += strlen(a) + 1;
	}
	args[n] = NULL;
	if (len > 126) {
		errno = E2BIG;
		r = -1;
	} else {
		r = do_spawn(path, args, envp);
	}
	while (n--)
		free(quoted[n]);
	return r;
 nomem:
	while (n--)
		free(quoted[n]);
	errno = ENOMEM;
	return -1;
}

/* Run a program to completion, return its wait() status or -1 */
static int run_program(const char *file, char *const argv[],
		char *const envp[], int search)
{
	const char *const *env = (const char *const *)(envp ? envp : environ);
	char *path;
	int r;

	if (is_own_exe(file))
		r = spawn_self(argv[0], argv, env);
	else {
		path = find_program(file, search);
		if (!path)
			return -1;
		if (is_own_exe(path)) {
			r = spawn_self(argv[0], argv, env);
		} else if (has_ext(path, ".bat")) {
			/* COMMAND.COM /C FILE.BAT ARGS */
			const char *args[64];
			const char *comspec = getenv("COMSPEC");
			char batpath[PATH_MAX];
			int n = 0, i;

			if (!comspec)
				comspec = "COMMAND.COM";
			args[n++] = comspec;
			args[n++] = "/c";
			/* COMMAND.COM wants backslashes */
			strcpy(batpath, path);
			for (i = 0; batpath[i]; i++)
				if (batpath[i] == '/')
					batpath[i] = '\\';
			args[n++] = batpath;
			for (i = 1; argv[i] && n < 63; i++)
				args[n++] = argv[i];
			args[n] = NULL;
			r = spawn_other(comspec, args, env);
		} else if (has_ext(path, ".com") || has_ext(path, ".exe")) {
			const char *save = argv[0];
			((const char **)argv)[0] = path;
			r = spawn_other(path, (const char *const *)argv, env);
			((const char **)argv)[0] = save;
		} else {
			/* a #! script:  busybox sh SCRIPT ARGS */
			char *args[64];
			int n = 0, i;

			args[n++] = (char *)"sh";
			args[n++] = path;
			for (i = 1; argv[i] && n < 63; i++)
				args[n++] = argv[i];
			args[n] = NULL;
			r = spawn_self("sh", args, env);
		}
		free(path);
	}
	if (r < 0)
		return -1;
	return (r & 0xff) << 8;
}

int bb_dos_execve(const char *path, char *const argv[], char *const envp[], int search)
{
	int status = run_program(path, argv, envp, search);

	if (status < 0)
		return -1;	/* as exec*() does */
	if (vfork_depth)
		vfork_child_done(status);
	/* we "became" the program:  exit with its status */
	exit(WEXITSTATUS(status));
}

int execlp(const char *file, const char *arg0, ...)
{
	const char *argv[64];
	va_list ap;
	int n = 0;

	argv[n++] = arg0;
	va_start(ap, arg0);
	while (n < 63 && (argv[n] = va_arg(ap, const char *)) != NULL)
		n++;
	va_end(ap);
	argv[n] = NULL;
	return bb_dos_execve(file, (char *const *)argv, NULL, 1);
}

int chroot(const char *path)
{
	(void)path;
	return nosys();
}

/* popen():  for "r", run the command now with its output going to a
 * temporary file and read that;  for "w", collect what is written in a
 * temporary file and run the command on it in pclose(). */
struct popen_file {
	FILE *fp;
	char *command;	/* for "w":  still to run */
	char name[L_tmpnam];
	struct popen_file *next;
};
static struct popen_file *popen_files;

FILE *popen(const char *command, const char *mode)
{
	struct popen_file *pf;
	char *cmd;

	if ((mode[0] != 'r' && mode[0] != 'w') || mode[1] != '\0') {
		errno = EINVAL;
		return NULL;
	}
	pf = calloc(1, sizeof(*pf));
	if (!pf || !tmpnam(pf->name))
		goto fail;
	if (mode[0] == 'r') {
		cmd = malloc(strlen(command) + strlen(pf->name) + 4);
		if (!cmd)
			goto fail;
		sprintf(cmd, "%s >%s", command, pf->name);
		fflush(NULL);
		system(cmd);
		free(cmd);
		pf->fp = fopen(pf->name, "r");
	} else {
		pf->command = strdup(command);
		if (!pf->command)
			goto fail;
		pf->fp = fopen(pf->name, "w");
	}
	if (!pf->fp)
		goto fail;
	pf->next = popen_files;
	popen_files = pf;
	return pf->fp;
 fail:
	if (pf) {
		free(pf->command);
		if (pf->name[0])
			unlink(pf->name);
		free(pf);
	}
	return NULL;
}

int pclose(FILE *fp)
{
	struct popen_file **pp, *pf;
	int r = 0;

	for (pp = &popen_files; (pf = *pp) != NULL; pp = &pf->next)
		if (pf->fp == fp)
			break;
	if (!pf) {
		errno = ECHILD;
		return -1;
	}
	*pp = pf->next;
	fclose(fp);
	if (pf->command) {
		char *cmd = malloc(strlen(pf->command) + strlen(pf->name) + 4);
		if (cmd) {
			sprintf(cmd, "%s <%s", pf->command, pf->name);
			fflush(NULL);
			r = system(cmd);
			free(cmd);
		} else {
			r = -1;
		}
		free(pf->command);
	}
	unlink(pf->name);
	free(pf);
	/* system() gives the exit code:  make it a wait() status */
	return r < 0 ? -1 : (r & 0xff) << 8;
}

pid_t getppid(void)		{ return 1; }
pid_t getpgrp(void)		{ return getpid(); }
pid_t getpgid(pid_t pid)	{ return pid ? pid : getpid(); }
pid_t getsid(pid_t pid)		{ return pid ? pid : getpid(); }
pid_t setsid(void)		{ return getpid(); }
int setpgid(pid_t pid, pid_t pgid) { (void)pid; (void)pgid; return 0; }
int setpgrp(void)		{ return 0; }
pid_t tcgetpgrp(int fd)		{ (void)fd; return getpid(); }
int tcsetpgrp(int fd, pid_t pgrp) { (void)fd; (void)pgrp; return 0; }
int nice(int inc)		{ (void)inc; return 0; }
int getpriority(int which, int who) { (void)which; (void)who; return 0; }
int setpriority(int which, int who, int prio)
{
	(void)which; (void)who; (void)prio;
	return 0;
}

/* --- users:  there's only root --- */

uid_t getuid(void)		{ return 0; }
uid_t geteuid(void)		{ return 0; }
gid_t getgid(void)		{ return 0; }
gid_t getegid(void)		{ return 0; }
int setuid(uid_t uid)		{ return uid ? nosys() : 0; }
int seteuid(uid_t uid)		{ return uid ? nosys() : 0; }
int setgid(gid_t gid)		{ return gid ? nosys() : 0; }
int setegid(gid_t gid)		{ return gid ? nosys() : 0; }
int setresuid(uid_t r, uid_t e, uid_t s) { return (r | e | s) ? nosys() : 0; }
int setresgid(gid_t r, gid_t e, gid_t s) { return (r | e | s) ? nosys() : 0; }
int initgroups(const char *user, gid_t group) { (void)user; (void)group; return 0; }

int getgroups(int n, gid_t *list)
{
	if (n > 0)
		list[0] = 0;
	return 1;
}

int setgroups(size_t n, const gid_t *list)
{
	(void)n; (void)list;
	return 0;
}

/* DOS files have no owner */
int chown(const char *path, uid_t uid, gid_t gid)
{
	(void)uid; (void)gid;
	return access(path, F_OK);
}

int lchown(const char *path, uid_t uid, gid_t gid)
{
	return chown(path, uid, gid);
}

int fchown(int fd, uid_t uid, gid_t gid)
{
	(void)fd; (void)uid; (void)gid;
	return 0;
}

/* DOS has only a read-only attribute, and only for files.  Leave
 * directories alone, and don't pass the file type bits:  DOSBox-X
 * keeps attributes it can't store in hidden files, and a directory
 * holding one can't be removed. */
#undef chmod
int bb_dos_chmod(const char *path, mode_t mode)
{
	struct stat st;

	if (stat(path, &st) != 0)
		return -1;
	if (S_ISDIR(st.st_mode))
		return 0;
	return chmod(path, mode & 07777);
}

int fchmod(int fd, mode_t mode)
{
	(void)fd; (void)mode;
	return 0;
}

static char root_name[] = "root";
static char root_passwd[] = "";
static char root_dir[] = "/";
static char root_shell[] = "/bin/sh";
static struct passwd root_pw = {
	root_name, root_passwd, 0, 0, root_name, root_dir, root_shell
};
static char *root_members[] = { NULL };
static struct group root_gr = { root_name, root_passwd, 0, root_members };
static int pw_done, gr_done;

struct passwd *getpwnam(const char *name)
{
	return strcmp(name, root_name) == 0 ? &root_pw : NULL;
}

struct passwd *getpwuid(uid_t uid)
{
	return uid == 0 ? &root_pw : NULL;
}

void setpwent(void)		{ pw_done = 0; }
void endpwent(void)		{ pw_done = 0; }

struct passwd *getpwent(void)
{
	if (pw_done)
		return NULL;
	pw_done = 1;
	return &root_pw;
}

/* the strings are static:  buf isn't needed */
int getpwnam_r(const char *name, struct passwd *pw, char *buf, size_t size,
		struct passwd **result)
{
	struct passwd *p = getpwnam(name);

	(void)buf; (void)size;
	if (p)
		*pw = *p;
	*result = p ? pw : NULL;
	return 0;
}

int getpwuid_r(uid_t uid, struct passwd *pw, char *buf, size_t size,
		struct passwd **result)
{
	struct passwd *p = getpwuid(uid);

	(void)buf; (void)size;
	if (p)
		*pw = *p;
	*result = p ? pw : NULL;
	return 0;
}

struct group *getgrnam(const char *name)
{
	return strcmp(name, root_name) == 0 ? &root_gr : NULL;
}

struct group *getgrgid(gid_t gid)
{
	return gid == 0 ? &root_gr : NULL;
}

void setgrent(void)		{ gr_done = 0; }
void endgrent(void)		{ gr_done = 0; }

struct group *getgrent(void)
{
	if (gr_done)
		return NULL;
	gr_done = 1;
	return &root_gr;
}

char *getlogin(void)
{
	return root_name;
}

int getlogin_r(char *buf, size_t size)
{
	if (size < sizeof(root_name))
		return ERANGE;
	strcpy(buf, root_name);
	return 0;
}

/* read a line without echo */
char *getpass(const char *prompt)
{
	static char buf[128];
	size_t n = 0;
	int c;

	fputs(prompt, stderr);
	fflush(stderr);
	while ((c = getch()) != '\r' && c != '\n' && c != EOF) {
		if (c == '\b') {
			if (n)
				n--;
		} else if (n < sizeof(buf) - 1) {
			buf[n++] = c;
		}
	}
	buf[n] = '\0';
	fputs("\r\n", stderr);
	return buf;
}

/* --- files --- */

/* DOS fails with EACCES for an existing directory, and doesn't like
 * trailing slashes */
#undef mkdir
int bb_dos_mkdir(const char *path, mode_t mode)
{
	char buf[_MAX_PATH];
	size_t len = strlen(path);
	struct stat st;

	(void)mode;
	if (len >= sizeof(buf)) {
		errno = ENAMETOOLONG;
		return -1;
	}
	strcpy(buf, path);
	while (len > 1 && (buf[len - 1] == '/' || buf[len - 1] == '\\')
	 && buf[len - 2] != ':')
		buf[--len] = '\0';
	if (mkdir(buf) == 0)
		return 0;
	if (stat(buf, &st) == 0)
		errno = EEXIST;
	return -1;
}

int bb_dos_chdir(const char *path)
{
	if (path[0] && path[1] == ':') {
		unsigned total;
		_dos_setdrive(toupper((unsigned char)path[0]) - 'A' + 1, &total);
		if (path[2] == '\0')
			return 0;
	}
	return chdir(path);
}

#undef getcwd
char *bb_dos_getcwd(char *buf, size_t size)
{
	char *p, *r = getcwd(buf, size);

	if (r)
		for (p = r; *p; p++)
			if (*p == '\\')
				*p = '/';
	return r;
}

static int same_path(const char *a, const char *b)
{
	char fa[_MAX_PATH], fb[_MAX_PATH];

	return _fullpath(fa, a, sizeof(fa)) && _fullpath(fb, b, sizeof(fb))
		&& stricmp(fa, fb) == 0;
}

#undef open
#undef fopen
const char *bb_dos_devname(const char *path)
{
	if (path && strncmp(path, "/dev/", 5) == 0) {
		if (strcmp(path + 5, "null") == 0)
			return "NUL";
		if (strcmp(path + 5, "tty") == 0 || strcmp(path + 5, "console") == 0)
			return "CON";
	}
	return path;
}

int bb_dos_open(const char *path, int flags, ...)
{
	va_list ap;
	int mode;

	va_start(ap, flags);
	mode = (flags & O_CREAT) ? va_arg(ap, int) : 0;
	va_end(ap);
	/* Reading the NUL device doesn't always give end of file (it
	 * doesn't in DOSBox):  read an empty temporary file instead. */
	if ((flags & (O_WRONLY | O_RDWR)) == 0 && path
	 && strcmp(path, "/dev/null") == 0)
		return bb_dos_tmpfd();
	return open(bb_dos_devname(path), flags, mode);
}

FILE *bb_dos_fopen(const char *path, const char *mode)
{
	if (mode[0] == 'r' && !strchr(mode, '+') && path
	 && strcmp(path, "/dev/null") == 0) {
		int fd = bb_dos_tmpfd();
		return fd < 0 ? NULL : fdopen(fd, mode);
	}
	return fopen(bb_dos_devname(path), mode);
}

#undef rename
int bb_dos_rename(const char *oldpath, const char *newpath)
{
	struct stat so, sn;

	if (rename(oldpath, newpath) == 0)
		return 0;
	if (stat(oldpath, &so) != 0 || stat(newpath, &sn) != 0)
		return -1;
	if (S_ISDIR(sn.st_mode)) {
		/* POSIX:  an empty directory may be replaced by a directory */
		if (!S_ISDIR(so.st_mode)) {
			errno = EISDIR;
			return -1;
		}
		if (rmdir(newpath) != 0)
			return -1;
	} else {
		if (S_ISDIR(so.st_mode)) {
			errno = ENOTDIR;
			return -1;
		}
		/* "foo" and "FOO" are the same file:  don't delete it */
		if (same_path(oldpath, newpath)) {
			errno = EEXIST;
			return -1;
		}
		if (unlink(newpath) != 0)
			return -1;
	}
	return rename(oldpath, newpath);
}

int link(const char *oldpath, const char *newpath)
{
	(void)oldpath; (void)newpath;
	errno = EXDEV;	/* "can't link", so callers copy instead */
	return -1;
}

int symlink(const char *target, const char *linkpath)
{
	(void)target; (void)linkpath;
	return nosys();
}

ssize_t readlink(const char *path, char *buf, size_t size)
{
	(void)buf; (void)size;
	if (access(path, F_OK) == 0)
		errno = EINVAL;	/* not a link */
	return -1;
}

int mknod(const char *path, mode_t mode, dev_t dev)
{
	(void)path; (void)mode; (void)dev;
	return nosys();
}

int mkfifo(const char *path, mode_t mode)
{
	(void)path; (void)mode;
	return nosys();
}

int fdatasync(int fd)
{
	return fsync(fd);
}

void sync(void)
{
	fflush(NULL);
}

int ftruncate(int fd, off_t length)
{
	return chsize(fd, length);
}

int truncate(const char *path, off_t length)
{
	int fd = open(path, O_WRONLY);
	int r;

	if (fd < 0)
		return -1;
	r = chsize(fd, length);
	close(fd);
	return r;
}

int fchdir(int fd)
{
	(void)fd;
	return nosys();
}

/* _fullpath() does the work;  give the result forward slashes */
char *realpath(const char *path, char *resolved)
{
	char buf[_MAX_PATH];
	char *p;

	if (access(path, F_OK) != 0)
		return NULL;
	if (!_fullpath(buf, path, sizeof(buf))) {
		errno = ENAMETOOLONG;
		return NULL;
	}
	for (p = buf; *p; p++)
		if (*p == '\\')
			*p = '/';
	if (!resolved)
		return strdup(buf);
	return strcpy(resolved, buf);
}

/* utime(), but with the right errno for a missing file:  with the long
 * file name API Open Watcom's utime() gives ENOMEM */
static int dos_utime(const char *path, struct utimbuf *ub)
{
	struct stat st;

	if (stat(path, &st) != 0)
		return -1;
	return utime(path, ub);
}

int utimes(const char *path, const struct timeval tv[2])
{
	struct utimbuf ub;

	if (!tv)
		return dos_utime(path, NULL);
	ub.actime = tv[0].tv_sec;
	ub.modtime = tv[1].tv_sec;
	return dos_utime(path, &ub);
}

int utimensat(int dirfd, const char *path, const struct timespec ts[2], int flags)
{
	struct utimbuf ub;
	struct stat st;

	(void)flags;
	if (dirfd != AT_FDCWD && path[0] != '/' && path[0] != '\\'
	 && !(path[0] && path[1] == ':')) {
		errno = ENOSYS;
		return -1;
	}
	if (!ts || (ts[0].tv_nsec == UTIME_NOW && ts[1].tv_nsec == UTIME_NOW))
		return dos_utime(path, NULL);
	if (stat(path, &st) != 0)
		return -1;
	ub.actime = ts[0].tv_nsec == UTIME_OMIT ? st.st_atime
		: ts[0].tv_nsec == UTIME_NOW ? time(NULL) : ts[0].tv_sec;
	ub.modtime = ts[1].tv_nsec == UTIME_OMIT ? st.st_mtime
		: ts[1].tv_nsec == UTIME_NOW ? time(NULL) : ts[1].tv_sec;
	return dos_utime(path, &ub);
}

int futimens(int fd, const struct timespec ts[2])
{
	(void)fd; (void)ts;
	return nosys();
}

ssize_t pread(int fd, void *buf, size_t count, off_t offset)
{
	off_t old = lseek(fd, 0, SEEK_CUR);
	ssize_t r;

	if (old < 0 || lseek(fd, offset, SEEK_SET) < 0)
		return -1;
	r = read(fd, buf, count);
	lseek(fd, old, SEEK_SET);
	return r;
}

int getpagesize(void)
{
	return 4096;
}

long sysconf(int name)
{
	switch (name) {
	case _SC_ARG_MAX:	return 32768;
	case _SC_CHILD_MAX:	return 1;
	case _SC_CLK_TCK:	return CLOCKS_PER_SEC;
	case _SC_NGROUPS_MAX:	return 1;
	case _SC_OPEN_MAX:	return 20;
	case _SC_PAGESIZE:	return 4096;
	case _SC_NPROCESSORS_CONF:
	case _SC_NPROCESSORS_ONLN: return 1;
	}
	errno = EINVAL;
	return -1;
}

int gethostname(char *name, size_t len)
{
	const char *h = getenv("HOSTNAME");

	if (!h)
		h = "dos";
	if (strlen(h) >= len) {
		errno = ENAMETOOLONG;
		return -1;
	}
	strcpy(name, h);
	return 0;
}

int sethostname(const char *name, size_t len)
{
	(void)name; (void)len;
	return nosys();
}

long gethostid(void)
{
	return 0;
}

char *ttyname(int fd)
{
	static char con[] = "CON";

	if (!isatty(fd)) {
		errno = ENOTTY;
		return NULL;
	}
	return con;
}

char *ptsname(int fd)
{
	(void)fd;
	errno = ENOSYS;
	return NULL;
}

int fcntl(int fd, int cmd, ...)
{
	va_list ap;
	int arg, nfd;

	va_start(ap, cmd);
	arg = va_arg(ap, int);
	va_end(ap);
	switch (cmd) {
	case F_DUPFD: {
		/* dup() until the new descriptor is big enough */
		int tmp[32], n = 0;
		while ((nfd = dup(fd)) >= 0 && nfd < arg && n < 32)
			tmp[n++] = nfd;
		while (n)
			close(tmp[--n]);
		if (nfd >= 0 && nfd < arg) {
			close(nfd);
			errno = EMFILE;
			return -1;
		}
		return nfd;
	}
	case F_GETFD:
	case F_SETFD:
	case F_SETFL:
		return 0;
	case F_GETFL:
		return O_RDWR;
	}
	errno = EINVAL;
	return -1;
}

int ioctl(int fd, int req, ...)
{
	if (req == TIOCGWINSZ && isatty(fd)) {
		struct winsize *ws;
		va_list ap;

		va_start(ap, req);
		ws = va_arg(ap, struct winsize *);
		va_end(ap);
		/* the BIOS data area:  columns at 0x44a, rows - 1 at 0x484
		 * (DOS/4GW maps the first megabyte at the same addresses) */
		ws->ws_col = *(unsigned short *)0x44a;
		ws->ws_row = *(unsigned char *)0x484 + 1;
		if (ws->ws_col < 40 || ws->ws_col > 255)
			ws->ws_col = 80;
		if (ws->ws_row < 20 || ws->ws_row > 100)
			ws->ws_row = 25;
		ws->ws_xpixel = ws->ws_ypixel = 0;
		return 0;
	}
	errno = ENOTTY;
	return -1;
}

/* --- stat() --- */

static void copy_stat(struct bb_dos_stat *d, const struct stat *s)
{
	d->st_dev = s->st_dev;
	d->st_ino = s->st_ino;
	d->st_mode = s->st_mode;
	d->st_nlink = s->st_nlink;
	d->st_uid = 0;
	d->st_gid = 0;
	d->st_rdev = s->st_rdev;
	d->st_size = s->st_size;
	d->st_atime = s->st_atime;
	d->st_mtime = s->st_mtime;
	d->st_ctime = s->st_ctime;
	d->st_blksize = 4096;
	d->st_blocks = (s->st_size + 511) / 512;
	if (S_ISDIR(s->st_mode)) {
		/* as on Windows:  a directory takes no blocks, and has at
		 * least two links, so du counts one named twice only once */
		d->st_blocks = 0;
		if (d->st_nlink < 2)
			d->st_nlink = 2;
	}
}

/* an inode number for a file:  a hash of its full, upper case path */
static ino_t path_ino(const char *path)
{
	char buf[_MAX_PATH];
	const unsigned char *p;
	unsigned long h = 5381;

	if (!_fullpath(buf, path, sizeof(buf)))
		return 0;
	for (p = (const unsigned char *)buf; *p; p++) {
		unsigned c = *p == '\\' ? '/' : toupper(*p);
		h = h * 33 + c;
	}
	return (ino_t)(h ? h : 1);
}

int bb_dos_stat(const char *path, struct bb_dos_stat *buf)
{
	struct stat st;

	if (bb_dos_devname(path) != path) {	/* /dev/null, /dev/tty */
		memset(buf, 0, sizeof(*buf));
		buf->st_mode = S_IFCHR | 0666;
		buf->st_nlink = 1;
		buf->st_ino = path[5] == 'n' ? 1 : 2;
		buf->st_blksize = 4096;
		return 0;
	}
	if (stat(path, &st) != 0)
		return -1;
	copy_stat(buf, &st);
	buf->st_ino = path_ino(path);
	return 0;
}

int bb_dos_lstat(const char *path, struct bb_dos_stat *buf)
{
	return bb_dos_stat(path, buf);
}

int bb_dos_fstat(int fd, struct bb_dos_stat *buf)
{
	struct stat st;

	if (fstat(fd, &st) != 0)
		return -1;
	copy_stat(buf, &st);
	return 0;
}

/* --- system --- */

int uname(struct utsname *u)
{
	union REGS r;

	memset(u, 0, sizeof(*u));
	strcpy(u->sysname, "DOS");
	gethostname(u->nodename, sizeof(u->nodename));
	/* DOS version:  int 21h, ah=30h */
	r.h.ah = 0x30;
	r.h.al = 0;
	int386(0x21, &r, &r);
	sprintf(u->release, "%u.%02u", r.h.al, r.h.ah);
	strcpy(u->version, "DOS/4GW");
	strcpy(u->machine, "i386");
	return 0;
}

clock_t times(struct tms *t)
{
	clock_t c = clock();

	if (t) {
		t->tms_utime = c;
		t->tms_stime = t->tms_cutime = t->tms_cstime = 0;
	}
	return c;
}

int sched_yield(void)
{
	return 0;
}

unsigned if_nametoindex(const char *name)
{
	(void)name;
	return 0;
}

int h_errno;

const char *hstrerror(int err)
{
	(void)err;
	return "no networking on DOS";
}

/* --- time --- */

int gettimeofday(struct timeval *tv, void *tz)
{
	struct timespec ts;

	(void)tz;
	clock_gettime(CLOCK_REALTIME, &ts);
	tv->tv_sec = ts.tv_sec;
	tv->tv_usec = ts.tv_nsec / 1000;
	return 0;
}

struct tm *localtime_r(const time_t *t, struct tm *tm)
{
	struct tm *p = localtime(t);

	if (!p)
		return NULL;
	*tm = *p;
	return tm;
}

struct tm *gmtime_r(const time_t *t, struct tm *tm)
{
	struct tm *p = gmtime(t);

	if (!p)
		return NULL;
	*tm = *p;
	return tm;
}

/* set the DOS clock, which runs in local time */
int clock_settime(clockid_t id, const struct timespec *ts)
{
	struct dosdate_t d;
	struct dostime_t t;
	struct tm tm;
	time_t sec = ts->tv_sec;

	if (id != CLOCK_REALTIME || !localtime_r(&sec, &tm)) {
		errno = EINVAL;
		return -1;
	}
	d.year = tm.tm_year + 1900;
	d.month = tm.tm_mon + 1;
	d.day = tm.tm_mday;
	t.hour = tm.tm_hour;
	t.minute = tm.tm_min;
	t.second = tm.tm_sec;
	t.hsecond = ts->tv_nsec / 10000000;
	if (_dos_setdate(&d) != 0 || _dos_settime(&t) != 0) {
		errno = EINVAL;
		return -1;
	}
	return 0;
}

int settimeofday(const struct timeval *tv, const struct timezone *tz)
{
	(void)tv; (void)tz;
	return nosys();
}

int setitimer(int which, const struct itimerval *nv, struct itimerval *ov)
{
	(void)which; (void)nv;
	if (ov)
		memset(ov, 0, sizeof(*ov));
	return nosys();
}

/* --- resources --- */

int getrlimit(int res, struct rlimit *rl)
{
	(void)res;
	rl->rlim_cur = rl->rlim_max = RLIM_INFINITY;
	return 0;
}

int setrlimit(int res, const struct rlimit *rl)
{
	(void)res; (void)rl;
	return 0;
}

int getrusage(int who, struct rusage *ru)
{
	clock_t c = clock();

	memset(ru, 0, sizeof(*ru));
	if (who == RUSAGE_SELF) {
		ru->ru_utime.tv_sec = c / CLOCKS_PER_SEC;
		ru->ru_utime.tv_usec = (c % CLOCKS_PER_SEC) * (1000000 / CLOCKS_PER_SEC);
	}
	return 0;
}

/* --- memory mapping:  none --- */

void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
	(void)addr; (void)len; (void)prot; (void)flags; (void)fd; (void)off;
	errno = ENOSYS;
	return MAP_FAILED;
}

int munmap(void *addr, size_t len)	{ (void)addr; (void)len; return nosys(); }
int msync(void *addr, size_t len, int flags) { (void)addr; (void)len; (void)flags; return 0; }
int mlock(const void *addr, size_t len)	{ (void)addr; (void)len; return 0; }
int munlock(const void *addr, size_t len) { (void)addr; (void)len; return 0; }

/* --- poll():  files are always ready, the keyboard when a key is --- */

int poll(struct pollfd *fds, nfds_t nfds, int timeout)
{
	clock_t end = timeout < 0 ? 0
		: clock() + (clock_t)timeout * CLOCKS_PER_SEC / 1000;

	for (;;) {
		int ready = 0;
		nfds_t i;

		for (i = 0; i < nfds; i++) {
			fds[i].revents = 0;
			if (fds[i].fd < 0)
				continue;
			if (fds[i].fd == 0 && isatty(0) && (fds[i].events & POLLIN)) {
				if (kbhit())
					fds[i].revents = POLLIN;
			} else {
				fds[i].revents = fds[i].events & (POLLIN | POLLOUT);
			}
			if (fds[i].revents)
				ready++;
		}
		if (ready || timeout == 0 || (timeout > 0 && clock() >= end))
			return ready;
	}
}

int ppoll(struct pollfd *fds, nfds_t nfds, const struct timespec *ts,
		const void *sigmask)
{
	(void)sigmask;
	return poll(fds, nfds, ts ? (int)(ts->tv_sec * 1000 + ts->tv_nsec / 1000000) : -1);
}

/* --- terminal --- */

int tcgetattr(int fd, struct termios *t)
{
	if (!isatty(fd)) {
		errno = ENOTTY;
		return -1;
	}
	memset(t, 0, sizeof(*t));
	t->c_iflag = ICRNL;
	t->c_oflag = OPOST | ONLCR;
	t->c_cflag = CS8 | CREAD | B9600;
	t->c_lflag = ISIG | ICANON | ECHO | ECHOE;
	t->c_cc[VINTR] = 3;
	t->c_cc[VERASE] = 8;
	t->c_cc[VKILL] = 21;
	t->c_cc[VEOF] = 26;
	t->c_cc[VMIN] = 1;
	return 0;
}

int tcsetattr(int fd, int act, const struct termios *t)
{
	(void)act; (void)t;
	if (!isatty(fd)) {
		errno = ENOTTY;
		return -1;
	}
	return 0;
}

int tcflush(int fd, int q)		{ (void)fd; (void)q; return 0; }
int tcdrain(int fd)			{ (void)fd; return 0; }
speed_t cfgetospeed(const struct termios *t) { return t->c_cflag & 017; }
speed_t cfgetispeed(const struct termios *t) { return t->c_cflag & 017; }

int cfsetospeed(struct termios *t, speed_t s)
{
	t->c_cflag = (t->c_cflag & ~017) | (s & 017);
	return 0;
}

int cfsetispeed(struct termios *t, speed_t s)
{
	return cfsetospeed(t, s);
}

void cfmakeraw(struct termios *t)
{
	t->c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
	t->c_oflag &= ~OPOST;
	t->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
	t->c_cflag &= ~(CSIZE | PARENB);
	t->c_cflag |= CS8;
}

/* --- networking:  none --- */

int socket(int domain, int type, int protocol)
{
	(void)domain; (void)type; (void)protocol;
	return nosys();
}

int socketpair(int domain, int type, int protocol, int sv[2])
{
	(void)domain; (void)type; (void)protocol; (void)sv;
	return nosys();
}

int bind(int fd, const struct sockaddr *a, socklen_t len) { (void)fd; (void)a; (void)len; return nosys(); }
int connect(int fd, const struct sockaddr *a, socklen_t len) { (void)fd; (void)a; (void)len; return nosys(); }
int listen(int fd, int n)		{ (void)fd; (void)n; return nosys(); }
int accept(int fd, struct sockaddr *a, socklen_t *len) { (void)fd; (void)a; (void)len; return nosys(); }
int shutdown(int fd, int how)		{ (void)fd; (void)how; return nosys(); }
int setsockopt(int fd, int level, int opt, const void *val, socklen_t len)
{
	(void)fd; (void)level; (void)opt; (void)val; (void)len;
	return nosys();
}
int getsockopt(int fd, int level, int opt, void *val, socklen_t *len)
{
	(void)fd; (void)level; (void)opt; (void)val; (void)len;
	return nosys();
}
int getsockname(int fd, struct sockaddr *a, socklen_t *len) { (void)fd; (void)a; (void)len; return nosys(); }
int getpeername(int fd, struct sockaddr *a, socklen_t *len) { (void)fd; (void)a; (void)len; return nosys(); }
ssize_t send(int fd, const void *buf, size_t len, int flags) { (void)fd; (void)buf; (void)len; (void)flags; return nosys(); }
ssize_t recv(int fd, void *buf, size_t len, int flags) { (void)fd; (void)buf; (void)len; (void)flags; return nosys(); }
ssize_t sendto(int fd, const void *buf, size_t len, int flags,
		const struct sockaddr *a, socklen_t alen)
{
	(void)fd; (void)buf; (void)len; (void)flags; (void)a; (void)alen;
	return nosys();
}
ssize_t recvfrom(int fd, void *buf, size_t len, int flags,
		struct sockaddr *a, socklen_t *alen)
{
	(void)fd; (void)buf; (void)len; (void)flags; (void)a; (void)alen;
	return nosys();
}
ssize_t recvmsg(int fd, struct msghdr *msg, int flags) { (void)fd; (void)msg; (void)flags; return nosys(); }
ssize_t sendmsg(int fd, const struct msghdr *msg, int flags) { (void)fd; (void)msg; (void)flags; return nosys(); }

uint32_t htonl(uint32_t x)
{
	return (x >> 24) | ((x >> 8) & 0xff00) | ((x << 8) & 0xff0000) | (x << 24);
}

uint16_t htons(uint16_t x)
{
	return (uint16_t)((x >> 8) | (x << 8));
}

int inet_aton(const char *cp, struct in_addr *inp)
{
	unsigned a[4];
	int n, i;
	char c;

	n = sscanf(cp, "%u.%u.%u.%u%c", &a[0], &a[1], &a[2], &a[3], &c);
	if (n != 4)
		return 0;
	for (i = 0; i < 4; i++)
		if (a[i] > 255)
			return 0;
	inp->s_addr = htonl((a[0] << 24) | (a[1] << 16) | (a[2] << 8) | a[3]);
	return 1;
}

in_addr_t inet_addr(const char *cp)
{
	struct in_addr a;
	return inet_aton(cp, &a) ? a.s_addr : INADDR_NONE;
}

char *inet_ntoa(struct in_addr in)
{
	static char buf[INET_ADDRSTRLEN];
	uint32_t a = ntohl(in.s_addr);

	sprintf(buf, "%u.%u.%u.%u", (unsigned)(a >> 24), (unsigned)(a >> 16) & 255,
		(unsigned)(a >> 8) & 255, (unsigned)a & 255);
	return buf;
}

int inet_pton(int af, const char *src, void *dst)
{
	if (af != AF_INET) {
		errno = EAFNOSUPPORT;
		return -1;
	}
	return inet_aton(src, dst);
}

const char *inet_ntop(int af, const void *src, char *dst, socklen_t size)
{
	const char *s;

	if (af != AF_INET) {
		errno = EAFNOSUPPORT;
		return NULL;
	}
	s = inet_ntoa(*(const struct in_addr *)src);
	if (strlen(s) >= size) {
		errno = ENOSPC;
		return NULL;
	}
	return strcpy(dst, s);
}

struct hostent *gethostbyname(const char *name) { (void)name; return NULL; }
struct hostent *gethostbyaddr(const void *addr, socklen_t len, int type)
{
	(void)addr; (void)len; (void)type;
	return NULL;
}
struct servent *getservbyname(const char *name, const char *proto) { (void)name; (void)proto; return NULL; }
struct servent *getservbyport(int port, const char *proto) { (void)port; (void)proto; return NULL; }

int getaddrinfo(const char *node, const char *service,
		const struct addrinfo *hints, struct addrinfo **res)
{
	(void)node; (void)service; (void)hints; (void)res;
	return EAI_FAIL;
}

void freeaddrinfo(struct addrinfo *res)
{
	(void)res;
}

int getnameinfo(const struct sockaddr *sa, socklen_t salen,
		char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags)
{
	(void)sa; (void)salen; (void)host; (void)hostlen;
	(void)serv; (void)servlen; (void)flags;
	return EAI_FAIL;
}

const char *gai_strerror(int err)
{
	(void)err;
	return "no networking on DOS";
}
