/* sys/statfs.h replacement for Open Watcom (Linux i386 statfs64 layout) */
#ifndef WATCOM_SYS_STATFS_H
#define WATCOM_SYS_STATFS_H 1
#include <sys/types.h>
typedef struct { int __val[2]; } fsid_t;
struct statfs {
	unsigned long f_type;
	unsigned long f_bsize;
	unsigned long long f_blocks;
	unsigned long long f_bfree;
	unsigned long long f_bavail;
	unsigned long long f_files;
	unsigned long long f_ffree;
	fsid_t f_fsid;
	unsigned long f_namelen;
	unsigned long f_frsize;
	unsigned long f_flags;
	unsigned long f_spare[4];
};
extern int statfs(const char *path, struct statfs *buf);
extern int fstatfs(int fd, struct statfs *buf);
#endif
