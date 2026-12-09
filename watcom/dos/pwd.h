/* pwd.h for DOS:  see watcom/watcom_compat-dos.c */
#ifndef WATCOM_DOS_PWD_H
#define WATCOM_DOS_PWD_H 1
#include <sys/types.h>
struct passwd {
	char *pw_name;
	char *pw_passwd;
	uid_t pw_uid;
	gid_t pw_gid;
	char *pw_gecos;
	char *pw_dir;
	char *pw_shell;
};
struct passwd *getpwnam(const char *name);
struct passwd *getpwuid(uid_t uid);
void setpwent(void);
void endpwent(void);
struct passwd *getpwent(void);
#endif
