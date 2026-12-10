/*
 * The printf() family for the Open Watcom builds.
 *
 * Open Watcom's C library converts floating point numbers to about 20
 * significant digits and pads the rest with zeros (2^128 comes out as
 * 340282366920938463450000000000000000000), and it drops the sign of
 * a negative number that rounds to zero ("%.2f" of -0.001 gives
 * "0.00").  Here %e, %f and %g give the exact decimal value, rounded
 * half to even, as glibc and MSVCRT do.  Other conversions are passed
 * to Open Watcom's own vsnprintf(), one at a time.
 *
 * Licensed under GPLv2, see file LICENSE in this source tree.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>
#include <math.h>
#include "watcom_printf.h"

#undef snprintf
#undef sprintf
#undef vsprintf
#undef vsnprintf
#undef printf
#undef fprintf
#undef vprintf
#undef vfprintf

/* --- an output buffer that grows --- */

struct out {
	char *buf;
	size_t len, cap;
	int err;
};

static int out_room(struct out *o, size_t n)
{
	char *p;
	size_t c;

	if (o->err)
		return 0;
	if (o->len + n + 1 > o->cap) {
		c = o->cap ? o->cap : 256;
		while (c < o->len + n + 1)
			c *= 2;
		p = realloc(o->buf, c);
		if (!p) {
			o->err = 1;
			return 0;
		}
		o->buf = p;
		o->cap = c;
	}
	return 1;
}

static void out_mem(struct out *o, const char *s, size_t n)
{
	if (out_room(o, n)) {
		memcpy(o->buf + o->len, s, n);
		o->len += n;
	}
}

static void out_chr(struct out *o, char c, int n)
{
	if (n > 0 && out_room(o, n)) {
		memset(o->buf + o->len, c, n);
		o->len += n;
	}
}

/* one conversion, by Open Watcom's vsnprintf() */
static void out_one(struct out *o, const char *spec, ...)
{
	va_list ap;
	int n;

	va_start(ap, spec);
	n = vsnprintf(NULL, 0, spec, ap);
	va_end(ap);
	if (n < 0) {
		o->err = 1;
		return;
	}
	if (out_room(o, n)) {
		va_start(ap, spec);
		vsnprintf(o->buf + o->len, n + 1, spec, ap);
		va_end(ap);
		o->len += n;
	}
}

/* --- exact decimal digits of a double --- */

#define LIMBS 100	/* base 10^9:  enough for m * 5^1126 */
#define BASE 1000000000UL

static void mul_small(unsigned long *limb, int *n, unsigned long v)
{
	unsigned long long t, carry = 0;
	int i;

	for (i = 0; i < *n; i++) {
		t = (unsigned long long)limb[i] * v + carry;
		limb[i] = (unsigned long)(t % BASE);
		carry = t / BASE;
	}
	while (carry && *n < LIMBS) {
		limb[(*n)++] = (unsigned long)(carry % BASE);
		carry /= BASE;
	}
}

/* x > 0 and finite:  x is 0.DIGITS * 10^*dexp exactly.  Returns the
 * number of digits, without trailing zeros. */
static int exact_digits(double x, char *dig, int *dexp)
{
	unsigned long limb[LIMBS];
	unsigned long long m;
	int n, e, i, j, len;
	double f = frexp(x, &e);

	m = (unsigned long long)ldexp(f, 53);	/* exact */
	e -= 53;			/* x = m * 2^e */
	limb[0] = (unsigned long)(m % BASE);
	limb[1] = (unsigned long)(m / BASE);
	n = limb[1] ? 2 : 1;
	for (i = e; i > 0; i -= 29)
		mul_small(limb, &n, 1UL << (i < 29 ? i : 29));
	/* m * 2^-k = m * 5^k / 10^k */
	for (i = -e; i > 0; i -= 13) {
		unsigned long p5 = 1;
		for (j = 0; j < (i < 13 ? i : 13); j++)
			p5 *= 5;
		mul_small(limb, &n, p5);
	}
	len = sprintf(dig, "%lu", limb[n - 1]);
	for (i = n - 2; i >= 0; i--)
		len += sprintf(dig + len, "%09lu", limb[i]);
	*dexp = len + (e < 0 ? e : 0);
	while (len > 0 && dig[len - 1] == '0')
		len--;
	return len;
}

