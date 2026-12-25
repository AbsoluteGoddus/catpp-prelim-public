/* Catpp v0 C support helpers.
 * Small static functions included by the generated C file (AetherC emits the
 * same helpers itself for user programs). Static, so one generated C file can
 * include this header through several X++ modules without clashes.
 */
#ifndef CATPP_CSUPPORT_H
#define CATPP_CSUPPORT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

/* Reads a whole file into malloc memory with a trailing NUL. Returns NULL on
 * failure. *out_len is the byte count without the NUL. */
static char* catpp_read_file(const char* path, unsigned long long* out_len) {
    FILE* f;
    long sz;
    char* buf;
    size_t got;
    if (out_len != NULL) {
        *out_len = 0;
    }
    if (path == NULL) {
        return NULL;
    }
    f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    buf = (char*)malloc((size_t)sz + 1);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = '\0';
    if (out_len != NULL) {
        *out_len = (unsigned long long)got;
    }
    return buf;
}

/* Writes len bytes to path. Returns 0 on success, -1 on failure. */
static int catpp_write_file(const char* path, const char* data, unsigned long long len) {
    FILE* f;
    size_t put;
    int bad = 0;
    if (path == NULL) {
        return -1;
    }
    f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    put = len != 0 ? fwrite(data, 1, (size_t)len, f) : 0;
    if (put != (size_t)len || ferror(f)) {
        bad = 1;
    }
    if (fclose(f) != 0) {
        bad = 1;
    }
    return bad ? -1 : 0;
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

/* ------------------------------------------------------------------------
 * Test runner helpers (tests/tester.xpp). Not used by generated programs.
 * ---------------------------------------------------------------------- */
#include <sys/stat.h>
#include <dirent.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

/* 1 when path exists, 0 otherwise. */
static int catpp_file_exists(const char* path) {
    struct stat st;
    if (path == NULL) {
        return 0;
    }
    return stat(path, &st) == 0 ? 1 : 0;
}

/* Creates one folder. Returns 0 if it exists after the call, -1 on failure. */
static int catpp_mkdir(const char* dir) {
    if (dir == NULL) {
        return -1;
    }
#ifdef _WIN32
    if (_mkdir(dir) == 0) {
        return 0;
    }
#else
    if (mkdir(dir, 0777) == 0) {
        return 0;
    }
#endif
    return catpp_file_exists(dir) ? 0 : -1;
}

#ifdef _WIN32
/* Minimal Win32 file metadata declaration, kept local so that generated C
 * programs can declare Windows APIs themselves without clashes. */
typedef struct CatppWinFileTime {
    unsigned long lo;
    unsigned long hi;
} CatppWinFileTime;
typedef struct CatppWinFileAttr {
    unsigned long attrs;
    CatppWinFileTime ctime;
    CatppWinFileTime atime;
    CatppWinFileTime wtime;
    unsigned long size_hi;
    unsigned long size_lo;
} CatppWinFileAttr;
__declspec(dllimport) int __stdcall GetFileAttributesExA();
__declspec(dllimport) int __stdcall MoveFileExA();
#endif

/* File size and modification stamp for the parsed-include cache. Returns 1 on
 * success. mtime uses 100 ns ticks on Windows and nanoseconds elsewhere. */
static int catpp_file_stamp(const char* path, unsigned long long* out_size, unsigned long long* out_mtime) {
    if (path == NULL || out_size == NULL || out_mtime == NULL) {
        return 0;
    }
#ifdef _WIN32
    CatppWinFileAttr d;
    memset(&d, 0, sizeof(d));
    if (!GetFileAttributesExA(path, 0, &d)) {
        return 0;
    }
    *out_size = ((unsigned long long)d.size_hi << 32) | (unsigned long long)d.size_lo;
    *out_mtime = ((unsigned long long)d.wtime.hi << 32) | (unsigned long long)d.wtime.lo;
    return 1;
#else
    struct stat st;
    if (stat(path, &st) != 0) {
        return 0;
    }
    *out_size = (unsigned long long)st.st_size;
#if defined(__APPLE__)
    *out_mtime = (unsigned long long)st.st_mtimespec.tv_sec * 1000000000ULL + (unsigned long long)st.st_mtimespec.tv_nsec;
#else
    *out_mtime = (unsigned long long)st.st_mtim.tv_sec * 1000000000ULL + (unsigned long long)st.st_mtim.tv_nsec;
#endif
    return 1;
#endif
}

/* Creates a folder and its missing parents. Returns 0 if it exists. */
static int catpp_mkdir_p(const char* dir) {
    char tmp[1024];
    size_t n;
    size_t i;
    char saved;
    if (dir == NULL || dir[0] == '\0') {
        return -1;
    }
    n = strlen(dir);
    if (n >= sizeof(tmp)) {
        return -1;
    }
    memcpy(tmp, dir, n + 1);
    for (i = 1; i < n; i++) {
        if (tmp[i] == '/' || tmp[i] == '\\') {
            saved = tmp[i];
            tmp[i] = '\0';
            if (!(i == 1 && tmp[0] == ':')) {
                if (catpp_mkdir(tmp) != 0) {
                    tmp[i] = saved;
                    return -1;
                }
            }
            tmp[i] = saved;
        }
    }
    return catpp_mkdir(tmp);
}

static int catpp_rename_replace(const char* from, const char* to) {
    if (from == NULL || to == NULL) {
        return -1;
    }
#ifdef _WIN32
    return MoveFileExA(from, to, 1UL) ? 0 : -1;
#else
    return rename(from, to) == 0 ? 0 : -1;
#endif
}

static int catpp_remove_file(const char* path) {
    if (path == NULL) {
        return -1;
    }
    return remove(path) == 0 ? 0 : -1;
}

static char* catpp_cache_path(const char* dir, const char* name) {
    size_t nd = dir ? strlen(dir) : 0;
    size_t nn = name ? strlen(name) : 0;
    char* out = (char*)malloc(nd + nn + 2);
    if (out == NULL) {
        return NULL;
    }
    if (nd > 0) {
        memcpy(out, dir, nd);
        if (out[nd - 1] != '/' && out[nd - 1] != '\\') {
            out[nd++] = '/';
        }
    }
    memcpy(out + nd, name, nn);
    out[nd + nn] = '\0';
    return out;
}

/* Reads one cache entry. Returns malloc bytes and length, or NULL. */
static char* catpp_cache_read_file(const char* dir, const char* name, unsigned long long* out_len) {
    char* path = catpp_cache_path(dir, name);
    char* data;
    if (path == NULL) {
        return NULL;
    }
    data = catpp_read_file(path, out_len);
    free(path);
    return data;
}

/* Writes one cache entry atomically through a temporary file. Returns 0 on success. */
static int catpp_cache_write_file(const char* dir, const char* name, const unsigned char* data, unsigned long long len) {
    char* path;
    char* tmp;
    size_t n;
    int rc;
    if (catpp_mkdir_p(dir) != 0) {
        return -1;
    }
    path = catpp_cache_path(dir, name);
    if (path == NULL) {
        return -1;
    }
    n = strlen(path);
    tmp = (char*)malloc(n + 5);
    if (tmp == NULL) {
        free(path);
        return -1;
    }
    memcpy(tmp, path, n);
    memcpy(tmp + n, ".tmp", 5);
    rc = catpp_write_file(tmp, (const char*)data, len);
    if (rc == 0) {
        if (catpp_rename_replace(tmp, path) != 0) {
            catpp_remove_file(tmp);
            rc = -1;
        }
    } else {
        catpp_remove_file(tmp);
    }
    free(tmp);
    free(path);
    return rc;
}

static int catpp_view_offset(const char* p, unsigned long long len, const char* base, unsigned long long base_len, unsigned long long* out_off) {
    if (p == NULL || base == NULL || out_off == NULL) {
        return 0;
    }
    if (p < base || p > base + base_len) {
        return 0;
    }
    if (len > (unsigned long long)(base + base_len - p)) {
        return 0;
    }
    *out_off = (unsigned long long)(p - base);
    return 1;
}

static unsigned long long catpp_fnv64(const unsigned char* data, unsigned long long len) {
    unsigned long long h = 1469598103934665603ULL;
    unsigned long long i = 0;
    if (data == NULL) {
        return h;
    }
    while (i + 8 <= len) {
        unsigned long long w = 0;
        memcpy(&w, data + i, 8);
        h ^= w;
        h *= 1099511628211ULL;
        h ^= h >> 29;
        i += 8;
    }
    while (i < len) {
        h ^= (unsigned long long)data[i];
        h *= 1099511628211ULL;
        i++;
    }
    h ^= len * 1099511628211ULL;
    return h;
}

/* SHA-256 content hash boundary for the incremental build cache. Keep all
 * hash-algorithm details behind catpp_sha256_hex so the compiler's cachehash
 * module can swap it later without changing cache record code. */
static uint32_t catpp_sha256_rotr(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

static void catpp_sha256_compress(uint32_t state[8], const unsigned char block[64]) {
    static const uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
        0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
        0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
        0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
    };
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h;
    uint32_t i;
    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[i * 4] << 24) | ((uint32_t)block[i * 4 + 1] << 16)
             | ((uint32_t)block[i * 4 + 2] << 8) | (uint32_t)block[i * 4 + 3];
    }
    for (i = 16; i < 64; i++) {
        uint32_t s0 = catpp_sha256_rotr(w[i - 15], 7) ^ catpp_sha256_rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = catpp_sha256_rotr(w[i - 2], 17) ^ catpp_sha256_rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = state[0]; b = state[1]; c = state[2]; d = state[3];
    e = state[4]; f = state[5]; g = state[6]; h = state[7];
    for (i = 0; i < 64; i++) {
        uint32_t s1 = catpp_sha256_rotr(e, 6) ^ catpp_sha256_rotr(e, 11) ^ catpp_sha256_rotr(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + s1 + ch + k[i] + w[i];
        uint32_t s0 = catpp_sha256_rotr(a, 2) ^ catpp_sha256_rotr(a, 13) ^ catpp_sha256_rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + maj;
        h = g; g = f; f = e; e = d + temp1;
        d = c; c = b; b = a; a = temp1 + temp2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

static void catpp_sha256_hex(const char* data, unsigned long long len, char* out65) {
    static const char hex[] = "0123456789abcdef";
    uint32_t state[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    unsigned char tail[128];
    unsigned long long off = 0;
    unsigned long long rem, bitlen;
    unsigned int i;
    if (out65 == NULL) {
        return;
    }
    while (off + 64 <= len) {
        catpp_sha256_compress(state, (const unsigned char*)(data + off));
        off += 64;
    }
    rem = len - off;
    memset(tail, 0, sizeof(tail));
    if (rem != 0 && data != NULL) {
        memcpy(tail, data + off, (size_t)rem);
    }
    tail[rem] = 0x80u;
    {
        unsigned long long total = rem + 1 <= 56 ? 64 : 128;
        bitlen = len * 8ULL;
        for (i = 0; i < 8; i++) {
            tail[total - 1 - i] = (unsigned char)((bitlen >> (i * 8)) & 0xffu);
        }
        catpp_sha256_compress(state, tail);
        if (total == 128) {
            catpp_sha256_compress(state, tail + 64);
        }
    }
    for (i = 0; i < 8; i++) {
        unsigned int j;
        for (j = 0; j < 4; j++) {
            unsigned char b = (unsigned char)((state[i] >> (24 - j * 8)) & 0xffu);
            out65[i * 8 + j * 2] = hex[b >> 4];
            out65[i * 8 + j * 2 + 1] = hex[b & 0x0fu];
        }
    }
    out65[64] = '\0';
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

/* Joins a, b and c into new malloc memory. NULL parts count as empty. */
static char* catpp_str_concat3(const char* a, const char* b, const char* c) {
    size_t na = a ? strlen(a) : 0;
    size_t nb = b ? strlen(b) : 0;
    size_t nc = c ? strlen(c) : 0;
    char* out = (char*)malloc(na + nb + nc + 1);
    if (out == NULL) {
        return NULL;
    }
    if (na) memcpy(out, a, na);
    if (nb) memcpy(out + na, b, nb);
    if (nc) memcpy(out + na + nb, c, nc);
    out[na + nb + nc] = '\0';
    return out;
}

/* Joins a folder and a name with `/`. */
static char* catpp_path_join(const char* a, const char* b) {
    size_t na = a ? strlen(a) : 0;
    size_t nb = b ? strlen(b) : 0;
    int slash = na > 0 && a[na - 1] != '/' && a[na - 1] != '\\';
    char* out = (char*)malloc(na + (slash ? 1 : 0) + nb + 1);
    if (out == NULL) {
        return NULL;
    }
    if (na) memcpy(out, a, na);
    if (slash) out[na] = '/';
    if (nb) memcpy(out + na + (slash ? 1 : 0), b, nb);
    out[na + (slash ? 1 : 0) + nb] = '\0';
    return out;
}

/* Joins a folder, a name and an extension with no dot added: dir/name.ext. */
static char* catpp_path_join_ext(const char* dir, const char* name, const char* ext) {
    char* base = catpp_path_join(dir, name);
    char* out = catpp_str_concat3(base, ext, "");
    free(base);
    return out;
}

/* Reads the first line of a file into new malloc memory, trimmed of \r and \n.
 * Returns NULL when the file cannot be read. */
static char* catpp_read_trimmed(const char* path) {
    unsigned long long len = 0;
    char* buf = catpp_read_file(path, &len);
    if (buf == NULL) {
        return NULL;
    }
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' || buf[len - 1] == ' ' || buf[len - 1] == '\t')) {
        len--;
        buf[len] = '\0';
    }
    return buf;
}

/* Reads an integer from the first line of a file. Returns def when the file is
 * missing or has no number. */
static int catpp_read_expected_exit(const char* path, int def) {
    FILE* f = fopen(path, "rb");
    char buf[64];
    int v = def;
    if (f == NULL) {
        return def;
    }
    if (fgets(buf, sizeof(buf), f) != NULL) {
        v = atoi(buf);
    }
    fclose(f);
    return v;
}

/* Lists the entries of a folder of one kind: want_dirs != 0 lists folders,
 * want_dirs == 0 lists files. Returns new malloc memory with one name per
 * line ending in \n. NULL when the folder cannot be opened. */
static char* catpp_list_kind(const char* dir, int want_dirs) {
    DIR* d;
    struct dirent* e;
    char* out;
    size_t cap = 256;
    size_t len = 0;
    if (dir == NULL) {
        return NULL;
    }
    d = opendir(dir);
    if (d == NULL) {
        return NULL;
    }
    out = (char*)malloc(cap);
    if (out == NULL) {
        closedir(d);
        return NULL;
    }
    out[0] = '\0';
    while ((e = readdir(d)) != NULL) {
        char full[1024];
        struct stat st;
        int is_dir;
        size_t nl;
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
            continue;
        }
        snprintf(full, sizeof(full), "%s/%s", dir, e->d_name);
        if (stat(full, &st) != 0) {
            continue;
        }
        is_dir = (st.st_mode & S_IFDIR) != 0;
        if (is_dir != want_dirs) {
            continue;
        }
        nl = strlen(e->d_name);
        if (len + nl + 2 > cap) {
            char* grown;
            cap = (len + nl + 2) * 2;
            grown = (char*)realloc(out, cap);
            if (grown == NULL) {
                free(out);
                closedir(d);
                return NULL;
            }
            out = grown;
        }
        memcpy(out + len, e->d_name, nl);
        len += nl;
        out[len++] = '\n';
        out[len] = '\0';
    }
    closedir(d);
    return out;
}

static char* catpp_list_dirs(const char* dir) {
    return catpp_list_kind(dir, 1);
}

static char* catpp_list_files(const char* dir) {
    return catpp_list_kind(dir, 0);
}

/* Returns the next name of a list from catpp_list_dirs/files as new malloc
 * memory and moves *pos forward. NULL at the end. */
static char* catpp_list_next(char* list, int* pos) {
    int i;
    int start;
    int n;
    char* item;
    if (list == NULL || pos == NULL) {
        return NULL;
    }
    i = *pos;
    if (list[i] == '\0') {
        return NULL;
    }
    start = i;
    while (list[i] != '\0' && list[i] != '\n') {
        i++;
    }
    n = i - start;
    item = (char*)malloc((size_t)n + 1);
    if (item == NULL) {
        return NULL;
    }
    memcpy(item, list + start, (size_t)n);
    item[n] = '\0';
    if (list[i] == '\n') {
        i++;
    }
    *pos = i;
    return item;
}

/* Reads one byte, treating a CRLF pair as one LF so Windows and Unix text
 * compare the same. */
static int catpp_getc_norm(FILE* f) {
    int c = fgetc(f);
    if (c == '\r') {
        int n = fgetc(f);
        if (n == '\n') {
            return '\n';
        }
        if (n != EOF) {
            ungetc(n, f);
        }
        return '\r';
    }
    return c;
}

/* 1 when a and b are identical (CRLF and LF count as equal), 0 when they
 * differ, -1 when a is missing, -2 when b is missing. */
static int catpp_files_equal(const char* a, const char* b) {
    FILE* fa;
    FILE* fb;
    int ca;
    int cb;
    int eq = 1;
    if (a == NULL || b == NULL) {
        return 0;
    }
    fa = fopen(a, "rb");
    if (fa == NULL) {
        return -1;
    }
    fb = fopen(b, "rb");
    if (fb == NULL) {
        fclose(fa);
        return -2;
    }
    for (;;) {
        ca = catpp_getc_norm(fa);
        cb = catpp_getc_norm(fb);
        if (ca != cb) {
            eq = 0;
            break;
        }
        if (ca == EOF) {
            break;
        }
    }
    fclose(fa);
    fclose(fb);
    return eq;
}

/* 1 when the name starts with a dot (hidden helper folders, skipped by the
 * test runner). */
static int catpp_str_is_hidden(const char* s) {
    return s != NULL && s[0] == '.';
}

/* Runs `"<exe>" "<xpp>" <args> [< "<in>"] > "<out>" 2> "<err>"` through the
 * system shell and returns its exit code, or -1 when it could not start.
 * in_path may be NULL; when set, its bytes go to the standard input. */
static int catpp_run_test(const char* exe, const char* xpp, const char* args, const char* in_path, const char* out_path, const char* err_path) {
    size_t n;
    char* cmd;
    int rc;
    if (exe == NULL || xpp == NULL || out_path == NULL || err_path == NULL) {
        return -1;
    }
    n = strlen(exe) + strlen(xpp) + strlen(args ? args : "") + strlen(out_path) + strlen(err_path) + 64;
    if (in_path != NULL) {
        n += strlen(in_path) + 16;
    }
    cmd = (char*)malloc(n + 512);
    if (cmd == NULL) {
        return -1;
    }
#ifdef _WIN32
    {
        size_t i;
        char* win_exe = (char*)malloc(strlen(exe) + 1);
        if (win_exe == NULL) {
            free(cmd);
            return -1;
        }
        strcpy(win_exe, exe);
        for (i = 0; win_exe[i] != '\0'; i++) {
            if (win_exe[i] == '/') {
                win_exe[i] = '\\';
            }
        }
        /* cmd /c strips the first and last quote when the command starts with a
         * quote, so the whole command is wrapped in one extra pair. */
        if (in_path != NULL) {
            snprintf(cmd, n + 512, "\"\"%s\" \"%s\" %s < \"%s\" > \"%s\" 2> \"%s\"\"", win_exe, xpp, args ? args : "", in_path, out_path, err_path);
        } else {
            snprintf(cmd, n + 512, "\"\"%s\" \"%s\" %s > \"%s\" 2> \"%s\"\"", win_exe, xpp, args ? args : "", out_path, err_path);
        }
        free(win_exe);
    }
#else
    if (in_path != NULL) {
        snprintf(cmd, n + 512, "\"%s\" \"%s\" %s < \"%s\" > \"%s\" 2> \"%s\"", exe, xpp, args ? args : "", in_path, out_path, err_path);
    } else {
        snprintf(cmd, n + 512, "\"%s\" \"%s\" %s > \"%s\" 2> \"%s\"", exe, xpp, args ? args : "", out_path, err_path);
    }
#endif
    rc = system(cmd);
    free(cmd);
    return rc;
}

/* ---- Catpp Var runtime ----
 * Boxes are 1-based handles in a static table. Kinds: 0 empty, 1 int,
 * 2 float, 3 bool, 4 string (c8* or StrView bytes), 5 table, 7 missing key,
 * 8 user-defined value (byte copy plus canonical C type tag). */
typedef struct CatppVarEntry { char* key; unsigned long long id; } CatppVarEntry;
typedef struct CatppVarBox {
    int kind;
    int tcode;
    long long i;
    unsigned long long u;
    double f;
    char* s;
    size_t slen;
    CatppVarEntry* e;
    int n;
    int cap;
    void* obj;
    size_t objsz;
    const char* type_tag;
    const char* type_disp;
    const char* type_name;
} CatppVarBox;
static CatppVarBox* catpp_var_boxes = NULL;
static int catpp_var_n = 0;
static int catpp_var_cap = 0;

static unsigned long long catpp_var_new_box(int kind) {
    if (catpp_var_n + 1 >= catpp_var_cap) {
        int nc = catpp_var_cap == 0 ? 64 : catpp_var_cap * 2;
        CatppVarBox* nb = (CatppVarBox*)realloc(catpp_var_boxes, sizeof(CatppVarBox) * (size_t)(nc + 1));
        if (nb == NULL) { return 0; };
        catpp_var_boxes = nb;
        catpp_var_cap = nc + 1;
    };
    int idx = catpp_var_n + 1;
    catpp_var_n = idx;
    CatppVarBox* b = &catpp_var_boxes[idx];
    memset(b, 0, sizeof(*b));
    b->kind = kind;
    return (unsigned long long)idx;
};

static CatppVarBox* catpp_var_box(unsigned long long id) {
    if (id == 0 || id > (unsigned long long)catpp_var_n) { return NULL; };
    return &catpp_var_boxes[id];
};

static unsigned long long catpp_var_from_int_t(long long x, int tc, const char* tn) {
    unsigned long long id = catpp_var_new_box(1);
    if (id != 0) {
        catpp_var_boxes[id].tcode = tc;
        catpp_var_boxes[id].i = x;
        catpp_var_boxes[id].u = (unsigned long long)x;
        catpp_var_boxes[id].type_name = tn;
    };
    return id;
};
static unsigned long long catpp_var_from_uint_t(unsigned long long x, int tc, const char* tn) {
    unsigned long long id = catpp_var_new_box(1);
    if (id != 0) {
        catpp_var_boxes[id].tcode = tc;
        catpp_var_boxes[id].i = (long long)x;
        catpp_var_boxes[id].u = x;
        catpp_var_boxes[id].type_name = tn;
    };
    return id;
};
static unsigned long long catpp_var_from_int(long long x) { return catpp_var_from_int_t(x, 8, "i64"); };
static unsigned long long catpp_var_from_float_t(double x, int tc, const char* tn) {
    unsigned long long id = catpp_var_new_box(2);
    if (id != 0) {
        catpp_var_boxes[id].tcode = tc;
        catpp_var_boxes[id].f = x;
        catpp_var_boxes[id].type_name = tn;
    };
    return id;
};
static unsigned long long catpp_var_from_float(double x) { return catpp_var_from_float_t(x, 11, "f64"); };
static unsigned long long catpp_var_from_bool_t(int x, const char* tn) {
    unsigned long long id = catpp_var_new_box(3);
    if (id != 0) {
        catpp_var_boxes[id].tcode = 9;
        catpp_var_boxes[id].i = x ? 1 : 0;
        catpp_var_boxes[id].u = x ? 1 : 0;
        catpp_var_boxes[id].type_name = tn;
    };
    return id;
};
static unsigned long long catpp_var_from_bool(int x) { return catpp_var_from_bool_t(x, "bool"); };
static unsigned long long catpp_var_from_cstr_t(const char* x, int tc, const char* tn) {
    unsigned long long id = catpp_var_new_box(4);
    if (id != 0) {
        const char* v = x == NULL ? "" : x;
        size_t ln = strlen(v);
        char* cp = (char*)malloc(ln + 1);
        if (cp != NULL) { memcpy(cp, v, ln + 1); };
        catpp_var_boxes[id].tcode = tc;
        catpp_var_boxes[id].s = cp;
        catpp_var_boxes[id].slen = ln;
        catpp_var_boxes[id].type_name = tn;
    };
    return id;
};
static unsigned long long catpp_var_from_str(const char* x) { return catpp_var_from_cstr_t(x, 12, "c8*"); };
static unsigned long long catpp_var_from_view_t(const char* x, size_t n, const char* tn) {
    unsigned long long id = catpp_var_new_box(4);
    if (id != 0) {
        char* cp = (char*)malloc(n + 1);
        if (cp != NULL) {
            if (x != NULL && n > 0) { memcpy(cp, x, n); };
            cp[n] = 0;
        };
        catpp_var_boxes[id].tcode = 13;
        catpp_var_boxes[id].s = cp;
        catpp_var_boxes[id].slen = n;
        catpp_var_boxes[id].type_name = tn;
    };
    return id;
};
static unsigned long long catpp_var_new_table(void) {
    return catpp_var_new_box(5);
};
static unsigned long long catpp_var_from_obj(const void* p, size_t sz, const char* tag, const char* disp) {
    unsigned long long id = catpp_var_new_box(8);
    if (id != 0) {
        void* cp = malloc(sz == 0 ? 1 : sz);
        if (cp != NULL && p != NULL) { memcpy(cp, p, sz); };
        catpp_var_boxes[id].obj = cp;
        catpp_var_boxes[id].objsz = sz;
        catpp_var_boxes[id].type_tag = tag;
        catpp_var_boxes[id].type_disp = disp;
        catpp_var_boxes[id].type_name = disp;
    };
    return id;
};
static void* catpp_var_obj(unsigned long long id, size_t* sz) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind != 8) { if (sz != NULL) { *sz = 0; }; return NULL; };
    if (sz != NULL) { *sz = b->objsz; };
    return b->obj;
};
static void* catpp_var_obj_match(unsigned long long id, size_t need, const char* tag) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind != 8 || b->objsz != need) { return NULL; };
    if (tag != NULL && b->type_tag != NULL && strcmp(b->type_tag, tag) != 0) { return NULL; };
    return b->obj;
};
static void* catpp_var_unwrap_obj(unsigned long long id, size_t need, const char* tag) {
    void* p = catpp_var_obj_match(id, need, tag);
    if (p == NULL) {
        fprintf(stderr, "runtime error[R1011]: Var conversion failed\n");
        exit(1);
    };
    return p;
};

