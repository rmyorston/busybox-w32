/*
 * Functions missing from the Open Watcom Linux C library.
 * Most are thin wrappers around the i386 Linux system calls.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#include "watcom_linux.h"
#include <errno.h>
#include <limits.h>
#include <time.h>
#include <ctype.h>
#include <poll.h>
#include <sys/statfs.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/un.h>
#include <dirent.h>
#include <stdarg.h>
#include <syslog.h>
#include <mntent.h>
#include <termios.h>
#include <net/if.h>

/* i386 system call numbers */
#define NR_wait4        114
#define NR_mount        21
#define NR_umount2      52
#define NR_acct         51
#define NR_sethostname  74
#define NR_getpriority  96
#define NR_setpriority  97
#define NR_getpgid      132
#define NR_fchdir       133
#define NR_getsid       147
#define NR_fdatasync    148
#define NR_poll         168
#define NR_getgroups    80   /* 16-bit gid_t versions, matching OW's gid_t */
#define NR_setgroups    81
#define NR_statfs64     268
#define NR_fstatfs64    269
#define NR_setresuid    164  /* 16-bit uid_t versions */
#define NR_setresgid    170
#define NR_pread64      180
#define NR_pivot_root   217
#define NR_sched_setaffinity 241
#define NR_sched_getaffinity 242
#define NR_ppoll        309
#define NR_unshare      310
#define NR_syncfs       344
#define NR_setns        346
#define NR_utimensat    320

long bb_watcom_sysret(long r)
{
	if ((unsigned long)r >= (unsigned long)-4095) {
		errno = -r;
		return -1;
	}
	return r;
}

#define SYS0(n)             bb_watcom_sysret(bb_watcom_syscall0(n))
#define SYS1(n,a)           bb_watcom_sysret(bb_watcom_syscall1(n,(long)(a)))
#define SYS2(n,a,b)         bb_watcom_sysret(bb_watcom_syscall2(n,(long)(a),(long)(b)))
#define SYS3(n,a,b,c)       bb_watcom_sysret(bb_watcom_syscall3(n,(long)(a),(long)(b),(long)(c)))
#define SYS4(n,a,b,c,d)     bb_watcom_sysret(bb_watcom_syscall4(n,(long)(a),(long)(b),(long)(c),(long)(d)))
#define SYS5(n,a,b,c,d,e)   bb_watcom_sysret(bb_watcom_syscall5(n,(long)(a),(long)(b),(long)(c),(long)(d),(long)(e)))

int poll(struct pollfd *fds, nfds_t nfds, int timeout)
{
	return SYS3(NR_poll, fds, nfds, timeout);
}

int ppoll(struct pollfd *fds, nfds_t nfds,
		const struct timespec *ts, const sigset_t *sigmask)
{
	/* the kernel updates the timeout: pass a copy */
	struct timespec t, *tp = NULL;
	if (ts) {
		t = *ts;
		tp = &t;
	}
	return SYS5(NR_ppoll, fds, nfds, tp, sigmask, 8);
}

int getgroups(int n, gid_t *list)
{
	return SYS2(NR_getgroups, n, list);
}

int setgroups(size_t n, const gid_t *list)
{
	return SYS2(NR_setgroups, n, list);
}

pid_t getsid(pid_t pid)
{
	return SYS1(NR_getsid, pid);
}

pid_t getpgid(pid_t pid)
{
	return SYS1(NR_getpgid, pid);
}

int killpg(pid_t pgrp, int sig)
{
	if (pgrp < 0) {
		errno = EINVAL;
		return -1;
	}
	return kill(-pgrp, sig);
}

int fchdir(int fd)
{
	return SYS1(NR_fchdir, fd);
}

int fdatasync(int fd)
{
	return SYS1(NR_fdatasync, fd);
}

int getpagesize(void)
{
	return 4096;
}

int utimensat(int dirfd, const char *path, const struct timespec ts[2], int flags)
{
	return SYS4(NR_utimensat, dirfd, path, ts, flags);
}

int futimens(int fd, const struct timespec ts[2])
{
	return SYS4(NR_utimensat, fd, NULL, ts, 0);
}

