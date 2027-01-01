/* Catpp v0 C support part: fs.h. Included by csupport.h and, in size mode, directly by generated C. */
#ifndef CATPP_CSUPPORT_FS_H
#define CATPP_CSUPPORT_FS_H

#include "core.h"
#include "strings.h"


/* Returns the canonical absolute path for `path` in malloc memory, resolving
 * symlinks/junctions, drive letters, `.` and `..` with Windows path rules.
 * For a path that does not exist yet, resolves its deepest existing ancestor
 * through a handle and appends the remaining components. Caller frees. */
#ifdef _WIN32
__declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int cp, unsigned long flags, const char* src, int srclen, wchar_t* dst, int dstlen);
__declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned int cp, unsigned long flags, const wchar_t* src, int srclen, char* dst, int dstlen, const char* def, int* used);
__declspec(dllimport) unsigned long __stdcall GetFullPathNameW(const wchar_t* file, unsigned long nbuf, wchar_t* buf, wchar_t** part);
struct _SECURITY_ATTRIBUTES;
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t* name, unsigned long access, unsigned long share, struct _SECURITY_ATTRIBUTES* sa, unsigned long disp, unsigned long flags, void* templ);
__declspec(dllimport) unsigned long __stdcall GetFinalPathNameByHandleW(void* h, wchar_t* buf, unsigned long nbuf, unsigned long flags);
int CloseHandle(void* h);
static char* catpp_real_path(const char* path) {
    int wn;
    wchar_t* w;
    wchar_t* full;
    wchar_t* cur;
    wchar_t* missing[512];
    int nm = 0;
    unsigned long need;
    void* h = NULL;
    wchar_t* rbuf = NULL;
    unsigned long rn;
    wchar_t* src;
    wchar_t* outw;
    size_t total;
    int i;
    int on;
    char* out;
    if (path == NULL || path[0] == '\0') { return NULL; }
    wn = MultiByteToWideChar(65001, 0, path, -1, NULL, 0);
    if (wn <= 0) { return NULL; }
    w = (wchar_t*)malloc((size_t)wn * sizeof(wchar_t));
    if (w == NULL) { return NULL; }
    MultiByteToWideChar(65001, 0, path, -1, w, wn);
    need = GetFullPathNameW(w, 0, NULL, NULL);
    if (need == 0) { free(w); return NULL; }
    full = (wchar_t*)malloc((size_t)need * sizeof(wchar_t));
    if (full == NULL) { free(w); return NULL; }
    if (GetFullPathNameW(w, need, full, NULL) == 0) {
        free(w);
        free(full);
        return NULL;
    }
    free(w);
    cur = full;
    for (;;) {
        wchar_t* q;
        wchar_t* sl = NULL;
        h = CreateFileW(cur, 0, 7u, NULL, 3u, 0x02000000u, NULL);
        if (h != (void*)(intptr_t)-1) {
            rn = GetFinalPathNameByHandleW(h, NULL, 0, 0);
            if (rn > 0) {
                rbuf = (wchar_t*)malloc(((size_t)rn + 1) * sizeof(wchar_t));
                if (rbuf != NULL && GetFinalPathNameByHandleW(h, rbuf, rn + 1, 0) > 0) {
                    CloseHandle(h);
                    break;
                }
                if (rbuf != NULL) { free(rbuf); rbuf = NULL; }
            }
            CloseHandle(h);
            break;
        }
        for (q = cur; *q != '\0'; q = q + 1) {
            if (*q == '\\' || *q == '/') { sl = q; }
        }
        if (sl == NULL) { break; }
        if (sl == cur + 2 && cur[1] == ':') {
            if (sl[1] == '\0') { break; }
            if (nm < 512) { missing[nm] = sl + 1; nm = nm + 1; }
            sl[1] = '\0';
            continue;
        }
        if (sl == cur) { break; }
        if (nm < 512) { missing[nm] = sl + 1; nm = nm + 1; }
        *sl = '\0';
    }
    if (rbuf == NULL) { free(full); return NULL; }
    src = rbuf;
    if (src[0] == '\\' && src[1] == '\\' && src[2] == '?' && src[3] == '\\') {
        if (src[4] == 'U' && src[5] == 'N' && src[6] == 'C' && src[7] == '\\') {
            size_t rest = wcslen(src + 8);
            memmove(src + 2, src + 8, (rest + 1) * sizeof(wchar_t));
            src[0] = '\\';
            src[1] = '\\';
        } else {
            src = src + 4;
        }
    }
    total = wcslen(src) + 2;
    for (i = 0; i < nm; i = i + 1) { total = total + wcslen(missing[i]) + 1; }
    outw = (wchar_t*)malloc(total * sizeof(wchar_t));
    if (outw == NULL) { free(rbuf); free(full); return NULL; }
    outw[0] = '\0';
    wcscat(outw, src);
    for (i = nm - 1; i >= 0; i = i - 1) {
        size_t olen = wcslen(outw);
        if (olen > 0 && outw[olen - 1] != '\\' && outw[olen - 1] != '/') {
            wcscat(outw, L"\\");
        }
        wcscat(outw, missing[i]);
    }
    free(rbuf);
    free(full);
    on = WideCharToMultiByte(65001, 0, outw, -1, NULL, 0, NULL, NULL);
    if (on <= 0) { free(outw); return NULL; }
    out = (char*)malloc((size_t)on);
    if (out == NULL) { free(outw); return NULL; }
    WideCharToMultiByte(65001, 0, outw, -1, out, on, NULL, NULL);
    free(outw);
    return out;
}
#else
static char* catpp_real_path(const char* path) {
    char* out;
    size_t n;
    if (path == NULL) { return NULL; }
    n = strlen(path) + 1;
    out = (char*)malloc(n);
    if (out != NULL) { memcpy(out, path, n); }
    return out;
}
#endif
/* Reads a whole file into malloc memory with a trailing NUL. Returns NULL on
 * failure. *out_len is the byte count without the NUL. */
