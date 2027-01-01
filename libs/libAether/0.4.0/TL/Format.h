/* libAether formatting helpers.
 *
 * `catpp_format_ptr` is the single library routine for `%p`. It renders
 * uppercase hex digits at the selected pointer width, with no `0x` prefix and
 * all zeros for null. It does not call the platform C library.
 *
 * `catpp_printf` scans a format string at run time. Each `%p` conversion goes
 * through `catpp_format_ptr`; every other conversion is delegated to the C
 * library `printf` with the same conversion spec.
 */
#ifndef CATPP_FORMAT_H
#define CATPP_FORMAT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void catpp_format_ptr(char* out, unsigned long long value, int bits) {
    int digits = 16;
    int k;
    if (bits > 0 && bits <= 64) {
        digits = bits / 4;
        if (digits < 1) { digits = 1; }
    }
    if (digits > 16) { digits = 16; }
    if (bits > 0 && bits <= 32) {
        value = value & 0xFFFFFFFFull;
    }
    for (k = digits - 1; k >= 0; k = k - 1) {
        unsigned int nib = (unsigned int)((value >> (k * 4)) & 0xFull);
        char ch;
        if (nib < 10u) { ch = (char)('0' + nib); }
        else { ch = (char)('A' + (nib - 10u)); }
        out[digits - 1 - k] = ch;
    }
    out[digits] = 0;
}

/* Test-only build-time override: CATPP_PTR_BITS=32 or 64. Returns 0 when the
 * target pointer width should be used. */
static int catpp_ptr_bits_override(void) {
    const char* v = getenv("CATPP_PTR_BITS");
    if (v == NULL) { return 0; }
    if (strcmp(v, "32") == 0) { return 32; }
    if (strcmp(v, "64") == 0) { return 64; }
    return 0;
}

static int catpp_ptr_bits_default(void) {
    int ov = catpp_ptr_bits_override();
    if (ov > 0) { return ov; }
    return (int)(sizeof(void*) * 8);
}

