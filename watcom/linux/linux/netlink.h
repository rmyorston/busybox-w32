/* minimal linux/netlink.h for Open Watcom */
#ifndef WATCOM_LINUX_NETLINK_H
#define WATCOM_LINUX_NETLINK_H 1
#include <sys/socket.h>
#ifndef AF_NETLINK
# define AF_NETLINK 16
#endif
#ifndef PF_NETLINK
# define PF_NETLINK AF_NETLINK
#endif
#define NETLINK_ROUTE          0
#define NETLINK_KOBJECT_UEVENT 15
struct sockaddr_nl {
	unsigned short nl_family;
	unsigned short nl_pad;
	unsigned int   nl_pid;
	unsigned int   nl_groups;
};
struct nlmsghdr {
	unsigned int   nlmsg_len;
	unsigned short nlmsg_type;
	unsigned short nlmsg_flags;
	unsigned int   nlmsg_seq;
	unsigned int   nlmsg_pid;
};
#endif
