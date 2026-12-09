/* net/if.h for DOS:  no network interfaces */
#ifndef WATCOM_DOS_NET_IF_H
#define WATCOM_DOS_NET_IF_H 1
#define IFNAMSIZ 16
#define IF_NAMESIZE IFNAMSIZ
unsigned if_nametoindex(const char *name);
#endif
