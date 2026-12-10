/*
 * The printf() family for the Open Watcom builds:  exact conversions
 * of floating point numbers (see watcom/printf.c).
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#ifndef WATCOM_PRINTF_H
#define WATCOM_PRINTF_H 1

#include <stdio.h>
#include <stdarg.h>

int bb_watcom_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int bb_watcom_snprintf(char *buf, size_t size, const char *fmt, ...);
int bb_watcom_vsprintf(char *buf, const char *fmt, va_list ap);
int bb_watcom_sprintf(char *buf, const char *fmt, ...);
int bb_watcom_vfprintf(FILE *f, const char *fmt, va_list ap);
int bb_watcom_fprintf(FILE *f, const char *fmt, ...);
int bb_watcom_vprintf(const char *fmt, va_list ap);
int bb_watcom_printf(const char *fmt, ...);

#define snprintf bb_watcom_snprintf
#define sprintf bb_watcom_sprintf
#define vsprintf bb_watcom_vsprintf
/* The Windows build has its own wrappers for these in mingw.h, which
 * call bb_watcom_vsnprintf() and bb_watcom_vfprintf() */
#ifndef WATCOM_PRINTF_SPRINTF_ONLY
# define vsnprintf bb_watcom_vsnprintf
# define vfprintf bb_watcom_vfprintf
# define vprintf bb_watcom_vprintf
# define fprintf bb_watcom_fprintf
# define printf bb_watcom_printf
#endif

#endif
