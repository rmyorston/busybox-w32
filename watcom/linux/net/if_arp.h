/* net/if_arp.h replacement for Open Watcom */
#ifndef WATCOM_NET_IF_ARP_H
#define WATCOM_NET_IF_ARP_H 1
#include <sys/socket.h>
#define ARPHRD_NETROM   0
#define ARPHRD_ETHER    1
#define ARPHRD_EETHER   2
#define ARPHRD_AX25     3
#define ARPHRD_PRONET   4
#define ARPHRD_CHAOS    5
#define ARPHRD_IEEE802  6
#define ARPHRD_ARCNET   7
#define ARPHRD_DLCI     15
#define ARPHRD_ATM      19
#define ARPHRD_SLIP     256
#define ARPHRD_CSLIP    257
#define ARPHRD_SLIP6    258
#define ARPHRD_CSLIP6   259
#define ARPHRD_ADAPT    264
#define ARPHRD_PPP      512
#define ARPHRD_TUNNEL   768
#define ARPHRD_LOOPBACK 772
#define ARPHRD_FDDI     774
#define ARPHRD_SIT      776
#define ARPHRD_IEEE80211 801
#define ARPHRD_INFINIBAND 32
#define ARPOP_REQUEST   1
#define ARPOP_REPLY     2
#define ATF_COM         0x02
#define ATF_PERM        0x04
#define ATF_PUBL        0x08
#define ATF_USETRAILERS 0x10
#define ATF_NETMASK     0x20
#define ATF_DONTPUB     0x40
struct arphdr {
	unsigned short ar_hrd;
	unsigned short ar_pro;
	unsigned char  ar_hln;
	unsigned char  ar_pln;
	unsigned short ar_op;
};
struct arpreq {
	struct sockaddr arp_pa;
	struct sockaddr arp_ha;
	int arp_flags;
	struct sockaddr arp_netmask;
	char arp_dev[16];
};
#endif
