/* grp.h for DOS:  see watcom/watcom_compat-dos.c */
#ifndef WATCOM_DOS_GRP_H
#define WATCOM_DOS_GRP_H 1
#include <sys/types.h>
struct group {
	char *gr_name;
	char *gr_passwd;
	gid_t gr_gid;
	char **gr_mem;
};
struct group *getgrnam(const char *name);
struct group *getgrgid(gid_t gid);
void setgrent(void);
void endgrent(void);
struct group *getgrent(void);
#endif