static unsigned long long catpp_var_copy_id(unsigned long long id);
static unsigned long long catpp_var_copy_id(unsigned long long id) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL) { return 0; };
    unsigned long long nid = catpp_var_new_box(b->kind);
    CatppVarBox* nb = catpp_var_box(nid);
    if (nb == NULL) { return 0; };
    nb->tcode = b->tcode;
    nb->i = b->i;
    nb->u = b->u;
    nb->f = b->f;
    nb->slen = b->slen;
    nb->type_tag = b->type_tag;
    nb->type_disp = b->type_disp;
    nb->type_name = b->type_name;
    if (b->kind == 4) {
        size_t n = b->slen;
        char* cp = (char*)malloc(n + 1);
        if (cp != NULL) {
            if (b->s != NULL && n > 0) { memcpy(cp, b->s, n); };
            cp[n] = 0;
        };
        nb->s = cp;
        nb->slen = n;
    } else if (b->kind == 8) {
        void* cp = malloc(b->objsz == 0 ? 1 : b->objsz);
        if (cp != NULL && b->obj != NULL) { memcpy(cp, b->obj, b->objsz); };
        nb->obj = cp;
        nb->objsz = b->objsz;
    } else if (b->kind == 5) {
        for (int k = 0; k < b->n; k = k + 1) {
            unsigned long long cid = catpp_var_copy_id(b->e[k].id);
            size_t kl = strlen(b->e[k].key);
            if (nb->n + 1 >= nb->cap) {
                int nc = nb->cap == 0 ? 4 : nb->cap * 2;
                CatppVarEntry* ne = (CatppVarEntry*)realloc(nb->e, sizeof(CatppVarEntry) * (size_t)(nc + 1));
                if (ne == NULL) { break; };
                nb->e = ne;
                nb->cap = nc + 1;
            };
            char* kc = (char*)malloc(kl + 1);
            if (kc != NULL) { memcpy(kc, b->e[k].key, kl + 1); };
            nb->e[nb->n].key = kc;
            nb->e[nb->n].id = cid;
            nb->n = nb->n + 1;
        };
    };
    return nid;
};