int utimes(const char *path, const struct timeval tv[2])
{
	struct timespec ts[2];
	if (!tv)
		return utimensat(AT_FDCWD, path, NULL, 0);
	ts[0].tv_sec = tv[0].tv_sec;
	ts[0].tv_nsec = tv[0].tv_usec * 1000;
	ts[1].tv_sec = tv[1].tv_sec;
	ts[1].tv_nsec = tv[1].tv_usec * 1000;
	return utimensat(AT_FDCWD, path, ts, 0);
}

pid_t wait4(pid_t pid, int *status, int options, void *rusage)
{
	return SYS4(NR_wait4, pid, status, options, rusage);
}

pid_t wait3(int *status, int options, void *rusage)
{
	return wait4(-1, status, options, rusage);
}

int statfs(const char *path, struct statfs *buf)
{
	return SYS3(NR_statfs64, path, sizeof(*buf), buf);
}

int fstatfs(int fd, struct statfs *buf)
{
	return SYS3(NR_fstatfs64, fd, sizeof(*buf), buf);
}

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

/* Resolve via the kernel: open the path and read back /proc/self/fd/N */
char *realpath(const char *path, char *resolved)
{
	char procname[sizeof("/proc/self/fd/") + sizeof(int) * 3];
	char buf[PATH_MAX];
	ssize_t len;
	int fd;

	fd = open(path, O_RDONLY | 010000000 /* O_PATH */);
	if (fd < 0)
		return NULL;
	sprintf(procname, "/proc/self/fd/%d", fd);
	len = readlink(procname, buf, sizeof(buf) - 1);
	close(fd);
	if (len < 0)
		return NULL;
	buf[len] = '\0';
	if (!resolved)
		return strdup(buf);
	return strcpy(resolved, buf);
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

char *ptsname(int fd)
{
	static char buf[sizeof("/dev/pts/") + sizeof(int) * 3];
	unsigned int n;
	if (ioctl(fd, 0x80045430 /* TIOCGPTN */, &n) != 0)
		return NULL;
	sprintf(buf, "/dev/pts/%u", n);
	return buf;
}

/* --- Minimal IPv4-only getaddrinfo() and friends --- */

int getaddrinfo(const char *node, const char *service,
		const struct addrinfo *hints, struct addrinfo **res)
{
	struct addrinfo *ai;
	struct sockaddr_in *sin;
	struct in_addr addr;
	unsigned port = 0;
	int flags = hints ? hints->ai_flags : 0;

	if (hints && hints->ai_family != AF_UNSPEC && hints->ai_family != AF_INET)
		return EAI_FAMILY;

	if (service) {
		char *end;
		port = strtoul(service, &end, 10);
		if (*end) {
			struct servent *se;
			if (flags & AI_NUMERICSERV)
				return EAI_NONAME;
			se = getservbyname(service, NULL);
			if (!se)
				return EAI_SERVICE;
			port = ntohs(se->s_port);
		}
	}

	if (!node) {
		addr.s_addr = htonl((flags & AI_PASSIVE) ? INADDR_ANY : INADDR_LOOPBACK);
	} else if (!inet_aton(node, &addr)) {
		struct hostent *he;
		if (flags & AI_NUMERICHOST)
			return EAI_NONAME;
		he = gethostbyname(node);
		if (!he || he->h_addrtype != AF_INET || !he->h_addr_list[0])
			return EAI_NONAME;
		memcpy(&addr, he->h_addr_list[0], sizeof(addr));
	}

	ai = calloc(1, sizeof(*ai) + sizeof(*sin));
	if (!ai)
		return EAI_MEMORY;
	sin = (struct sockaddr_in *)(ai + 1);
	sin->sin_family = AF_INET;
	sin->sin_port = htons(port);
	sin->sin_addr = addr;
	ai->ai_family = AF_INET;
	ai->ai_socktype = hints ? hints->ai_socktype : 0;
	ai->ai_protocol = hints ? hints->ai_protocol : 0;
	ai->ai_addrlen = sizeof(*sin);
	ai->ai_addr = (struct sockaddr *)sin;
	if ((flags & AI_CANONNAME) && node)
		ai->ai_canonname = strdup(node);
	*res = ai;
	return 0;
}

void freeaddrinfo(struct addrinfo *res)
{
	while (res) {
		struct addrinfo *next = res->ai_next;
		free(res->ai_canonname);
		free(res);
		res = next;
	}
}

int getnameinfo(const struct sockaddr *sa, socklen_t salen,
		char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags)
{
	const struct sockaddr_in *sin = (const struct sockaddr_in *)sa;

	if (sa->sa_family != AF_INET || salen < sizeof(*sin))
		return EAI_FAMILY;
	if (host && hostlen) {
		struct hostent *he = NULL;
		if (!(flags & NI_NUMERICHOST))
			he = gethostbyaddr(&sin->sin_addr, sizeof(sin->sin_addr), AF_INET);
		if (he) {
			if (strlen(he->h_name) >= hostlen)
				return EAI_OVERFLOW;
			strcpy(host, he->h_name);
		} else {
			if (flags & NI_NAMEREQD)
				return EAI_NONAME;
			if (!inet_ntop(AF_INET, &sin->sin_addr, host, hostlen))
				return EAI_OVERFLOW;
		}
	}
	if (serv && servlen) {
		if (snprintf(serv, servlen, "%u", ntohs(sin->sin_port)) >= (int)servlen)
			return EAI_OVERFLOW;
	}
	return 0;
}

const char *gai_strerror(int err)
{
	switch (err) {
	case EAI_NONAME:  return "Name does not resolve";
	case EAI_AGAIN:   return "Temporary failure in name resolution";
	case EAI_FAMILY:  return "Address family not supported";
	case EAI_SERVICE: return "Unrecognized service";
	case EAI_MEMORY:  return "Out of memory";
	case EAI_OVERFLOW: return "Name too long";
	}
	return "Unknown error";
}

const char *inet_ntop(int af, const void *src, char *dst, socklen_t size)
{
	const unsigned char *a = src;

	if (af != AF_INET) {
		errno = EAFNOSUPPORT;
		return NULL;
	}
	if (snprintf(dst, size, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]) >= (int)size) {
		errno = ENOSPC;
		return NULL;
	}
	return dst;
}

