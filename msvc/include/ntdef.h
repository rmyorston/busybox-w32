/*
 * The Windows SDK's <ntdef.h> clashes with <windows.h>:  provide just
 * what win32/mingw.c needs from it, as for Open Watcom.
 */
#include "../../watcom/nt/ntdef.h"