static unsigned long long catpp_var_get(unsigned long long tid, const char* key) {
    CatppVarBox* t = catpp_var_box(tid);
    if (t == NULL || t->kind != 5 || key == NULL) { return catpp_var_new_box(7); };
    for (int k = 0; k < t->n; k = k + 1) {
        if (strcmp(t->e[k].key, key) == 0) { return t->e[k].id; };
    };
    return catpp_var_new_box(7);
};

static void catpp_var_set(unsigned long long tid, const char* key, unsigned long long child) {
    CatppVarBox* t = catpp_var_box(tid);
    if (t == NULL || t->kind != 5 || key == NULL) { return; };
    for (int k = 0; k < t->n; k = k + 1) {
        if (strcmp(t->e[k].key, key) == 0) { t->e[k].id = child; return; };
    };
    if (t->n + 1 >= t->cap) {
        int nc = t->cap == 0 ? 4 : t->cap * 2;
        CatppVarEntry* ne = (CatppVarEntry*)realloc(t->e, sizeof(CatppVarEntry) * (size_t)(nc + 1));
        if (ne == NULL) { return; };
        t->e = ne;
        t->cap = nc + 1;
    };
    size_t kl = strlen(key);
    char* kc = (char*)malloc(kl + 1);
    if (kc != NULL) { memcpy(kc, key, kl + 1); };
    t->e[t->n].key = kc;
    t->e[t->n].id = child;
    t->n = t->n + 1;
};

