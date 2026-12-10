/*
 * Included before every source file when building with Open Watcom,
 * in place of include/autoconf.h.  Open Watcom only honours one
 * -include option.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */

/* Open Watcom doesn't understand GCC attributes */
#define __attribute__(x)

#include "autoconf.h"
