/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The few C library functions the mruby/c VM calls, for wasm32-freestanding (no libc, no heap).
 * Headers: port/vibe/freestanding/. Plain and small rather than fast; nothing here is on the audio path.
 * malloc/free are deliberately absent: mruby/c allocates from the static heap given to mrbc_init.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <limits.h>
#include "string.h"
#include "stdlib.h"
#include "stdio.h"

/* ---- string.h ---- */

void *memcpy(void *d, const void *s, size_t n) { return __builtin_memcpy(d, s, n); }   /* memory.copy */
void *memmove(void *d, const void *s, size_t n) { return __builtin_memmove(d, s, n); }
void *memset(void *d, int c, size_t n) { return __builtin_memset(d, c, n); }   /* memory.fill (bulk memory) */
int memcmp(const void *a, const void *b, size_t n) {
  const unsigned char *x = a, *y = b;
  for (; n; n--, x++, y++) if (*x != *y) return *x - *y;
  return 0;
}
void *memchr(const void *s, int c, size_t n) {
  const unsigned char *p = s;
  for (; n; n--, p++) if (*p == (unsigned char)c) return (void *)p;
  return NULL;
}
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
int strcmp(const char *a, const char *b) {
  while (*a && *a == *b) a++, b++;
  return (unsigned char)*a - (unsigned char)*b;
}
int strncmp(const char *a, const char *b, size_t n) {
  for (; n; n--, a++, b++) {
    if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
    if (!*a) return 0;
  }
  return 0;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n) {
  char *r = d;
  for (; n && *s; n--) *d++ = *s++;
  for (; n; n--) *d++ = 0;
  return r;
}
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strchr(const char *s, int c) {
  for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; }
}
char *strrchr(const char *s, int c) {
  const char *r = NULL;
  for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; }
}
char *strstr(const char *h, const char *n) {
  size_t k = strlen(n);
  if (!k) return (char *)h;
  for (; *h; h++) if (*h == *n && !strncmp(h, n, k)) return (char *)h;
  return NULL;
}
char *strpbrk(const char *s, const char *accept) {
  for (; *s; s++) if (strchr(accept, *s)) return (char *)s;
  return NULL;
}

/* ---- stdlib.h ---- */

int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
long long llabs(long long x) { return x < 0 ? -x : x; }

static int digit_of(int c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'z') return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  return 99;
}
static int is_space(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

unsigned long long strtoull(const char *s, char **end, int base) {
  const char *p = s;
  int neg = 0, any = 0;
  unsigned long long v = 0;
  while (is_space(*p)) p++;
  if (*p == '+' || *p == '-') neg = *p++ == '-';
  if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { p += 2; base = 16; }
  else if (base == 0 && p[0] == '0') base = 8;
  else if (base == 0) base = 10;
  for (int d; (d = digit_of(*p)) < base; p++) { v = v * (unsigned)base + (unsigned)d; any = 1; }
  if (end) *end = (char *)(any ? p : s);
  return neg ? (unsigned long long)(-(long long)v) : v;
}
long long strtoll(const char *s, char **end, int base) { return (long long)strtoull(s, end, base); }
unsigned long strtoul(const char *s, char **end, int base) { return (unsigned long)strtoull(s, end, base); }
long strtol(const char *s, char **end, int base) { return (long)strtoull(s, end, base); }
int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }

static double pow10i(int e) {
  double r = 1, b = 10;
  int n = e < 0 ? -e : e;
  for (; n; n >>= 1, b *= b) if (n & 1) r *= b;
  return e < 0 ? 1 / r : r;
}

double strtod(const char *s, char **end) {
  const char *p = s;
  int neg = 0, any = 0, exp10 = 0;
  double v = 0;
  while (is_space(*p)) p++;
  if (*p == '+' || *p == '-') neg = *p++ == '-';
  for (; *p >= '0' && *p <= '9'; p++, any = 1) v = v * 10 + (*p - '0');
  if (*p == '.') {
    p++;
    for (; *p >= '0' && *p <= '9'; p++, any = 1) { v = v * 10 + (*p - '0'); exp10--; }
  }
  if (any && (*p == 'e' || *p == 'E')) {
    const char *q = p + 1;
    int eneg = 0, e = 0, eany = 0;
    if (*q == '+' || *q == '-') eneg = *q++ == '-';
    for (; *q >= '0' && *q <= '9'; q++, eany = 1) if (e < 10000) e = e * 10 + (*q - '0');
    if (eany) { exp10 += eneg ? -e : e; p = q; }
  }
  if (end) *end = (char *)(any ? p : s);
  if (exp10 < -300) { v *= pow10i(-300); exp10 += 300; }
  v *= pow10i(exp10);
  return neg ? -v : v;
}
double atof(const char *s) { return strtod(s, NULL); }