static const char* catpp_var_tname_fallback(int kind, int tc) {
    if (kind == 1) {
        if (tc == 1) { return "u8"; };
        if (tc == 2) { return "i8"; };
        if (tc == 3) { return "u16"; };
        if (tc == 4) { return "i16"; };
        if (tc == 5) { return "u32"; };
        if (tc == 6) { return "i32"; };
        if (tc == 7) { return "u64"; };
        return "i64";
    };
    if (kind == 2) { if (tc == 10) { return "f32"; }; return "f64"; };
    if (kind == 3) { return "bool"; };
    if (kind == 4) { if (tc == 13) { return "StrView"; }; return "c8*"; };
    if (kind == 5) { return "table"; };
    if (kind == 7) { return "missing"; };
    if (kind == 8) { return "object"; };
    return "empty";
};

static const char* catpp_var_type_name(unsigned long long id) {
    if (id == 0) { return "empty"; };
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind == 0) { return "empty"; };
    if (b->type_name != NULL && b->type_name[0] != 0) { return b->type_name; };
    return catpp_var_tname_fallback(b->kind, b->tcode);
};

static int catpp_var_range_ok(int tcode, long long x, long long* out) {
    /* 1 u8 2 i8 3 u16 4 i16 5 u32 6 i32 7 u64 8 i64 9 bool 10 f32 11 f64 12 c8* 13 StrView 14 c8 */
    if (tcode == 1 || tcode == 14) { if (x < 0 || x > 255) { return 0; }; *out = x; return 1; };
    if (tcode == 2) { if (x < -128 || x > 127) { return 0; }; *out = x; return 1; };
    if (tcode == 3) { if (x < 0 || x > 65535) { return 0; }; *out = x; return 1; };
    if (tcode == 4) { if (x < -32768 || x > 32767) { return 0; }; *out = x; return 1; };
    if (tcode == 5) { if (x < 0 || x > 4294967295LL) { return 0; }; *out = x; return 1; };
    if (tcode == 6) { if (x < -2147483648LL || x > 2147483647LL) { return 0; }; *out = x; return 1; };
    if (tcode == 7) { if (x < 0) { return 0; }; *out = x; return 1; };
    if (tcode == 8) { *out = x; return 1; };
    return 0;
};
static int catpp_var_tcode_unsigned(int tc) {
    return tc == 1 || tc == 3 || tc == 5 || tc == 7 || tc == 14;
};