/* Keep the first keep digits, rounding half to even.  Returns the new
 * number of digits (no trailing zeros);  *dexp goes up when 9s carry. */
static int round_digits(char *d, int len, int keep, int *dexp)
{
	int i, up;

	if (keep >= len)
		return len;
	if (keep < 0)
		return 0;
	if (d[keep] != '5')
		up = d[keep] > '5';
	else {
		up = 0;
		for (i = keep + 1; i < len; i++)
			if (d[i] != '0')
				up = 1;
		if (!up)	/* a tie:  to even */
			up = keep > 0 && ((d[keep - 1] - '0') & 1);
	}
	len = keep;
	if (up) {
		for (i = keep - 1; i >= 0 && d[i] == '9'; i--)
			continue;
		if (i < 0) {
			d[0] = '1';
			len = 1;
			(*dexp)++;
		} else {
			d[i]++;
			len = i + 1;
		}
	}
	while (len > 0 && d[len - 1] == '0')
		len--;
	return len;
}

#define F_MINUS 1
#define F_PLUS  2
#define F_SPACE 4
#define F_ALT   8
#define F_ZERO  16

static char digit_at(const char *d, int len, int i)
{
	return i >= 0 && i < len ? d[i] : '0';
}

/* digits as %f with prec digits after the point */
static char *put_f(char *s, const char *d, int len, int dexp, int prec, int alt)
{
	int i;

	if (dexp <= 0 || len == 0)
		*s++ = '0';
	else
		for (i = 0; i < dexp; i++)
			*s++ = digit_at(d, len, i);
	if (prec > 0 || alt)
		*s++ = '.';
	for (i = 0; i < prec; i++)
		*s++ = digit_at(d, len, (len ? dexp : 0) + i);
	return s;
}

/* digits as %e with prec digits after the point */
static char *put_e(char *s, const char *d, int len, int dexp, int prec,
		int alt, int upper)
{
	int i, x = len ? dexp - 1 : 0;

	*s++ = digit_at(d, len, 0);
	if (prec > 0 || alt)
		*s++ = '.';
	for (i = 1; i <= prec; i++)
		*s++ = digit_at(d, len, i);
	s += sprintf(s, "%c%c%02d", upper ? 'E' : 'e', x < 0 ? '-' : '+',
			x < 0 ? -x : x);
	return s;
}