void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void *, const void *)) {
  unsigned char *a = base;                           /* insertion sort: n is small wherever the VM sorts */
  for (size_t i = 1; i < n; i++)
    for (size_t j = i; j > 0 && cmp(a + (j - 1) * sz, a + j * sz) > 0; j--)
      for (size_t k = 0; k < sz; k++) {
        unsigned char t = a[(j - 1) * sz + k]; a[(j - 1) * sz + k] = a[j * sz + k]; a[j * sz + k] = t;
      }
}

void abort(void) { __builtin_trap(); }
void exit(int status) { (void)status; __builtin_trap(); }

/* ---- assert.h ---- */

void vibe_log(const char *text);
void pvf_assert_fail(const char *expr, const char *file, int line) {
  (void)file; (void)line;
  vibe_log("assertion failed:");
  vibe_log(expr);
  __builtin_trap();
}

/* ---- stdio.h: vsnprintf with %d %i %u %x %X %o %c %s %p %f %e %g %% (flags - + space 0 #, width, .prec) ---- */

typedef struct { char *p, *end; size_t n; } out_t;

static void put(out_t *o, char c) { if (o->p < o->end) *o->p++ = c; o->n++; }

static void put_field(out_t *o, const char *s, int len, int width, int left, char pad, char sign) {
  int total = len + (sign ? 1 : 0);
  if (!left && pad == ' ') for (int i = total; i < width; i++) put(o, ' ');
  if (sign) put(o, sign);
  if (!left && pad == '0') for (int i = total; i < width; i++) put(o, '0');
  for (int i = 0; i < len; i++) put(o, s[i]);
  if (left) for (int i = total; i < width; i++) put(o, ' ');
}

static int utoa_base(char *buf, unsigned long long v, unsigned base, int upper) {
  char tmp[32];
  int n = 0;
  do { unsigned d = (unsigned)(v % base); tmp[n++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10); v /= base; } while (v);
  for (int i = 0; i < n; i++) buf[i] = tmp[n - 1 - i];
  return n;
}

/* digits of v (>= 0) with prec decimals, fixed notation; returns length. v < 1e18 (else the caller uses %e). */
static int fmt_fixed(char *buf, double v, int prec, int alt) {
  double scale = pow10i(prec);
  double r = v * scale + 0.5;
  unsigned long long whole = (unsigned long long)(r / scale);
  unsigned long long frac = (unsigned long long)(r - (double)whole * scale);
  unsigned long long sc = (unsigned long long)scale;
  if (frac >= sc) { whole++; frac -= sc; }
  int n = utoa_base(buf, whole, 10, 0);
  if (prec > 0 || alt) buf[n++] = '.';
  for (int i = prec - 1; i >= 0; i--) { buf[n + i] = (char)('0' + frac % 10); frac /= 10; }
  return n + prec;
}

static int decimal_exponent(double v) {        /* floor(log10(v)) for v > 0 */
  int e = 0;
  while (v >= 10) { v /= 10; e++; }
  while (v < 1) { v *= 10; e--; }
  return e;
}

static int fmt_exp(char *buf, double v, int prec, int alt, int upper) {
  int e = v > 0 ? decimal_exponent(v) : 0;
  double m = v > 0 ? v / pow10i(e) : 0;
  char mb[40];
  int n = fmt_fixed(mb, m, prec, alt);
  if (mb[0] == '1' && mb[1] == '0') {          /* 9.99.. rounded up to 10.0.. */
    e++; m = v / pow10i(e); n = fmt_fixed(mb, m, prec, alt);
  }
  __builtin_memcpy(buf, mb, (size_t)n);
  buf[n++] = upper ? 'E' : 'e';
  buf[n++] = e < 0 ? '-' : '+';
  if (e < 0) e = -e;
  if (e < 10) buf[n++] = '0';
  n += utoa_base(buf + n, (unsigned)e, 10, 0);
  return n;
}