static int catpp_var_as_i64(unsigned long long id, int tcode, long long* out) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind == 0 || b->kind == 7) { return 0; };
    if (b->kind == 1) {
        if (catpp_var_tcode_unsigned(b->tcode)) {
            unsigned long long u = b->u;
            if (tcode == 7) { *out = (long long)u; return 1; };
            if (tcode == 9) { return 0; };
            if (u > 9223372036854775807ULL) { return 0; };
            return catpp_var_range_ok(tcode, (long long)u, out);
        };
        long long x = b->i;
        if (tcode == 7) { if (x < 0) { return 0; }; *out = x; return 1; };
        if (tcode == 9) { return 0; };
        return catpp_var_range_ok(tcode, x, out);
    };
    if (b->kind == 2) {
        double x = b->f;
        if (x != x) { return 0; };
        if (tcode == 7) {
            if (x < 0.0 || x > 18446744073709551615.0) { return 0; };
            unsigned long long u = (unsigned long long)x;
            if ((double)u != x) { return 0; };
            *out = (long long)u;
            return 1;
        };
        if (tcode == 9) { return 0; };
        if (x < -9223372036854775808.0 || x >= 9223372036854775808.0) { return 0; };
        long long xi = (long long)x;
        if ((double)xi != x) { return 0; };
        return catpp_var_range_ok(tcode, xi, out);
    };
    if (b->kind == 3) { if (tcode == 9) { *out = b->i ? 1 : 0; return 1; }; return 0; };
    return 0;
};