int getpriority(int which, int who)
{
	long r = SYS2(NR_getpriority, which, who);
	/* the kernel returns 20 - nice to avoid negative values */
	return r < 0 ? -1 : 20 - (int)r;
}

int setpriority(int which, int who, int prio)
{
	return SYS3(NR_setpriority, which, who, prio);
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

/* --- syslog() over the /dev/log datagram socket --- */

static int log_fd = -1;
static int log_option;
static int log_facility = LOG_USER;
static int log_mask = 0xff;
static const char *log_ident;

void openlog(const char *ident, int option, int facility)
{
	log_ident = ident;
	log_option = option;
	if (facility)
		log_facility = facility;
}

void closelog(void)
{
	if (log_fd >= 0)
		close(log_fd);
	log_fd = -1;
}

int setlogmask(int mask)
{
	int old = log_mask;
	if (mask)
		log_mask = mask;
	return old;
}

void vsyslog(int priority, const char *fmt, va_list ap)
{
	char buf[1024];
	int len;
	struct sockaddr_un sun;

	if (!(log_mask & LOG_MASK(LOG_PRI(priority))))
		return;
	if (!(priority & LOG_FACMASK))
		priority |= log_facility;

	len = snprintf(buf, sizeof(buf), "<%d>%s", priority, log_ident ? log_ident : "");
	if (log_option & LOG_PID)
		len += snprintf(buf + len, sizeof(buf) - len, "[%d]", (int)getpid());
	if (log_ident)
		len += snprintf(buf + len, sizeof(buf) - len, ": ");
	if (len < (int)sizeof(buf))
		len += vsnprintf(buf + len, sizeof(buf) - len, fmt, ap);
	if (len >= (int)sizeof(buf))
		len = sizeof(buf) - 1;

	if (log_fd < 0) {
		log_fd = socket(AF_UNIX, SOCK_DGRAM, 0);
		if (log_fd < 0)
			return;
		memset(&sun, 0, sizeof(sun));
		sun.sun_family = AF_UNIX;
		strcpy(sun.sun_path, "/dev/log");
		if (connect(log_fd, (struct sockaddr *)&sun, sizeof(sun)) != 0) {
			closelog();
			return;
		}
	}
	send(log_fd, buf, len, 0);
	if (log_option & LOG_PERROR) {
		char *msg = strchr(buf, '>') + 1;
		write(2, msg, strlen(msg));
		write(2, "\n", 1);
	}
}

void syslog(int priority, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsyslog(priority, fmt, ap);
	va_end(ap);
}

int mount(const char *source, const char *target, const char *type,
		unsigned long flags, const void *data)
{
	return SYS5(NR_mount, source, target, type, flags, data);
}

int umount2(const char *target, int flags)
{
	return SYS2(NR_umount2, target, flags);
}

int acct(const char *filename)
{
	return SYS1(NR_acct, filename);
}

int sethostname(const char *name, size_t len)
{
	return SYS2(NR_sethostname, name, len);
}

int setresuid(uid_t r, uid_t e, uid_t s)
{
	return SYS3(NR_setresuid, r, e, s);
}

int setresgid(gid_t r, gid_t e, gid_t s)
{
	return SYS3(NR_setresgid, r, e, s);
}

ssize_t pread(int fd, void *buf, size_t count, off_t offset)
{
	/* pread64: the 64-bit offset is passed as two 32-bit halves */
	return SYS5(NR_pread64, fd, buf, count, offset, offset < 0 ? -1 : 0);
}

int pivot_root(const char *new_root, const char *put_old)
{
	return SYS2(NR_pivot_root, new_root, put_old);
}

int sched_setaffinity(pid_t pid, size_t size, const void *mask)
{
	return SYS3(NR_sched_setaffinity, pid, size, mask);
}

int sched_getaffinity(pid_t pid, size_t size, void *mask)
{
	long r = SYS3(NR_sched_getaffinity, pid, size, mask);
	if (r < 0)
		return -1;
	/* the kernel returns the number of bytes it wrote */
	if ((size_t)r < size)
		memset((char *)mask + r, 0, size - r);
	return 0;
}

int unshare(int flags)
{
	return SYS1(NR_unshare, flags);
}

int syncfs(int fd)
{
	return SYS1(NR_syncfs, fd);
}

int setns(int fd, int nstype)
{
	return SYS2(NR_setns, fd, nstype);
}

int setpgrp(void)
{
	return setpgid(0, 0);
}

int posix_fallocate(int fd, off_t offset, off_t len)
{
	/* OW's 32-bit off_t: just make sure the file is long enough */
	struct stat st;
	if (fstat(fd, &st) != 0)
		return errno;
	if (st.st_size < offset + len && ftruncate(fd, offset + len) != 0)
		return errno;
	return 0;
}

int socketpair(int domain, int type, int protocol, int sv[2])
{
	unsigned long args[4];
	args[0] = domain;
	args[1] = type;
	args[2] = protocol;
	args[3] = (unsigned long)sv;
	return SYS2(102 /* socketcall */, 8 /* SYS_SOCKETPAIR */, args);
}

size_t strnlen(const char *s, size_t maxlen)
{
	size_t len = 0;
	while (len < maxlen && s[len])
		len++;
	return len;
}

long gethostid(void)
{
	int fd = open("/etc/hostid", O_RDONLY);
	unsigned long id = 0;
	if (fd >= 0) {
		if (read(fd, &id, sizeof(id)) != sizeof(id))
			id = 0;
		close(fd);
	}
	return id;
}

/* declared in OW's <unistd.h> but missing from its library */
char *getlogin(void)
{
	return getenv("LOGNAME");
}

int getlogin_r(char *buf, size_t size)
{
	const char *name = getlogin();
	if (!name)
		return ENOENT;
	if (strlen(name) >= size)
		return ERANGE;
	strcpy(buf, name);
	return 0;
}

static FILE *shells_fp;

char *getusershell(void)
{
	static char line[256];
	if (!shells_fp) {
		shells_fp = fopen("/etc/shells", "r");
		if (!shells_fp)
			return NULL;
	}
	while (fgets(line, sizeof(line), shells_fp)) {
		char *p = line;
		while (*p == ' ' || *p == '\t')
			p++;
		if (*p == '#' || *p == '\n' || *p == '\0')
			continue;
		p[strcspn(p, " \t\n")] = '\0';
		return p;
	}
	return NULL;
}

void setusershell(void)
{
	if (shells_fp)
		rewind(shells_fp);
}

void endusershell(void)
{
	if (shells_fp)
		fclose(shells_fp);
	shells_fp = NULL;
}

int grantpt(int fd)
{
	(void)fd;
	return 0; /* devpts sets ownership itself */
}

int unlockpt(int fd)
{
	int unlock = 0;
	return ioctl(fd, 0x40045431 /* TIOCSPTLCK */, &unlock);
}

const char *hstrerror(int err)
{
	switch (err) {
	case HOST_NOT_FOUND: return "Unknown host";
	case TRY_AGAIN:      return "Host name lookup failure";
	case NO_RECOVERY:    return "Unknown server error";
	case NO_DATA:        return "No address associated with name";
	}
	return "Resolver error";
}

unsigned if_nametoindex(const char *name)
{
	struct ifreq ifr;
	int fd, r;

	fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd < 0)
		return 0;
	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, name, IFNAMSIZ - 1);
	r = ioctl(fd, 0x8933 /* SIOCGIFINDEX */, &ifr);
	close(fd);
	return r < 0 ? 0 : ifr.ifr_ifindex;
}

