/* sys/sysmacros.h for DOS:  device numbers are drive numbers */
#ifndef WATCOM_DOS_SYS_SYSMACROS_H
#define WATCOM_DOS_SYS_SYSMACROS_H 1
#define major(d)      ((unsigned)(d) >> 8)
#define minor(d)      ((unsigned)(d) & 0xff)
#define makedev(a, b) (((a) << 8) | (b))
#endif