static long long catpp_var_unwrap_i64(unsigned long long id, int tcode) {
    long long out = 0;
    if (!catpp_var_as_i64(id, tcode, &out)) {
        fprintf(stderr, "runtime error[R1011]: Var conversion failed\n");
        exit(1);
    };
    return out;
};

static int catpp_var_as_f64(unsigned long long id, int tcode, double* out) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind == 0 || b->kind == 7) { return 0; };
    if (b->kind == 2) {
        if (tcode == 10 && (double)(float)b->f != b->f) { return 0; };
        *out = b->f;
        return 1;
    };
    if (b->kind == 1) {
        double d = 0.0;
        if (catpp_var_tcode_unsigned(b->tcode)) {
            unsigned long long u = b->u;
            d = (double)u;
            if ((unsigned long long)d != u) { return 0; };
        } else {
            long long x = b->i;
            d = (double)x;
            if ((long long)d != x) { return 0; };
        };
        if (tcode == 10 && (double)(float)d != d) { return 0; };
        *out = d;
        return 1;
    };
    return 0;
};
static double catpp_var_unwrap_f64(unsigned long long id, int tcode) {
    double out = 0;
    if (!catpp_var_as_f64(id, tcode, &out)) {
        fprintf(stderr, "runtime error[R1011]: Var conversion failed\n");
        exit(1);
    };
    return out;
};
static int catpp_var_as_bool(unsigned long long id, int* out) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind != 3) { return 0; };
    *out = b->i ? 1 : 0;
    return 1;
};
static int catpp_var_unwrap_bool(unsigned long long id) {
    int out = 0;
    if (!catpp_var_as_bool(id, &out)) {
        fprintf(stderr, "runtime error[R1011]: Var conversion failed\n");
        exit(1);
    };
    return out;
};
static const char* catpp_var_as_str(unsigned long long id, int* ok) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind != 4) { if (ok != NULL) { *ok = 0; }; return ""; };
    if (ok != NULL) { *ok = 1; };
    return b->s == NULL ? "" : b->s;
};
static const char* catpp_var_unwrap_str(unsigned long long id) {
    int ok = 0;
    const char* s = catpp_var_as_str(id, &ok);
    if (!ok) {
        fprintf(stderr, "runtime error[R1011]: Var conversion failed\n");
        exit(1);
    };
    return s;
};
static const char* catpp_var_str_data(unsigned long long id) {
    return catpp_var_unwrap_str(id);
};
static size_t catpp_var_str_len(unsigned long long id) {
    if (id == 0) { return 0; };
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind != 4) { return 0; };
    return b->slen;
};
static int catpp_var_kind(unsigned long long id) {
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL) { return 0; };
    return b->kind;
};

typedef struct CatppVarTextBuf { char* data; size_t len; size_t cap; } CatppVarTextBuf;
static void catpp_var_tb_reserve(CatppVarTextBuf* b, size_t add) {
    if (b == NULL) { return; };
    if (b->len + add + 1 <= b->cap) { return; };
    size_t want = b->cap == 0 ? 32 : b->cap * 2;
    while (want < b->len + add + 1) { want = want * 2; };
    char* nd = (char*)realloc(b->data, want);
    if (nd == NULL) { return; };
    b->data = nd;
    b->cap = want;
};
static void catpp_var_tb_add(CatppVarTextBuf* b, const char* s, size_t n) {
    if (s == NULL || n == 0) { return; };
    catpp_var_tb_reserve(b, n);
    if (b->data == NULL) { return; };
    memcpy(b->data + b->len, s, n);
    b->len = b->len + n;
    b->data[b->len] = 0;
};
static void catpp_var_tb_cstr(CatppVarTextBuf* b, const char* s) {
    if (s == NULL) { return; };
    catpp_var_tb_add(b, s, strlen(s));
};
static void catpp_var_text_rec(unsigned long long id, CatppVarTextBuf* out, int depth) {
    if (id == 0) { return; };
    CatppVarBox* b = catpp_var_box(id);
    if (b == NULL || b->kind == 0) { return; };
    if (b->kind == 7) { catpp_var_tb_cstr(out, "<missing>"); return; };
    if (b->kind == 1) {
        char buf[64];
        if (catpp_var_tcode_unsigned(b->tcode)) { snprintf(buf, sizeof(buf), "%llu", b->u); }
        else { snprintf(buf, sizeof(buf), "%lld", b->i); };
        catpp_var_tb_cstr(out, buf);
        return;
    };
    if (b->kind == 2) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%g", b->f);
        catpp_var_tb_cstr(out, buf);
        return;
    };
    if (b->kind == 3) { catpp_var_tb_cstr(out, b->i ? "true" : "false"); return; };
    if (b->kind == 4) { catpp_var_tb_add(out, b->s == NULL ? "" : b->s, b->s == NULL ? 0 : b->slen); return; };
    if (b->kind == 8) {
        catpp_var_tb_cstr(out, "<");
        catpp_var_tb_cstr(out, b->type_disp == NULL ? "object" : b->type_disp);
        catpp_var_tb_cstr(out, ">");
        return;
    };
    if (b->kind == 5) {
        if (depth > 16) { catpp_var_tb_cstr(out, "{...}"); return; };
        catpp_var_tb_cstr(out, "{");
        for (int k = 0; k < b->n; k = k + 1) {
            if (k > 0) { catpp_var_tb_cstr(out, ", "); };
            catpp_var_tb_cstr(out, b->e[k].key);
            catpp_var_tb_cstr(out, "=");
            catpp_var_text_rec(b->e[k].id, out, depth + 1);
        };
        catpp_var_tb_cstr(out, "}");
        return;
    };
};
static char* catpp_var_text(unsigned long long id, size_t* out_len) {
    CatppVarTextBuf tb;
    tb.data = NULL;
    tb.len = 0;
    tb.cap = 0;
    catpp_var_text_rec(id, &tb, 0);
    if (tb.data == NULL) {
        tb.data = (char*)malloc(1);
        if (tb.data != NULL) { tb.data[0] = 0; };
    };
    if (out_len != NULL) { *out_len = tb.len; };
    return tb.data;
};