static char* catpp_read_file(const char* path, uint64_t* out_len) {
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
        *out_len = (uint64_t)got;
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

/* ------------------------------------------------------------------------
 * Test runner helpers (tests/tester.xpp). Not used by generated programs.
 * ---------------------------------------------------------------------- */
#include <sys/stat.h>
#include <dirent.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <process.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

/* Reads one line from stdin into buf (cap bytes including NUL). Returns the
 * byte count, or -1 on end of input or read failure. */
static int catpp_read_line(char* buf, int cap) {
    size_t n;
    if (buf == NULL || cap <= 0) { return -1; }
    if (fgets(buf, cap, stdin) == NULL) { return -1; }
    n = strlen(buf);
    return (int)n;
}

/* 1 when stdout is a terminal, 0 otherwise. */
static int catpp_stdout_is_tty(void) {
#ifdef _WIN32
    return _isatty(_fileno(stdout)) ? 1 : 0;
#else
    return isatty(fileno(stdout)) ? 1 : 0;
#endif
}

/* Clears the terminal screen and moves the cursor to the top left. Does
 * nothing when stdout is not a terminal. */
static void catpp_clear_screen(void) {
    if (!catpp_stdout_is_tty()) { return; }
    fputs("\x1b[2J\x1b[H", stdout);
    fflush(stdout);
}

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
static int catpp_file_stamp(const char* path, uint64_t* out_size, uint64_t* out_mtime) {
    if (path == NULL || out_size == NULL || out_mtime == NULL) {
        return 0;
    }
#ifdef _WIN32
    CatppWinFileAttr d;
    memset(&d, 0, sizeof(d));
    if (!GetFileAttributesExA(path, 0, &d)) {
        return 0;
    }
    *out_size = ((uint64_t)d.size_hi << 32) | (uint64_t)d.size_lo;
    *out_mtime = ((uint64_t)d.wtime.hi << 32) | (uint64_t)d.wtime.lo;
    return 1;
#else
    struct stat st;
    if (stat(path, &st) != 0) {
        return 0;
    }
    *out_size = (uint64_t)st.st_size;
#if defined(__APPLE__)
    *out_mtime = (uint64_t)st.st_mtimespec.tv_sec * 1000000000ULL + (uint64_t)st.st_mtimespec.tv_nsec;
#else
    *out_mtime = (uint64_t)st.st_mtim.tv_sec * 1000000000ULL + (uint64_t)st.st_mtim.tv_nsec;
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
            if (!((i == 1 && tmp[0] == ':') || (i == 2 && tmp[1] == ':'))) {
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

/* Test helper: creates and removes a Windows directory junction. Returns 0 on success. */
static int catpp_make_junction(const char* link, const char* target) {
#ifdef _WIN32
    char cmd[4096];
    if (link == NULL || target == NULL) { return -1; }
    snprintf(cmd, sizeof(cmd), "cmd /c rmdir \"%s\" >nul 2>nul & cmd /c mklink /J \"%s\" \"%s\" >nul 2>nul", link, link, target);
    return system(cmd);
#else
    (void)link;
    (void)target;
    return -1;
#endif
}

static int catpp_remove_junction(const char* link) {
#ifdef _WIN32
    char cmd[4096];
    if (link == NULL) { return -1; }
    snprintf(cmd, sizeof(cmd), "cmd /c rmdir \"%s\" >nul 2>nul", link);
    return system(cmd);
#else
    (void)link;
    return -1;
#endif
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
static char* catpp_cache_read_file(const char* dir, const char* name, uint64_t* out_len) {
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
/* Reads the first line of a file into new malloc memory, trimmed of \r and \n.
 * Returns NULL when the file cannot be read. */
static char* catpp_read_trimmed(const char* path) {
    uint64_t len = 0;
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

/* Directory of the running executable (for the global library store).
 * Returns malloc memory without a trailing separator, or NULL. */
#ifdef _WIN32
struct HINSTANCE__;
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(struct HINSTANCE__* hmod, wchar_t* buf, unsigned long size);
#endif
static char* catpp_self_dir(void) {
#ifdef _WIN32
    wchar_t wbuf[4096];
    char buf[8192];
    unsigned long n;
    int cn;
    size_t len;
    char* out;
    n = GetModuleFileNameW(NULL, wbuf, 4096);
    if (n == 0 || n >= 4096) { return NULL; }
    cn = WideCharToMultiByte(65001, 0, wbuf, (int)n, buf, 8191, NULL, NULL);
    if (cn <= 0) { return NULL; }
    buf[cn] = '\0';
    len = (size_t)cn;
    while (len > 0 && (buf[len - 1] == '\\' || buf[len - 1] == '/')) { len = len - 1; }
    while (len > 0 && buf[len - 1] != '\\' && buf[len - 1] != '/') { len = len - 1; }
    if (len > 0) { len = len - 1; }
    out = (char*)malloc(len + 1);
    if (out == NULL) { return NULL; }
    memcpy(out, buf, len);
    out[len] = '\0';
    return out;
#else
    char buf[4096];
    ssize_t n;
    size_t len;
    char* out;
    n = readlink("/proc/self/exe", buf, 4095);
    if (n <= 0) { return NULL; }
    buf[n] = '\0';
    len = (size_t)n;
    while (len > 0 && buf[len - 1] != '/') { len = len - 1; }
    if (len > 0) { len = len - 1; }
    out = (char*)malloc(len + 1);
    if (out == NULL) { return NULL; }
    memcpy(out, buf, len);
    out[len] = '\0';
    return out;
#endif
}

/* ---------------------------------------------------------------- project command helpers */
/* Quotes one shell argument for cmd.exe (Windows) or sh (other systems).
 * Returns malloc memory; the caller may leak it in short-lived CLI paths. */
static char* catpp_shell_quote(const char* s) {
    size_t n;
    char* out;
    char* q;
    size_t i;
    if (s == NULL) { s = ""; }
    n = strlen(s);
#ifdef _WIN32
    out = (char*)malloc(n * 2 + 3);
    if (out == NULL) { return NULL; }
    q = out;
    *q++ = '"';
    for (i = 0; i < n; i++) {
        if (s[i] == '"') { *q++ = '\\'; }
        *q++ = s[i];
    }
    *q++ = '"';
    *q = '\0';
#else
    out = (char*)malloc(n * 4 + 3);
    if (out == NULL) { return NULL; }
    q = out;
    *q++ = '\'';
    for (i = 0; i < n; i++) {
        if (s[i] == '\'') {
            *q++ = '\''; *q++ = '\\'; *q++ = '\''; *q++ = '\'';
        } else {
            *q++ = s[i];
        }
    }
    *q++ = '\'';
    *q = '\0';
#endif
    return out;
}

/* Makes a unique temporary folder under the system temp directory. Returns
 * malloc path, or NULL on failure. */
static char* catpp_make_temp_dir(const char* tag) {
    static unsigned long counter = 0;
    const char* base = getenv("TEMP");
    char clean[64];
    size_t i;
    unsigned long pid;
    char path[1200];
    if (base == NULL || base[0] == '\0') { base = getenv("TMP"); }
    if (base == NULL || base[0] == '\0') { base = getenv("TMPDIR"); }
    if (base == NULL || base[0] == '\0') { base = "."; }
    if (tag == NULL || tag[0] == '\0') { tag = "catpp"; }
    for (i = 0; i < sizeof(clean) - 1 && tag[i] != '\0'; i++) {
        char c = tag[i];
        clean[i] = ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') ? c : '_';
    }
    clean[i] = '\0';
#ifdef _WIN32
    pid = (unsigned long)_getpid();
#else
    pid = (unsigned long)getpid();
#endif
    for (i = 0; i < 1000; i++) {
        counter++;
        snprintf(path, sizeof(path), "%s/catpp_%s_%lu_%lu", base, clean, pid, counter);
        if (catpp_mkdir(path) == 0) {
            char* out = (char*)malloc(strlen(path) + 1);
            if (out != NULL) { strcpy(out, path); }
            return out;
        }
    }
    return NULL;
}

static int catpp_wait_code(int rc) {
    if (rc == -1) { return -1; }
#ifdef _WIN32
    return rc;
#else
    return (rc >> 8) & 0xff;
#endif
}

/* Runs a shell command in `cwd` (when not NULL), redirecting standard output
 * and standard error to the given paths. Git prompt environment variables are
 * set so a command never waits for credentials. Returns the exit code, or -1
 * when the command could not start. */
static int catpp_run_capture(const char* cwd, const char* command, const char* out_path, const char* err_path) {
    char old[4096];
    char* full;
    size_t need;
    int rc;
    char* qout;
    char* qerr;
    if (command == NULL || out_path == NULL || err_path == NULL) { return -1; }
    old[0] = '\0';
    if (cwd != NULL && cwd[0] != '\0') {
#ifdef _WIN32
        if (_getcwd(old, sizeof(old)) == NULL) { old[0] = '\0'; }
        if (_chdir(cwd) != 0) { return -1; }
#else
        if (getcwd(old, sizeof(old)) == NULL) { old[0] = '\0'; }
        if (chdir(cwd) != 0) { return -1; }
#endif
    }
    qout = catpp_shell_quote(out_path);
    qerr = catpp_shell_quote(err_path);
    if (qout == NULL || qerr == NULL) { free(qout); free(qerr); if (old[0] != '\0') { chdir(old); } return -1; }
    need = strlen(command) + strlen(qout) + strlen(qerr) + 320;
    full = (char*)malloc(need);
    if (full == NULL) { free(qout); free(qerr); if (old[0] != '\0') { chdir(old); } return -1; }
#ifdef _WIN32
    snprintf(full, need, "set \"GIT_TERMINAL_PROMPT=0\" && set \"GCM_INTERACTIVE=never\" && set \"GIT_ASKPASS=echo\" && %s > %s 2> %s", command, qout, qerr);
#else
    snprintf(full, need, "GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never GIT_ASKPASS=echo GIT_SSH_COMMAND='ssh -o BatchMode=yes' %s > %s 2> %s", command, qout, qerr);
#endif
    fflush(stdout);
    fflush(stderr);
    rc = system(full);
    free(full);
    free(qout);
    free(qerr);
    if (old[0] != '\0') {
#ifdef _WIN32
        _chdir(old);
#else
        chdir(old);
#endif
    }
    return catpp_wait_code(rc);
}

/* Runs a shell command in `cwd` with inherited standard streams. */
static int catpp_run_shell(const char* cwd, const char* command) {
    char old[4096];
    int rc;
    if (command == NULL) { return -1; }
    old[0] = '\0';
    if (cwd != NULL && cwd[0] != '\0') {
#ifdef _WIN32
        if (_getcwd(old, sizeof(old)) == NULL) { old[0] = '\0'; }
        if (_chdir(cwd) != 0) { return -1; }
#else
        if (getcwd(old, sizeof(old)) == NULL) { old[0] = '\0'; }
        if (chdir(cwd) != 0) { return -1; }
#endif
    }
    fflush(stdout);
    fflush(stderr);
    rc = system(command);
    if (old[0] != '\0') {
#ifdef _WIN32
        _chdir(old);
#else
        chdir(old);
#endif
    }
    return catpp_wait_code(rc);
}

/* Removes a directory tree. Returns 0 on success, nonzero otherwise. */
static int catpp_remove_tree(const char* path) {
    char* q;
    char* cmd;
    size_t need;
    int rc;
    if (path == NULL) { return -1; }
    q = catpp_shell_quote(path);
    if (q == NULL) { return -1; }
#ifdef _WIN32
    need = strlen(q) + 64;
    cmd = (char*)malloc(need);
    if (cmd == NULL) { free(q); return -1; }
    snprintf(cmd, need, "cmd /c rmdir /s /q %s >nul 2>nul", q);
#else
    need = strlen(q) + 32;
    cmd = (char*)malloc(need);
    if (cmd == NULL) { free(q); return -1; }
    snprintf(cmd, need, "rm -rf -- %s", q);
#endif
    rc = system(cmd);
    free(cmd);
    free(q);
    return catpp_wait_code(rc);
}

/* Moves a directory to a destination that must not exist. Returns 0 on ok. */
static int catpp_move_dir(const char* from, const char* to) {
    if (from == NULL || to == NULL) { return -1; }
#ifdef _WIN32
    return MoveFileExA(from, to, 0UL) ? 0 : -1;
#else
    return rename(from, to) == 0 ? 0 : -1;
#endif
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
/* Runs `"<exe>" <args-with-file>` through the system shell and returns its exit
 * code, or -1 when it could not start. `args` is the full command line after
 * the executable. `{file}` is replaced by the quoted input path; without it the
 * quoted input path is appended. Fileless commands (help, version, explain,
 * lsp, clean) are passed as written. in_path may be NULL; when set, its bytes
 * go to the standard input. */
static int catpp_test_no_file(const char* s) {
    if (strcmp(s, "help") == 0 || strncmp(s, "help ", 5) == 0 || strcmp(s, "version") == 0 || strcmp(s, "clean") == 0 || strcmp(s, "lsp") == 0) { return 1; }
    if (strncmp(s, "explain ", 8) == 0) { return 1; }
    if (strncmp(s, "new", 3) == 0 && (s[3] == '\0' || s[3] == ' ')) { return 1; }
    if (strncmp(s, "init", 4) == 0 && (s[4] == '\0' || s[4] == ' ')) { return 1; }
    if (strncmp(s, "add", 3) == 0 && (s[3] == '\0' || s[3] == ' ')) { return 1; }
    if (strncmp(s, "remove", 6) == 0 && (s[6] == '\0' || s[6] == ' ')) { return 1; }
    if (strncmp(s, "update", 6) == 0 && (s[6] == '\0' || s[6] == ' ')) { return 1; }
    if (strncmp(s, "task", 4) == 0 && (s[4] == '\0' || s[4] == ' ')) { return 1; }
    if (strncmp(s, "doc", 3) == 0 && (s[3] == '\0' || s[3] == ' ')) { return 1; }
    if (strncmp(s, "guide", 5) == 0 && (s[5] == '\0' || s[5] == ' ')) { return 1; }
    return 0;
}
static int catpp_run_test(const char* exe, const char* xpp, const char* args, const char* in_path, const char* out_path, const char* err_path) {
    size_t n;
    char* cmd;
    char* envline;
    char* argbuf;
    const char* raw;
    int rc;
    if (exe == NULL || xpp == NULL || out_path == NULL || err_path == NULL) {
        return -1;
    }
    raw = args ? args : "";
    argbuf = (char*)malloc(strlen(raw) * 2 + strlen(xpp) * 3 + 64);
    if (argbuf == NULL) {
        return -1;
    }
    argbuf[0] = '\0';
    if (catpp_test_no_file(raw)) {
        strcpy(argbuf, raw);
    } else {
        const char* p = raw;
        const char* q;
        int used = 0;
        while ((q = strstr(p, "{file}")) != NULL) {
            size_t k = (size_t)(q - p);
            strncat(argbuf, p, k);
            strcat(argbuf, "\"");
            strcat(argbuf, xpp);
            strcat(argbuf, "\"");
            p = q + 6;
            used = 1;
        };
        strcat(argbuf, p);
        if (!used) {
            if (argbuf[0] != '\0') { strcat(argbuf, " "); }
            strcat(argbuf, "\"");
            strcat(argbuf, xpp);
            strcat(argbuf, "\"");
        };
    };
    envline = NULL;
    {
        char envpath[2048];
        size_t xl = strlen(xpp);
        size_t cut = xl;
        while (cut > 0 && xpp[cut - 1] != '/' && xpp[cut - 1] != '\\') { cut--; }
        if (cut > 0 && cut + 12 < sizeof(envpath)) {
            memcpy(envpath, xpp, cut);
            strcpy(envpath + cut, "env.txt");
            if (catpp_file_exists(envpath)) { envline = catpp_read_trimmed(envpath); }
        };
    };
    n = strlen(exe) + strlen(argbuf) + strlen(out_path) + strlen(err_path) + 64;
    if (in_path != NULL) {
        n += strlen(in_path) + 16;
    }
    if (envline != NULL) {
        n += strlen(envline) + 32;
    }
    cmd = (char*)malloc(n + 512);
    if (cmd == NULL) {
        free(argbuf);
        return -1;
    }
#ifdef _WIN32
    {
        size_t i;
        char* win_exe = (char*)malloc(strlen(exe) + 1);
        if (win_exe == NULL) {
            free(cmd);
            free(argbuf);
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
        if (envline != NULL) {
            if (in_path != NULL) {
                snprintf(cmd, n + 512, "set \"%s\" && \"%s\" %s < \"%s\" > \"%s\" 2> \"%s\"", envline, win_exe, argbuf, in_path, out_path, err_path);
            } else {
                snprintf(cmd, n + 512, "set \"%s\" && \"%s\" %s > \"%s\" 2> \"%s\"", envline, win_exe, argbuf, out_path, err_path);
            }
        } else if (in_path != NULL) {
            snprintf(cmd, n + 512, "\"\"%s\" %s < \"%s\" > \"%s\" 2> \"%s\"\"", win_exe, argbuf, in_path, out_path, err_path);
        } else {
            snprintf(cmd, n + 512, "\"\"%s\" %s > \"%s\" 2> \"%s\"\"", win_exe, argbuf, out_path, err_path);
        }
        free(win_exe);
    }
#else
    if (envline != NULL) {
        if (in_path != NULL) {
            snprintf(cmd, n + 512, "%s \"%s\" %s < \"%s\" > \"%s\" 2> \"%s\"", envline, exe, argbuf, in_path, out_path, err_path);
        } else {
            snprintf(cmd, n + 512, "%s \"%s\" %s > \"%s\" 2> \"%s\"", envline, exe, argbuf, out_path, err_path);
        }
    } else if (in_path != NULL) {
        snprintf(cmd, n + 512, "\"%s\" %s < \"%s\" > \"%s\" 2> \"%s\"", exe, argbuf, in_path, out_path, err_path);
    } else {
        snprintf(cmd, n + 512, "\"%s\" %s > \"%s\" 2> \"%s\"", exe, argbuf, out_path, err_path);
    }
#endif
    rc = system(cmd);
    free(cmd);
    free(argbuf);
    free(envline);
    return rc;
}

#include "project.h"
#endif
