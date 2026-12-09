/* netinet/in.h for DOS:  types only */
#ifndef WATCOM_DOS_NETINET_IN_H
#define WATCOM_DOS_NETINET_IN_H 1
#include <stdint.h>
#include <sys/socket.h>
typedef uint32_t in_addr_t;
typedef uint16_t in_port_t;
struct in_addr {
	in_addr_t s_addr;
};
struct sockaddr_in {
	sa_family_t sin_family;
	in_port_t sin_port;
	struct in_addr sin_addr;
	unsigned char sin_zero[8];
};
struct in6_addr {
	union {
		uint8_t s6_addr[16];
		uint32_t s6_addr32[4];
	} u;
};
#define s6_addr   u.s6_addr
#define s6_addr32 u.s6_addr32
struct sockaddr_in6 {
	sa_family_t sin6_family;
	in_port_t sin6_port;
	uint32_t sin6_flowinfo;
	struct in6_addr sin6_addr;
	uint32_t sin6_scope_id;
};
#define INADDR_ANY       ((in_addr_t)0)
#define INADDR_NONE      ((in_addr_t)0xffffffff)
#define INADDR_LOOPBACK  ((in_addr_t)0x7f000001)
#define INADDR_BROADCAST ((in_addr_t)0xffffffff)
#define IPPROTO_IP   0
#define IPPROTO_ICMP 1
#define IPPROTO_TCP  6
#define IPPROTO_UDP  17
#define IPPROTO_IPV6 41
#define INET_ADDRSTRLEN  16
#define INET6_ADDRSTRLEN 46
#define IN6_IS_ADDR_V4MAPPED(a) \
	((a)->s6_addr32[0] == 0 && (a)->s6_addr32[1] == 0 && \
	 (a)->s6_addr32[2] == 0xffff0000U)
uint32_t htonl(uint32_t x);
uint16_t htons(uint16_t x);
#define ntohl(x) htonl(x)
#define ntohs(x) htons(x)
#endif