static int catpp_var_eq_rec(unsigned long long a, unsigned long long b, int depth) {
    if (a == b) { return 1; };
    CatppVarBox* x = catpp_var_box(a);
    CatppVarBox* y = catpp_var_box(b);
    int kx = (x == NULL) ? 0 : x->kind;
    int ky = (y == NULL) ? 0 : y->kind;
    if (kx != ky) { return 0; };
    if (kx == 0 || kx == 7) { return 1; };
    if (kx == 1) {
        int xu = catpp_var_tcode_unsigned(x->tcode);
        int yu = catpp_var_tcode_unsigned(y->tcode);
        if (xu && yu) { return x->u == y->u; };
        if (!xu && !yu) { return x->i == y->i; };
        unsigned long long u = xu ? x->u : y->u;
        long long i = xu ? y->i : x->i;
        return i >= 0 && u == (unsigned long long)i;
    };
    if (kx == 2) { return x->f == y->f; };
    if (kx == 3) { return (x->i != 0) == (y->i != 0); };
    if (kx == 4) {
        if (x->slen != y->slen) { return 0; };
        if (x->slen == 0) { return 1; };
        if (x->s == NULL || y->s == NULL) { return 0; };
        return memcmp(x->s, y->s, x->slen) == 0;
    };
    if (kx == 8) {
        if (x->objsz != y->objsz) { return 0; };
        if (x->type_tag != NULL && y->type_tag != NULL && strcmp(x->type_tag, y->type_tag) != 0) { return 0; };
        if (x->objsz == 0) { return 1; };
        if (x->obj == NULL || y->obj == NULL) { return 0; };
        return memcmp(x->obj, y->obj, x->objsz) == 0;
    };
    if (kx == 5) {
        if (depth > 16) { return 0; };
        if (x->n != y->n) { return 0; };
        for (int k = 0; k < x->n; k = k + 1) {
            int found = 0;
            for (int q = 0; q < y->n; q = q + 1) {
                if (strcmp(x->e[k].key, y->e[q].key) == 0) {
                    if (!catpp_var_eq_rec(x->e[k].id, y->e[q].id, depth + 1)) { return 0; };
                    found = 1;
                    break;
                };
            };
            if (!found) { return 0; };
        };
        return 1;
    };
    return 0;
};
static int catpp_var_eq(unsigned long long a, unsigned long long b) {
    return catpp_var_eq_rec(a, b, 0);
};

/* Generated C files define this hook to register user apex::Axiom types. */
void catpp_apex_register_user_axioms(void* arena, void* ctx);

/* Compiles a generated C file with the C compiler from $CC (default gcc).
 * Returns the compiler exit code (0 on success). */
static int catpp_cc_build(const char* cfile, const char* exe, int opt) {
    const char* cc = getenv("CC");
    char cmd[2048];
    const char* level = "-O0";
    int rc;
    if (opt != 0) { level = "-O1"; }
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (cfile == NULL || exe == NULL) { return -1; }
#ifdef _WIN32
    /* cmd /c strips the outer quotes when a command starts with a quote;
     * wrap the whole command in one extra pair. */
    snprintf(cmd, sizeof(cmd), "\"\"%s\" -std=c11 %s \"%s\" -o \"%s\" -lws2_32\"", cc, level, cfile, exe);
#else
    snprintf(cmd, sizeof(cmd), "\"%s\" -std=c11 %s -pthread \"%s\" -o \"%s\"", cc, level, cfile, exe);
#endif
    rc = system(cmd);
#ifdef _WIN32
    return rc;
#else
    if (rc == -1) { return -1; }
    return (rc >> 8) & 0xff;
#endif
}

/* Incremental-build helpers: per-module object compilation, linking,
 * wall-clock timing and link stamps. */
static int catpp_cc_compile(const char* cfile, const char* ofile, int opt) {
    const char* cc = getenv("CC");
    char cmd[2048];
    const char* level = "-O0";
    int rc;
    if (opt != 0) { level = "-O1"; }
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (cfile == NULL || ofile == NULL) { return -1; }
#ifdef _WIN32
    snprintf(cmd, sizeof(cmd), "\"\"%s\" -std=c11 %s -c \"%s\" -o \"%s\"\"", cc, level, cfile, ofile);
#else
    snprintf(cmd, sizeof(cmd), "\"%s\" -std=c11 %s -c \"%s\" -o \"%s\"", cc, level, cfile, ofile);
#endif
    rc = system(cmd);
#ifdef _WIN32
    return rc;
#else
    if (rc == -1) { return -1; }
    return (rc >> 8) & 0xff;
#endif
}

/* Number of usable CPUs for the default split-build job count. */
static int catpp_cpu_count(void) {
#ifdef _WIN32
    const char* v = getenv("NUMBER_OF_PROCESSORS");
    int n = (v != NULL) ? atoi(v) : 0;
    if (n < 1) { n = 1; }
    if (n > 64) { n = 64; }
    return n;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 1) { n = 1; }
    if (n > 64) { n = 64; }
    return (int)n;
#endif
}

/* Optional Windows process API declarations, kept local and limited to names
 * user programs do not declare themselves (Os.xpp declares GetStdHandle,
 * WaitForSingleObject and CloseHandle). The types match the Windows headers
 * so a program that includes windows.h later still compiles; startup and
 * process structures stay opaque byte buffers with the documented offsets. */
#ifdef _WIN32
struct _SECURITY_ATTRIBUTES;
struct _STARTUPINFOA;
struct _PROCESS_INFORMATION;
__declspec(dllimport) int __stdcall CreateProcessA(const char* app, char* cmd, struct _SECURITY_ATTRIBUTES* pa, struct _SECURITY_ATTRIBUTES* ta, int inherit, unsigned long flags, void* env, const char* dir, struct _STARTUPINFOA* si, struct _PROCESS_INFORMATION* pi);
__declspec(dllimport) unsigned long __stdcall WaitForMultipleObjects(unsigned long count, void* const* handles, int wait_all, unsigned long ms);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void* proc, unsigned long* code);
#endif

/* Compiles pending module C files in parallel up to `jobs` at once. The list
 * holds pairs of lines: C path, then object path. Returns 0 when every
 * compile succeeded, otherwise the first nonzero compiler code. */
