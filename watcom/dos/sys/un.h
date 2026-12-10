/* sys/un.h for DOS:  types only */
#ifndef WATCOM_DOS_SYS_UN_H
#define WATCOM_DOS_SYS_UN_H 1
#include <sys/socket.h>
struct sockaddr_un {
	sa_family_t sun_family;
	char sun_path[108];
};
#endif
