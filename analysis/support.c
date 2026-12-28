/* Process support for the X++ analysis engine and formatter.
 * Only linked into build/xpp-analysis.exe. Keeps stdio binary, reads JSON-RPC
 * lines, scans project trees for .xpp files and reads a clock.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <time.h>

#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#include <direct.h>
#endif

static void analysis_set_binary(void) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
}

int analysis_binary_stdio(void) {
    analysis_set_binary();
    return 0;
}

/* Reads one line up to and including '\n'. Returns the byte count (without
 * the newline), -1 at end of input, -2 when the line is longer than cap. */
long long analysis_read_stdin_line(char* buf, uint64_t cap) {
    uint64_t n = 0;
    int c;
    int overflow = 0;
    if (buf == NULL || cap == 0) {
        return -2;
    };
    for (;;) {
        c = fgetc(stdin);
        if (c == EOF) {
            if (overflow) {
                return -2;
            };
            if (n == 0) {
                return -1;
            };
            break;
        };
        if (c == '\n') {
            break;
        };
        if (c == '\r') {
            continue;
        };
        if (n + 1 >= cap) {
            overflow = 1;
            continue;
        };
        buf[n] = (char)c;
        n++;
    };
    buf[n] = '\0';
    if (overflow) {
        return -2;
    };
    return (long long)n;
}

int analysis_write_stdout(const char* buf, uint64_t len) {
    size_t put;
    if (len == 0) {
        return 0;
    };
    put = fwrite(buf, 1, (size_t)len, stdout);
    fflush(stdout);
    if (put != (size_t)len) {
        return -1;
    };
    return 0;
}

long long analysis_now_us(void) {
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) == TIME_UTC) {
        return (long long)ts.tv_sec * 1000000LL + (long long)(ts.tv_nsec / 1000);
    };
    return (long long)clock() * 1000000LL / (long long)CLOCKS_PER_SEC;
}

typedef struct AnalysisList {
    char** items;
    unsigned long long len;
    unsigned long long cap;
} AnalysisList;

static int an_list_push(AnalysisList* l, const char* s) {
    char* copy;
    size_t n;
    if (l->len == l->cap) {
        unsigned long long next = l->cap == 0 ? 16 : l->cap * 2;
        char** grown = (char**)realloc(l->items, (size_t)next * sizeof(char*));
        if (grown == NULL) {
            return 0;
        };
        l->items = grown;
        l->cap = next;
    };
    n = strlen(s);
    copy = (char*)malloc(n + 1);
    if (copy == NULL) {
        return 0;
    };
    memcpy(copy, s, n + 1);
    l->items[l->len] = copy;
    l->len = l->len + 1;
    return 1;
}

static int an_ends_xpp(const char* s) {
    size_t n = strlen(s);
    if (n < 4) {
        return 0;
    };
    return s[n - 4] == '.' && s[n - 3] == 'x' && s[n - 2] == 'p' && s[n - 1] == 'p';
}

#define ANALYSIS_SCAN_MAX_FILES 20000
#define ANALYSIS_SCAN_MAX_FILE_BYTES 4194304

static void an_scan_dir(const char* root, AnalysisList* out, int depth) {
    DIR* d;
    struct dirent* e;
    if (depth > 48 || out->len >= ANALYSIS_SCAN_MAX_FILES) {
        return;
    };
    d = opendir(root);
    if (d == NULL) {
        return;
    };
    while ((e = readdir(d)) != NULL) {
        char path[4096];
        struct stat st;
        if (out->len >= ANALYSIS_SCAN_MAX_FILES) {
            break;
        };
        if (e->d_name[0] == '.') {
            continue;
        };
        if (strcmp(e->d_name, "build") == 0 || strcmp(e->d_name, "target") == 0 || strcmp(e->d_name, "node_modules") == 0) {
            continue;
        };
        snprintf(path, sizeof(path), "%s/%s", root, e->d_name);
        if (stat(path, &st) != 0) {
            continue;
        };
        if (S_ISDIR(st.st_mode)) {
            an_scan_dir(path, out, depth + 1);
        } else if (S_ISREG(st.st_mode) && an_ends_xpp(e->d_name)) {
            if (st.st_size > ANALYSIS_SCAN_MAX_FILE_BYTES) {
                continue;
            };
            an_list_push(out, path);
        };
    };
    closedir(d);
}

static int an_cmp_path(const void* a, const void* b) {
    const char* pa = *(const char* const*)a;
    const char* pb = *(const char* const*)b;
    return strcmp(pa, pb);
}

char** analysis_scan_xpp(const char* root, uint64_t* count) {
    AnalysisList list;
    list.items = NULL;
    list.len = 0;
    list.cap = 0;
    if (root != NULL && root[0] != 0) {
        an_scan_dir(root, &list, 0);
    };
    if (list.len > 1) {
        qsort(list.items, (size_t)list.len, sizeof(char*), an_cmp_path);
    };
    if (count != NULL) {
        *count = (uint64_t)list.len;
    };
    return list.items;
}

void analysis_free_scan(char** items, uint64_t count) {
    uint64_t i;
    if (items == NULL) {
        return;
    };
    for (i = 0; i < count; i = i + 1) {
        free(items[i]);
    };
    free(items);
}

int analysis_path_exists(const char* path) {
    struct stat st;
    if (path == NULL) {
        return 0;
    };
    return stat(path, &st) == 0 ? 1 : 0;
}

int analysis_make_dir(const char* path) {
    if (path == NULL || path[0] == 0) {
        return -1;
    };
#ifdef _WIN32
    if (_mkdir(path) == 0) {
        return 0;
    };
#else
    if (mkdir(path, 0777) == 0) {
        return 0;
    };
#endif
    return analysis_path_exists(path) ? 0 : -1;
}
