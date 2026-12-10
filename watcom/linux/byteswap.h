/* byteswap.h replacement for Open Watcom */
#ifndef WATCOM_BYTESWAP_H
#define WATCOM_BYTESWAP_H 1
#define bswap_16(x) ((unsigned short)((((x) & 0xFF00u) >> 8) | (((x) & 0xFFu) << 8)))
#define bswap_32(x) ((((x) & 0xFF000000ul) >> 24) | (((x) & 0x00FF0000ul) >> 8) | \
                     (((x) & 0x0000FF00ul) << 8) | (((x) & 0x000000FFul) << 24))
#define bswap_64(x) (((unsigned long long)bswap_32((unsigned long)((x) & 0xFFFFFFFFull)) << 32) | \
                     bswap_32((unsigned long)((unsigned long long)(x) >> 32)))
#endif
