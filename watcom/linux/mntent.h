#ifndef MNTENT_H
#define MNTENT_H

#include <stdio.h>

struct mntent {
	char *mnt_fsname;   /* Device or server for filesystem.  */
	char *mnt_dir;      /* Directory mounted on.  */
	char *mnt_type;     /* Type of filesystem: ufs, nfs, etc.  */
	char *mnt_opts;     /* Comma-separated options for fs.  */
	int mnt_freq;       /* Dump frequency (in days).  */
	int mnt_passno;     /* Pass number for `fsck'.  */
};

extern FILE *setmntent(const char *file, const char *mode);
extern struct mntent *getmntent(FILE *stream);
extern int endmntent(FILE *stream);
extern struct mntent *getmntent_r(FILE *stream, struct mntent *me, char *buf, int buflen);
extern int addmntent(FILE *stream, const struct mntent *me);
extern char *hasmntopt(const struct mntent *me, const char *opt);
#define MNTTYPE_SWAP "swap"
#define MOUNTED "/etc/mtab"


#endif
