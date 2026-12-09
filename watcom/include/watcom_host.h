/*
 * Force-included when the host tools (kconfig, fixdep, ...) are built
 * with Open Watcom, i.e. for a native build on Windows.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#define __attribute__(x)

#ifndef __NT__
/* Open Watcom's Linux C library has only the standard C versions */
# define random rand
# define srandom srand
#endif
