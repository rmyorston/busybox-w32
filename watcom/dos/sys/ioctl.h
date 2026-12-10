/* sys/ioctl.h for DOS */
#ifndef WATCOM_DOS_SYS_IOCTL_H
#define WATCOM_DOS_SYS_IOCTL_H 1
struct winsize {
	unsigned short ws_row;
	unsigned short ws_col;
	unsigned short ws_xpixel;
	unsigned short ws_ypixel;
};
#define TIOCGWINSZ 0x5413
#define TIOCSWINSZ 0x5414
#define TIOCSCTTY  0x540E
#define TIOCNOTTY  0x5422
#define FIONREAD   0x541B
#define FIONBIO    0x5421
int ioctl(int fd, int req, ...);
#endif