static int strip_zeros(char *buf, int n) {     /* %g without '#': drop trailing zeros (and a lone '.') */
  int dot = -1, epos = n;
  for (int i = 0; i < n; i++) { if (buf[i] == '.') dot = i; if (buf[i] == 'e' || buf[i] == 'E') { epos = i; break; } }
  if (dot < 0) return n;
  int k = epos;
  while (k > dot + 1 && buf[k - 1] == '0') k--;
  if (k == dot + 1) k = dot;
  __builtin_memmove(buf + k, buf + epos, (size_t)(n - epos));
  return k + (n - epos);
}

static int fmt_double(char *buf, double v, char conv, int prec, int alt) {
  int upper = conv == 'E' || conv == 'G' || conv == 'F';
  if (__builtin_isnan(v)) { __builtin_memcpy(buf, upper ? "NAN" : "nan", 3); return 3; }
  if (__builtin_isinf(v)) { __builtin_memcpy(buf, upper ? "INF" : "inf", 3); return 3; }
  if (prec < 0) prec = 6;
  if (prec > 17) prec = 17;
  if (conv == 'f' || conv == 'F') {
    if (v >= 1e18) return fmt_exp(buf, v, prec, alt, upper);
    return fmt_fixed(buf, v, prec, alt);
  }
  if (conv == 'e' || conv == 'E') return fmt_exp(buf, v, prec, alt, upper);
  /* %g */
  if (prec == 0) prec = 1;
  char tb[48];
  int x = 0;
  if (v > 0) {                                  /* the exponent %e would print, after rounding */
    int tn = fmt_exp(tb, v, prec - 1, 0, 0);
    int i = 0;
    while (i < tn && tb[i] != 'e') i++;
    int s = tb[i + 1] == '-' ? -1 : 1;
    x = 0;
    for (i += 2; i < tn; i++) x = x * 10 + (tb[i] - '0');
    x *= s;
  }
  int n = (x < prec && x >= -4) ? fmt_fixed(buf, v, prec - 1 - x, alt) : fmt_exp(buf, v, prec - 1, alt, upper);
  return alt ? n : strip_zeros(buf, n);
}

int vsnprintf(char *s, size_t size, const char *fmt, va_list ap) {
  out_t o = { s, s + (size ? size - 1 : 0), 0 };
  for (; *fmt; fmt++) {
    if (*fmt != '%') { put(&o, *fmt); continue; }
    fmt++;
    int left = 0, plus = 0, space = 0, zero = 0, alt = 0, width = 0, prec = -1, lng = 0;
    for (;; fmt++) {
      if (*fmt == '-') left = 1; else if (*fmt == '+') plus = 1; else if (*fmt == ' ') space = 1;
      else if (*fmt == '0') zero = 1; else if (*fmt == '#') alt = 1; else break;
    }
    if (*fmt == '*') { width = va_arg(ap, int); if (width < 0) { left = 1; width = -width; } fmt++; }
    else while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
    if (*fmt == '.') {
      fmt++; prec = 0;
      if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
      else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
    }
    while (*fmt == 'l' || *fmt == 'h' || *fmt == 'z' || *fmt == 'j' || *fmt == 't') { if (*fmt == 'l' || *fmt == 'z' || *fmt == 'j' || *fmt == 't') lng++; fmt++; }
    char buf[64], sign = 0;
    int n = 0;
    char pad = (zero && !left) ? '0' : ' ';
    switch (*fmt) {
    case 'd': case 'i': {
      long long v = lng >= 2 ? va_arg(ap, long long) : lng == 1 ? va_arg(ap, long) : va_arg(ap, int);
      unsigned long long u = v < 0 ? (unsigned long long)(-v) : (unsigned long long)v;
      sign = v < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
      n = utoa_base(buf, u, 10, 0);
      if (prec >= 0) pad = ' ';
      put_field(&o, buf, n, width, left, pad, sign);
      break;
    }
    case 'u': case 'x': case 'X': case 'o': {
      unsigned long long u = lng >= 2 ? va_arg(ap, unsigned long long) : lng == 1 ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
      unsigned base = *fmt == 'o' ? 8 : *fmt == 'u' ? 10 : 16;
      n = utoa_base(buf, u, base, *fmt == 'X');
      while (prec > n && n < 60) { __builtin_memmove(buf + 1, buf, (size_t)n); buf[0] = '0'; n++; }
      put_field(&o, buf, n, width, left, pad, 0);
      break;
    }
    case 'p': {
      uintptr_t u = (uintptr_t)va_arg(ap, void *);
      buf[0] = '0'; buf[1] = 'x';
      n = 2 + utoa_base(buf + 2, u, 16, 0);
      put_field(&o, buf, n, width, left, ' ', 0);
      break;
    }
    case 'c': buf[0] = (char)va_arg(ap, int); put_field(&o, buf, 1, width, left, ' ', 0); break;
    case 's': {
      const char *str = va_arg(ap, const char *);
      if (!str) str = "(null)";
      int len = 0;
      while (str[len] && (prec < 0 || len < prec)) len++;
      put_field(&o, str, len, width, left, ' ', 0);
      break;
    }
    case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': {
      double v = va_arg(ap, double);
      int neg = __builtin_signbit(v) && !__builtin_isnan(v);
      if (neg) v = -v;
      sign = neg ? '-' : plus ? '+' : space ? ' ' : 0;
      n = fmt_double(buf, v, *fmt, prec, alt);
      if (!__builtin_isfinite(v)) pad = ' ';
      put_field(&o, buf, n, width, left, pad, sign);
      break;
    }
    case '%': put(&o, '%'); break;
    case 0: fmt--; break;
    default: put(&o, '%'); put(&o, *fmt); break;
    }
  }
  if (size) *o.p = 0;
  return (int)(o.n > INT_MAX ? INT_MAX : o.n);
}