int inet_pton(int af, const char *src, void *dst)
{
	unsigned char *out = dst;
	int i;

	if (af != AF_INET) {
		errno = EAFNOSUPPORT;
		return -1;
	}
	for (i = 0; i < 4; i++) {
		unsigned v = 0;
		int digits = 0;
		while (*src >= '0' && *src <= '9') {
			v = v * 10 + (*src++ - '0');
			if (++digits > 3 || v > 255)
				return 0;
		}
		if (!digits)
			return 0;
		out[i] = v;
		if (i < 3 && *src++ != '.')
			return 0;
	}
	return *src == '\0';
}

void cfmakeraw(struct termios *t)
{
	t->c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
	t->c_oflag &= ~OPOST;
	t->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
	t->c_cflag &= ~(CSIZE | PARENB);
	t->c_cflag |= CS8;
	t->c_cc[VMIN] = 1;
	t->c_cc[VTIME] = 0;
}

int cfsetspeed(struct termios *t, speed_t speed)
{
	if (cfsetispeed(t, speed) != 0)
		return -1;
	return cfsetospeed(t, speed);
}

/* --- <mntent.h> --- */

FILE *setmntent(const char *file, const char *mode)
{
	return fopen(file, mode);
}

int endmntent(FILE *fp)
{
	if (fp)
		fclose(fp);
	return 1;
}