static void out_float(struct out *o, double x, int flags, int width,
		int prec, char conv)
{
	static char dig[1200];
	unsigned long long bits;
	int upper = conv == 'E' || conv == 'F' || conv == 'G';
	int neg, len = 0, dexp = 0, n;
	char sign = 0, *body, *s;

	memcpy(&bits, &x, sizeof(bits));
	neg = (int)(bits >> 63);
	if (neg)
		sign = '-';
	else if (flags & F_PLUS)
		sign = '+';
	else if (flags & F_SPACE)
		sign = ' ';
	if (prec < 0)
		prec = 6;

	body = malloc(prec + 400);
	if (!body) {
		o->err = 1;
		return;
	}
	s = body;
	if (((bits >> 52) & 0x7ff) == 0x7ff) {	/* inf or nan */
		const char *t = (bits & 0xfffffffffffffULL)
			? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
		strcpy(s, t);
		s += 3;
		flags &= ~F_ZERO;
	} else {
		if (x != 0)
			len = exact_digits(neg ? -x : x, dig, &dexp);
		switch (conv) {
		case 'f':
		case 'F':
			len = round_digits(dig, len, dexp + prec, &dexp);
			s = put_f(s, dig, len, dexp, prec, flags & F_ALT);
			break;
		case 'e':
		case 'E':
			len = round_digits(dig, len, prec + 1, &dexp);
			s = put_e(s, dig, len, dexp, prec, flags & F_ALT, upper);
			break;
		default: {	/* g, G */
			int p = prec ? prec : 1, x10;

			len = round_digits(dig, len, p, &dexp);
			x10 = len ? dexp - 1 : 0;
			if (x10 < p && x10 >= -4)
				s = put_f(s, dig, len, dexp, p - 1 - x10, 1);
			else
				s = put_e(s, dig, len, dexp, p - 1, 1, upper);
			if (!(flags & F_ALT)) {
				/* drop trailing zeros, and a point with nothing after */
				char *e = memchr(body, upper ? 'E' : 'e', s - body);
				char *end = e ? e : s, *t = end;

				while (t > body && t[-1] == '0')
					t--;
				if (t > body && t[-1] == '.')
					t--;
				if (e) {
					memmove(t, e, s - e);
					s = t + (s - e);
				} else {
					s = t;
				}
			}
			break;
		}
		}
	}

	n = (int)(s - body) + (sign != 0);
	if (!(flags & (F_MINUS | F_ZERO)))
		out_chr(o, ' ', width - n);
	if (sign)
		out_chr(o, sign, 1);
	if ((flags & (F_MINUS | F_ZERO)) == F_ZERO)
		out_chr(o, '0', width - n);
	out_mem(o, body, s - body);
	if (flags & F_MINUS)
		out_chr(o, ' ', width - n);
	free(body);
}

/* --- the format string --- */

enum { L_NONE, L_HH, L_H, L_L, L_LL, L_BIG, L_SIZE };

static void format(struct out *o, const char *fmt, va_list ap)
{
	const char *p = fmt, *q, *start;
	char spec[64], *sp;
	int flags, width, prec, length;
	char c;

	while (*p) {
		if (*p != '%') {
			q = strchr(p, '%');
			if (!q)
				q = p + strlen(p);
			out_mem(o, p, q - p);
			p = q;
			continue;
		}
		start = p++;
		if (*p == '%') {
			out_chr(o, '%', 1);
			p++;
			continue;
		}

		flags = 0;
		sp = spec;
		*sp++ = '%';
		for (;; p++) {
			if (*p == '-') flags |= F_MINUS;
			else if (*p == '+') flags |= F_PLUS;
			else if (*p == ' ') flags |= F_SPACE;
			else if (*p == '#') flags |= F_ALT;
			else if (*p == '0') flags |= F_ZERO;
			else if (*p != '\'') break;
			if (sp < spec + 8)
				*sp++ = *p;
		}
		width = 0;
		if (*p == '*') {
			width = va_arg(ap, int);
			if (width < 0) {
				flags |= F_MINUS;
				width = -width;
				*sp++ = '-';
			}
			p++;
		} else {
			while (*p >= '0' && *p <= '9')
				width = width * 10 + (*p++ - '0');
		}
		if (width > 100000)
			width = 100000;
		if (width)
			sp += sprintf(sp, "%d", width);
		prec = -1;
		if (*p == '.') {
			p++;
			prec = 0;
			if (*p == '*') {
				prec = va_arg(ap, int);
				p++;
			} else {
				while (*p >= '0' && *p <= '9')
					prec = prec * 10 + (*p++ - '0');
			}
			if (prec > 100000)
				prec = 100000;
			if (prec >= 0)
				sp += sprintf(sp, ".%d", prec);
		}
		length = L_NONE;
		q = p;
		if (*p == 'h') {
			length = L_H;
			if (*++p == 'h') {
				length = L_HH;
				p++;
			}
		} else if (*p == 'l') {
			length = L_L;
			if (*++p == 'l') {
				length = L_LL;
				p++;
			}
		} else if (*p == 'L') {
			length = L_BIG;
			p++;
		} else if (*p == 'j' || *p == 'q') {
			length = L_LL;
			p++;
		} else if (*p == 'z' || *p == 't') {
			length = L_SIZE;
			p++;
		} else if (*p == 'I') {		/* MSVCRT's I64, I32 and I */
			if (p[1] == '6' && p[2] == '4') {
				length = L_LL;
				p += 3;
			} else if (p[1] == '3' && p[2] == '2') {
				p += 3;
			} else {
				length = L_SIZE;
				p++;
			}
		}
		memcpy(sp, q, p - q);
		sp += p - q;

		c = *p;
		if (c)
			p++;
		*sp++ = c;
		*sp = '\0';
		switch (c) {
		case 'e': case 'E': case 'f': case 'F': case 'g': case 'G':
			if (length == L_BIG)
				out_float(o, (double)va_arg(ap, long double),
						flags, width, prec, c);
			else
				out_float(o, va_arg(ap, double),
						flags, width, prec, c);
			break;
		case 'd': case 'i': case 'o': case 'u': case 'x': case 'X':
		case 'c':
			if (length == L_LL)
				out_one(o, spec, va_arg(ap, long long));
			else if (length == L_L)
				out_one(o, spec, va_arg(ap, long));
			else if (length == L_SIZE)
				out_one(o, spec, va_arg(ap, size_t));
			else
				out_one(o, spec, va_arg(ap, int));
			break;
		case 's': case 'p':
			out_one(o, spec, va_arg(ap, void *));
			break;
		case 'a': case 'A':
			out_one(o, spec, va_arg(ap, double));
			break;
		case 'n': {
			void *ptr = va_arg(ap, void *);
			if (length == L_HH)
				*(signed char *)ptr = (signed char)o->len;
			else if (length == L_H)
				*(short *)ptr = (short)o->len;
			else if (length == L_LL)
				*(long long *)ptr = o->len;
			else if (length == L_L)
				*(long *)ptr = (long)o->len;
			else
				*(int *)ptr = (int)o->len;
			break;
		}
		default:	/* not a conversion we know:  as it is */
			out_mem(o, start, p - start);
			break;
		}
	}
}