int snprintf(char *s, size_t n, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsnprintf(s, n, fmt, ap);
  va_end(ap);
  return r;
}

int sprintf(char *s, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int r = vsnprintf(s, (size_t)INT_MAX, fmt, ap);
  va_end(ap);
  return r;
}

/* ---- math.h: the little the gems need (picoruby-psg's tuning: pow), in double, no libm ---- */

#include "math.h"

double fabs(double x) { return __builtin_fabs(x); }
double floor(double x) { return __builtin_floor(x); }
double ceil(double x) { return __builtin_ceil(x); }
double trunc(double x) { return __builtin_trunc(x); }
double sqrt(double x) { return __builtin_sqrt(x); }
double round(double x) { return x < 0 ? -__builtin_floor(-x + 0.5) : __builtin_floor(x + 0.5); }

#define LN2_D 0.69314718055994530942

double exp(double x) {                     /* 2^k * e^r, |r| <= ln2/2, Taylor to r^13 */
  if (x > 709) return __builtin_inf();
  if (x < -745) return 0;
  double kd = __builtin_floor(x / LN2_D + 0.5);
  double r = x - kd * LN2_D, term = 1, sum = 1;
  for (int i = 1; i <= 13; i++) { term *= r / i; sum += term; }
  union { double d; uint64_t u; } s = { 1.0 };
  int k = (int)kd;
  while (k > 1000) { sum *= 0x1p1000; k -= 1000; }
  while (k < -1000) { sum *= 0x1p-1000; k += 1000; }
  s.u = (uint64_t)(k + 1023) << 52;
  return sum * s.d;
}

double log(double x) {                     /* x = m * 2^e, m in [sqrt(1/2), sqrt(2)): 2 atanh((m-1)/(m+1)) */
  if (x < 0 || __builtin_isnan(x)) return __builtin_nan("");
  if (x == 0) return -__builtin_inf();
  if (__builtin_isinf(x)) return x;
  union { double d; uint64_t u; } v = { x };
  int e = (int)((v.u >> 52) & 0x7FF) - 1023;
  if (e == -1023) { v.d = x * 0x1p52; e = (int)((v.u >> 52) & 0x7FF) - 1023 - 52; }   /* subnormal */
  v.u = (v.u & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull;
  double m = v.d;
  if (m > 1.41421356237309504880) { m *= 0.5; e++; }
  double z = (m - 1) / (m + 1), z2 = z * z, term = z, sum = 0;
  for (int i = 1; i < 40; i += 2) { sum += term / i; term *= z2; }
  return 2 * sum + e * LN2_D;
}

double log2(double x) { return log(x) * 1.44269504088896340736; }
double log10(double x) { return log(x) * 0.43429448190325182765; }

double pow(double x, double y) {
  if (y == 0) return 1;
  if (x == 0) return y > 0 ? 0 : __builtin_inf();
  if (x < 0) {                               /* only integer powers of a negative number */
    double yi = __builtin_trunc(y);
    if (yi != y) return __builtin_nan("");
    double r = exp(y * log(-x));
    return ((long long)yi & 1) ? -r : r;
  }
  return exp(y * log(x));
}