/* undo the octal escapes (\040 for space etc.) used in /proc/mounts */
static void unescape_mnt(char *s)
{
	char *d = s;
	while (*s) {
		if (s[0] == '\\' && s[1] >= '0' && s[1] <= '7'
		 && s[2] >= '0' && s[2] <= '7' && s[3] >= '0' && s[3] <= '7') {
			*d++ = ((s[1] - '0') << 6) | ((s[2] - '0') << 3) | (s[3] - '0');
			s += 4;
		} else {
			*d++ = *s++;
		}
	}
	*d = '\0';
}

struct mntent *getmntent_r(FILE *fp, struct mntent *me, char *buf, int buflen)
{
	while (fgets(buf, buflen, fp)) {
		char *field[6];
		char *p = buf;
		int n = 0;

		while (n < 6) {
			while (*p == ' ' || *p == '\t')
				p++;
			if (*p == '\0' || *p == '\n' || *p == '#')
				break;
			field[n++] = p;
			while (*p && *p != ' ' && *p != '\t' && *p != '\n')
				p++;
			if (*p)
				*p++ = '\0';
		}
		if (n < 3) /* blank line or comment */
			continue;
		unescape_mnt(field[0]);
		unescape_mnt(field[1]);
		me->mnt_fsname = field[0];
		me->mnt_dir = field[1];
		me->mnt_type = field[2];
		me->mnt_opts = n > 3 ? field[3] : (char *)"";
		me->mnt_freq = n > 4 ? atoi(field[4]) : 0;
		me->mnt_passno = n > 5 ? atoi(field[5]) : 0;
		return me;
	}
	return NULL;
}

struct mntent *getmntent(FILE *fp)
{
	static struct mntent me;
	static char buf[1024];
	return getmntent_r(fp, &me, buf, sizeof(buf));
}

int addmntent(FILE *fp, const struct mntent *me)
{
	return fprintf(fp, "%s %s %s %s %d %d\n", me->mnt_fsname, me->mnt_dir,
		me->mnt_type, me->mnt_opts, me->mnt_freq, me->mnt_passno) < 0;
}

char *hasmntopt(const struct mntent *me, const char *opt)
{
	size_t len = strlen(opt);
	char *p = me->mnt_opts;
	while (p && *p) {
		if (strncmp(p, opt, len) == 0 && (p[len] == '\0' || p[len] == ',' || p[len] == '='))
			return p;
		p = strchr(p, ',');
		if (p)
			p++;
	}
	return NULL;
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