/* --- the printf() family --- */

int bb_watcom_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
	struct out o = { NULL, 0, 0, 0 };
	size_t n;

	format(&o, fmt, ap);
	if (o.err || o.len > INT_MAX) {
		free(o.buf);
		return -1;
	}
	if (size) {
		n = o.len < size - 1 ? o.len : size - 1;
		if (n)
			memcpy(buf, o.buf, n);
		buf[n] = '\0';
	}
	free(o.buf);
	return (int)o.len;
}

int bb_watcom_snprintf(char *buf, size_t size, const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = bb_watcom_vsnprintf(buf, size, fmt, ap);
	va_end(ap);
	return n;
}

int bb_watcom_vsprintf(char *buf, const char *fmt, va_list ap)
{
	return bb_watcom_vsnprintf(buf, INT_MAX, fmt, ap);
}

int bb_watcom_sprintf(char *buf, const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = bb_watcom_vsnprintf(buf, INT_MAX, fmt, ap);
	va_end(ap);
	return n;
}

int bb_watcom_vfprintf(FILE *f, const char *fmt, va_list ap)
{
	struct out o = { NULL, 0, 0, 0 };
	int n = -1;

	format(&o, fmt, ap);
	if (!o.err && o.len <= INT_MAX) {
		n = (int)o.len;
		if (o.len && fwrite(o.buf, 1, o.len, f) != o.len)
			n = -1;
	}
	free(o.buf);
	return n;
}

int bb_watcom_fprintf(FILE *f, const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = bb_watcom_vfprintf(f, fmt, ap);
	va_end(ap);
	return n;
}

int bb_watcom_vprintf(const char *fmt, va_list ap)
{
	return bb_watcom_vfprintf(stdout, fmt, ap);
}

int bb_watcom_printf(const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = bb_watcom_vfprintf(stdout, fmt, ap);
	va_end(ap);
	return n;
}
