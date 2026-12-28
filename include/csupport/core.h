/* Catpp v0 C support part: core.h. Included by csupport.h and, in size mode, directly by generated C. */
#ifndef CATPP_CSUPPORT_CORE_H
#define CATPP_CSUPPORT_CORE_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <wchar.h>
#endif

/* Routed print (libAether::v0::print). The X++ side declares
 * `extern("C") { void print(c8* fmt, ...); }`; the C call lands on `print`. */
static void catpp_print(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static void print(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

/* Zeroed memory with the requested alignment. malloc already returns memory
 * aligned for any object type (max_align_t), which covers alignof(T) for every
 * X++ type; the align argument is kept for the contract and for a future
 * over-aligned allocator. */
static unsigned char* catpp_alloc_zero(unsigned long long size, unsigned long long align) {
    void* p;
    (void)align;
    if (size == 0) {
        size = 1;
    }
    p = malloc((size_t)size);
    if (p != NULL) {
        memset(p, 0, (size_t)size);
    }
    return (unsigned char*)p;
}

/* Grow helper: allocate new zeroed memory, copy min(old, new) bytes, free
 * the old pointer. Returns NULL on failure and leaves the old block alone. */
static unsigned char* catpp_resize(unsigned char* old_ptr, unsigned long long old_size,
                                   unsigned long long new_size, unsigned long long align) {
    unsigned char* p = catpp_alloc_zero(new_size, align);
    if (p == NULL) {
        return NULL;
    }
    if (old_ptr != NULL) {
        unsigned long long n = old_size < new_size ? old_size : new_size;
        if (n != 0) {
            memcpy(p, old_ptr, (size_t)n);
        }
        free(old_ptr);
    }
    return p;
}

static void catpp_free(void* p) {
    free(p);
}
static void catpp_out(const char* s) {
    if (s != NULL) {
        fputs(s, stdout);
    }
}

static void catpp_out_n(const char* s, unsigned long long n) {
    if (s != NULL && n != 0) {
        fwrite(s, 1, (size_t)n, stdout);
    }
}

static void catpp_err(const char* s) {
    if (s != NULL) {
        fputs(s, stderr);
    }
}

static void catpp_err_n(const char* s, unsigned long long n) {
    if (s != NULL && n != 0) {
        fwrite(s, 1, (size_t)n, stderr);
    }
}
static unsigned long long catpp_f64_bits(double v) {
    unsigned long long u = 0;
    memcpy(&u, &v, sizeof(u));
    return u;
}

static double catpp_f64_from_bits(unsigned long long u) {
    double v = 0.0;
    memcpy(&v, &u, sizeof(v));
    return v;
}

static const char* catpp_getenv(const char* name) {
    return name != NULL ? getenv(name) : NULL;
}

#endif
