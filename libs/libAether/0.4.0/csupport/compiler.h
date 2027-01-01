/* Catpp v0 C support part: compiler.h. Included by csupport.h and, in size mode, directly by generated C. */
#ifndef CATPP_CSUPPORT_COMPILER_H
#define CATPP_CSUPPORT_COMPILER_H

#include "core.h"
#include "strings.h"
#include "fs.h"
#include "threads.h"

static int catpp_view_offset(const char* p, uint64_t len, const char* base, uint64_t base_len, uint64_t* out_off) {
    if (p == NULL || base == NULL || out_off == NULL) {
        return 0;
    }
    if (p < base || p > base + base_len) {
        return 0;
    }
    if (len > (uint64_t)(base + base_len - p)) {
        return 0;
    }
    *out_off = (uint64_t)(p - base);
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
/* Compiles a generated C file with the C compiler from $CC (default gcc).
 * Returns the compiler exit code (0 on success). */
static const char* catpp_cc_level(int opt) {
    if (opt == 2) { return "-Os"; }
    const char* e = getenv("CATPP_CC_LEVEL");
    if (e != NULL && e[0] != '\0') { return e; }
    return (opt != 0) ? "-O1" : "-O0";
}

static const char* catpp_cc_size_compile(int opt) {
    return (opt == 2) ? " -ffunction-sections -fdata-sections" : "";
}

static const char* catpp_cc_size_link(int opt) {
    return (opt == 2) ? " -Wl,--gc-sections -s" : "";
}

static int catpp_cc_build(const char* cfile, const char* exe, int opt) {
    const char* cc = getenv("CC");
    char cmd[2048];
    const char* level = catpp_cc_level(opt);
    const char* sflags = catpp_cc_size_compile(opt);
    const char* lflags = catpp_cc_size_link(opt);
    int rc;
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (cfile == NULL || exe == NULL) { return -1; }
#ifdef _WIN32
    /* cmd /c strips the outer quotes when a command starts with a quote;
     * wrap the whole command in one extra pair. */
    snprintf(cmd, sizeof(cmd), "\"\"%s\" -std=c11 %s%s \"%s\" -o \"%s\"%s -lws2_32\"", cc, level, sflags, cfile, exe, lflags);
#else
    snprintf(cmd, sizeof(cmd), "\"%s\" -std=c11 %s%s -pthread \"%s\" -o \"%s\"%s", cc, level, sflags, cfile, exe, lflags);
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
    const char* level = catpp_cc_level(opt);
    const char* sflags = catpp_cc_size_compile(opt);
    int rc;
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (cfile == NULL || ofile == NULL) { return -1; }
#ifdef _WIN32
    snprintf(cmd, sizeof(cmd), "\"\"%s\" -std=c11 %s%s -c \"%s\" -o \"%s\"\"", cc, level, sflags, cfile, ofile);
#else
    snprintf(cmd, sizeof(cmd), "\"%s\" -std=c11 %s%s -c \"%s\" -o \"%s\"", cc, level, sflags, cfile, ofile);
#endif
    rc = system(cmd);
#ifdef _WIN32
    return rc;
#else
    if (rc == -1) { return -1; }
    return (rc >> 8) & 0xff;
#endif
}
/* Compiles pending module C files in parallel up to `jobs` at once. The list
 * holds pairs of lines: C path, then object path. Returns 0 when every
 * compile succeeded, otherwise the first nonzero compiler code. */
static int catpp_cc_compile_batch(const char* list, int opt, int jobs) {
    const char* cc = getenv("CC");
    const char* level = catpp_cc_level(opt);
    const char* sflags = catpp_cc_size_compile(opt);
    char* copy;
    char* p;
    const char* cfiles[512];
    const char* ofiles[512];
    int n = 0;
    int next = 0;
    int active = 0;
    int first_err = 0;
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
                snprintf(cmd, sizeof(cmd), "\"%s\" -std=c11 %s%s -fno-asynchronous-unwind-tables -c \"%s\" -o \"%s\"", cc, level, sflags, cfiles[next], ofiles[next]);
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
                unsigned long idx = WaitForMultipleObjects((unsigned long)active, slots, 0, 4294967295ul);
                if (idx >= (unsigned long)active) { break; }
                GetExitCodeProcess(slots[idx], &code);
                if (first_err == 0 && code != 0) { first_err = (int)code; }
                active = active - 1;
                {
                    int k = (int)idx;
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
                    if (opt == 2) {
                        execlp(cc, cc, "-std=c11", level, "-ffunction-sections", "-fdata-sections", "-c", cfiles[next], "-o", ofiles[next], (char*)0);
                    } else {
                        execlp(cc, cc, "-std=c11", level, "-c", cfiles[next], "-o", ofiles[next], (char*)0);
                    };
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
                unsigned long got = (unsigned long)waitpid(-1, &status, 0);
                int idx = -1;
                int k;
                for (k = 0; k < active; k++) {
                    if (pids[k] == got) { idx = k; break; }
                };
                if (got == (unsigned long)-1) { idx = 0; }
                if (idx < 0) { idx = 0; }
                if (got != (unsigned long)-1 && (!WIFEXITED(status) || WEXITSTATUS(status) != 0)) {
                    int code = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
                    if (first_err == 0) { first_err = code; }
                };
                active = active - 1;
                k = idx;
                while (k < active) { pids[k] = pids[k + 1]; k = k + 1; }
            };
        };
    };
#endif
    free(copy);
    return first_err;
}

static int catpp_cc_link(const char* exe, const char* objects, int opt, const char* flags) {
    const char* cc = getenv("CC");
    char* cmd;
    size_t need;
    const char* level = catpp_cc_level(opt);
    const char* lflags = catpp_cc_size_link(opt);
    const char* extra = (flags == NULL) ? "" : flags;
    int rc;
    if (cc == NULL || cc[0] == '\0') { cc = "gcc"; }
    if (exe == NULL || objects == NULL) { return -1; }
    need = strlen(cc) + strlen(level) + strlen(lflags) + strlen(objects) + strlen(exe) + strlen(extra) + 160;
    cmd = (char*)malloc(need);
    if (cmd == NULL) { return -1; }
#ifdef _WIN32
    snprintf(cmd, need, "\"\"%s\" %s %s %s%s -Wl,--stack,8388608 -o \"%s\" -lws2_32\"", cc, level, objects, lflags, extra, exe);
#else
    snprintf(cmd, need, "\"%s\" %s %s%s -pthread %s -o \"%s\"", cc, level, objects, extra, lflags, exe);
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
    uint64_t len = 0;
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
    uint64_t size = 0;
    uint64_t mtime = 0;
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
    uint64_t size = 0;
    uint64_t mtime = 0;
    char buf[512];
    int n;
    if (stamp_path == NULL || exe == NULL || key == NULL) { return -1; }
    if (catpp_file_stamp(exe, &size, &mtime) != 1) { return -1; }
    n = snprintf(buf, sizeof(buf), "%s %llu %llu\n", key, (unsigned long long)size, (unsigned long long)mtime);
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