static int catpp_cc_compile_batch(const char* list, int opt, int jobs) {
    const char* cc = getenv("CC");
    const char* level = "-O0";
    char* copy;
    char* p;
    const char* cfiles[512];
    const char* ofiles[512];
    int n = 0;
    int next = 0;
    int active = 0;
    int first_err = 0;
    if (opt != 0) { level = "-O1"; }
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (list == NULL) { return 0; }
    if (jobs < 1) { jobs = 1; }
    if (jobs > 512) { jobs = 512; }
    copy = (char*)malloc(strlen(list) + 1);
    if (copy == NULL) { return -1; }
    strcpy(copy, list);
    p = copy;
    while (*p != '\0' && n < 512) {
        char* nl;
        char* cpath = p;
        nl = strchr(p, '\n');
        if (nl == NULL) { break; }
        *nl = '\0';
        p = nl + 1;
        nl = strchr(p, '\n');
        if (nl == NULL) { break; }
        *nl = '\0';
        cfiles[n] = cpath;
        ofiles[n] = p;
        p = nl + 1;
        n = n + 1;
    };
#ifdef _WIN32
    {
        void* slots[512];
        while (next < n || active > 0) {
            int spawned = 0;
            while (active < jobs && next < n) {
                char cmd[4096];
                unsigned long long si_buf[16];
                unsigned long long pi_buf[8];
                int ok;
                memset(si_buf, 0, sizeof(si_buf));
                memset(pi_buf, 0, sizeof(pi_buf));
                *(unsigned long*)si_buf = (sizeof(void*) == 8) ? 104ul : 68ul;
                snprintf(cmd, sizeof(cmd), "\"%s\" -std=c11 %s -c \"%s\" -o \"%s\"", cc, level, cfiles[next], ofiles[next]);
                ok = CreateProcessA(NULL, cmd, NULL, NULL, 1, 0, NULL, NULL, (struct _STARTUPINFOA*)si_buf, (struct _PROCESS_INFORMATION*)pi_buf);
                if (ok) {
                    slots[active] = *(void**)pi_buf;
                    active = active + 1;
                } else {
                    int rc = catpp_cc_compile(cfiles[next], ofiles[next], opt);
                    if (first_err == 0 && rc != 0) { first_err = rc; }
                };
                next = next + 1;
                spawned = 1;
            };
            if (active > 0) {
                unsigned long code = 0;
                void* one[1];
                one[0] = slots[0];
                WaitForMultipleObjects(1, one, 1, 4294967295ul);
                GetExitCodeProcess(slots[0], &code);
                if (first_err == 0 && code != 0) { first_err = (int)code; }
                active = active - 1;
                {
                    int k = 0;
                    while (k < active) { slots[k] = slots[k + 1]; k = k + 1; }
                };
            };
            if (!spawned && active == 0) { break; }
        };
    };
#else
    {
        unsigned long pids[512];
        while (next < n || active > 0) {
            while (active < jobs && next < n) {
                unsigned long pid = (unsigned long)fork();
                if (pid == 0) {
                    execlp(cc, cc, "-std=c11", level, "-c", cfiles[next], "-o", ofiles[next], (char*)0);
                    _exit(127);
                };
                if (pid == (unsigned long)-1) {
                    int rc = catpp_cc_compile(cfiles[next], ofiles[next], opt);
                    if (first_err == 0 && rc != 0) { first_err = rc; }
                } else {
                    pids[active] = pid;
                    active = active + 1;
                };
                next = next + 1;
            };
            if (active > 0) {
                int status = 0;
                unsigned long got = (unsigned long)waitpid((int)pids[0], &status, 0);
                if (got != (unsigned long)-1 && (!WIFEXITED(status) || WEXITSTATUS(status) != 0)) {
                    int code = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
                    if (first_err == 0) { first_err = code; }
                };
                active = active - 1;
                {
                    int k = 0;
                    while (k < active) { pids[k] = pids[k + 1]; k = k + 1; }
                };
            };
        };
    };
#endif
    free(copy);
    return first_err;
}

static int catpp_cc_link(const char* exe, const char* objects, int opt) {
    const char* cc = getenv("CC");
    char* cmd;
    size_t need;
    const char* level = "-O0";
    int rc;
    if (opt != 0) { level = "-O1"; }
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (exe == NULL || objects == NULL) { return -1; }
    need = strlen(cc) + strlen(level) + strlen(objects) + strlen(exe) + 64;
    cmd = (char*)malloc(need);
    if (cmd == NULL) { return -1; }
#ifdef _WIN32
    snprintf(cmd, need, "\"\"%s\" %s %s -o \"%s\" -lws2_32\"", cc, level, objects, exe);
#else
    snprintf(cmd, need, "\"%s\" %s %s -pthread -o \"%s\"", cc, level, objects, exe);
#endif
    rc = system(cmd);
    free(cmd);
#ifdef _WIN32
    return rc;
#else
    if (rc == -1) { return -1; }
    return (rc >> 8) & 0xff;
#endif
}

#ifdef _WIN32
__declspec(dllimport) unsigned long long __stdcall GetTickCount64(void);
#endif
static unsigned long long catpp_now_ms(void) {
#ifdef _WIN32
    return GetTickCount64();
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) { return 0; }
    return (unsigned long long)ts.tv_sec * 1000ULL + (unsigned long long)(ts.tv_nsec / 1000000L);
#endif
}

static int catpp_copy_file(const char* src, const char* dst) {
    unsigned long long len = 0;
    char* data;
    int rc;
    if (src == NULL || dst == NULL) { return -1; }
    data = catpp_read_file(src, &len);
    if (data == NULL) { return -1; }
    rc = catpp_write_file(dst, data, len);
    free(data);
    return rc;
}

static int catpp_link_valid(const char* stamp_path, const char* exe, const char* key) {
    FILE* f;
    char buf[256];
    unsigned long long size = 0;
    unsigned long long mtime = 0;
    unsigned long long ssize = 0;
    unsigned long long smtime = 0;
    char kbuf[160];
    if (stamp_path == NULL || exe == NULL || key == NULL) { return 0; }
    if (catpp_file_stamp(exe, &size, &mtime) != 1) { return 0; }
    f = fopen(stamp_path, "rb");
    if (f == NULL) { return 0; }
    if (fgets(buf, sizeof(buf), f) == NULL) { fclose(f); return 0; }
    fclose(f);
    if (sscanf(buf, "%159s %llu %llu", kbuf, &ssize, &smtime) != 3) { return 0; }
    return strcmp(kbuf, key) == 0 && ssize == size && smtime == mtime;
}

static int catpp_link_record(const char* stamp_path, const char* exe, const char* key) {
    unsigned long long size = 0;
    unsigned long long mtime = 0;
    char buf[512];
    int n;
    if (stamp_path == NULL || exe == NULL || key == NULL) { return -1; }
    if (catpp_file_stamp(exe, &size, &mtime) != 1) { return -1; }
    n = snprintf(buf, sizeof(buf), "%s %llu %llu\n", key, size, mtime);
    if (n <= 0 || n >= (int)sizeof(buf)) { return -1; }
    return catpp_write_file(stamp_path, buf, (unsigned long long)n);
}

/* Runs an executable with a raw argument string; stdout and stderr pass
 * through. Returns the program exit code, or -1 if it did not start. */
static int catpp_spawn(const char* exe, const char* args) {
    char cmd[4096];
    int rc;
    if (exe == NULL) { return -1; }
    fflush(stdout);
    fflush(stderr);
#ifdef _WIN32
    char exe2[1024];
    const char* u = exe;
    if (strchr(exe, '/') == NULL && strchr(exe, '\\') == NULL && strchr(exe, ':') == NULL) {
        snprintf(exe2, sizeof(exe2), ".\\%s", exe);
        u = exe2;
    };
    if (args == NULL || args[0] == '\0') {
        /* cmd /c strips the outer quote pair; wrap the command in one extra pair. */
        snprintf(cmd, sizeof(cmd), "\"\"%s\"\"", u);
    } else {
        snprintf(cmd, sizeof(cmd), "\"\"%s\" %s\"", u, args);
    };
#else
    snprintf(cmd, sizeof(cmd), "\"%s\" %s", exe, args ? args : "");
#endif
    rc = system(cmd);
#ifdef _WIN32
    return rc;
#else
    if (rc == -1) { return -1; }
    return (rc >> 8) & 0xff;
#endif
}

#endif