static int catpp_printf(int ptr_bits, const char* fmt, ...) {
    va_list ap;
    const char* p;
    int total = 0;
    if (fmt == NULL) { return 0; }
    va_start(ap, fmt);
    p = fmt;
    while (*p != '\0') {
        if (*p != '%') {
            if (fputc(*p, stdout) == EOF) { total = -1; break; }
            total = total + 1;
            p = p + 1;
            continue;
        }
        if (p[1] == '%') {
            if (fputc('%', stdout) == EOF) { total = -1; break; }
            total = total + 1;
            p = p + 2;
            continue;
        }
        {
            char spec[80];
            size_t sl = 0;
            const char* q = p + 1;
            const char* lenp;
            size_t llen;
            char conv;
            int r = 0;
            spec[sl++] = '%';
            while (*q != '\0' && strchr("-+ #0'", *q) != NULL) {
                if (sl + 2 < sizeof(spec)) { spec[sl++] = *q; }
                q = q + 1;
            }
            if (*q == '*') {
                int w = va_arg(ap, int);
                char num[32];
                size_t nl;
                snprintf(num, sizeof(num), "%d", w);
                nl = strlen(num);
                if (sl + nl + 2 < sizeof(spec)) {
                    memcpy(spec + sl, num, nl);
                    sl = sl + nl;
                }
                q = q + 1;
            } else {
                while (*q >= '0' && *q <= '9') {
                    if (sl + 2 < sizeof(spec)) { spec[sl++] = *q; }
                    q = q + 1;
                }
            }
            if (*q == '.') {
                if (sl + 2 < sizeof(spec)) { spec[sl++] = '.'; }
                q = q + 1;
                if (*q == '*') {
                    int pr = va_arg(ap, int);
                    if (pr >= 0) {
                        char num[32];
                        size_t nl;
                        snprintf(num, sizeof(num), "%d", pr);
                        nl = strlen(num);
                        if (sl + nl + 2 < sizeof(spec)) {
                            memcpy(spec + sl, num, nl);
                            sl = sl + nl;
                        }
                    }
                    q = q + 1;
                } else {
                    while (*q >= '0' && *q <= '9') {
                        if (sl + 2 < sizeof(spec)) { spec[sl++] = *q; }
                        q = q + 1;
                    }
                }
            }
            lenp = q;
            if (*q == 'h') { q = q + 1; if (*q == 'h') { q = q + 1; } }
            else if (*q == 'l') { q = q + 1; if (*q == 'l') { q = q + 1; } }
            else if (*q == 'j') { q = q + 1; }
            else if (*q == 'z') { q = q + 1; }
            else if (*q == 't') { q = q + 1; }
            else if (*q == 'L') { q = q + 1; }
            llen = (size_t)(q - lenp);
            if (sl + llen + 2 < sizeof(spec)) {
                memcpy(spec + sl, lenp, llen);
                sl = sl + llen;
            }
            conv = *q;
            if (conv == '\0') {
                spec[sl] = 0;
                if (fputs(spec, stdout) == EOF) { total = -1; }
                break;
            }
            q = q + 1;
            if (conv == 'p' || conv == 'P') {
                void* pv = va_arg(ap, void*);
                char outbuf[17];
                catpp_format_ptr(outbuf, (unsigned long long)(uintptr_t)pv, ptr_bits);
                if (fputs(outbuf, stdout) == EOF) { total = -1; break; }
                total = total + (int)strlen(outbuf);
                p = q;
                continue;
            }
            if (conv == '%') {
                if (fputc('%', stdout) == EOF) { total = -1; break; }
                total = total + 1;
                p = q;
                continue;
            }
            if (sl + 2 < sizeof(spec)) { spec[sl++] = conv; }
            spec[sl] = 0;
            {
                size_t ll = llen;
                char l1 = ll > 0 ? lenp[0] : 0;
                char l2 = ll > 1 ? lenp[1] : 0;
                if (conv == 'd' || conv == 'i') {
                    if (ll == 2 || ll == 1) { r = printf(spec, va_arg(ap, int)); }
                    else if (l1 == 'l' && l2 == 'l') { r = printf(spec, va_arg(ap, long long)); }
                    else if (l1 == 'l') { r = printf(spec, va_arg(ap, long)); }
                    else if (l1 == 'j') { r = printf(spec, va_arg(ap, intmax_t)); }
                    else if (l1 == 'z' || l1 == 't') { r = printf(spec, va_arg(ap, ptrdiff_t)); }
                    else { r = printf(spec, va_arg(ap, int)); }
                } else if (conv == 'u' || conv == 'o' || conv == 'x' || conv == 'X') {
                    if (ll == 2 || ll == 1) { r = printf(spec, va_arg(ap, unsigned int)); }
                    else if (l1 == 'l' && l2 == 'l') { r = printf(spec, va_arg(ap, unsigned long long)); }
                    else if (l1 == 'l') { r = printf(spec, va_arg(ap, unsigned long)); }
                    else if (l1 == 'j') { r = printf(spec, va_arg(ap, uintmax_t)); }
                    else if (l1 == 'z' || l1 == 't') { r = printf(spec, va_arg(ap, size_t)); }
                    else { r = printf(spec, va_arg(ap, unsigned int)); }
                } else if (conv == 'c') {
                    r = printf(spec, va_arg(ap, int));
                } else if (conv == 's') {
                    r = printf(spec, va_arg(ap, char*));
                } else if (conv == 'f' || conv == 'F' || conv == 'e' || conv == 'E' || conv == 'g' || conv == 'G' || conv == 'a' || conv == 'A') {
                    if (l1 == 'L') { r = printf(spec, va_arg(ap, long double)); }
                    else { r = printf(spec, va_arg(ap, double)); }
                } else if (conv == 'n') {
                    r = 0;
                    printf(spec, va_arg(ap, void*));
                } else {
                    if (fputs(spec, stdout) == EOF) { total = -1; break; }
                    r = 0;
                }
            }
            if (r < 0) { total = r; break; }
            total = total + r;
            p = q;
            continue;
        }
    }
    va_end(ap);
    return total;
}

#endif
