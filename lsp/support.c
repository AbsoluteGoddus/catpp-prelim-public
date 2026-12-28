/* Process support for the X++ language server.
 * Only linked into build/xpp-lsp.exe. Keeps stdio binary and lists .xpp files.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>

#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

static void lsp_set_binary(void) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
}

int lsp_binary_stdio(void) {
    lsp_set_binary();
    return 0;
}

long long lsp_read_stdin(char* buf, uint64_t max) {
    size_t n;
    if (buf == NULL || max == 0) {
        return 0;
    }
    n = fread(buf, 1, (size_t)max, stdin);
    return (long long)n;
}

int lsp_write_stdout(const char* buf, uint64_t len) {
    size_t put;
    if (len == 0) {
        return 0;
    }
    put = fwrite(buf, 1, (size_t)len, stdout);
    fflush(stdout);
    if (put != (size_t)len) {
        return -1;
    }
    return 0;
}

typedef struct LspList {
    char** items;
    unsigned long long len;
    unsigned long long cap;
} LspList;

static int lsp_list_push(LspList* l, const char* s) {
    char* copy;
    size_t n;
    if (l->len == l->cap) {
        unsigned long long next = l->cap == 0 ? 16 : l->cap * 2;
        char** grown = (char**)realloc(l->items, (size_t)next * sizeof(char*));
        if (grown == NULL) {
            return 0;
        }
        l->items = grown;
        l->cap = next;
    }
    n = strlen(s);
    copy = (char*)malloc(n + 1);
    if (copy == NULL) {
        return 0;
    }
    memcpy(copy, s, n + 1);
    l->items[l->len] = copy;
    l->len = l->len + 1;
    return 1;
}

static int lsp_ends_xpp(const char* s) {
    size_t n = strlen(s);
    if (n < 4) {
        return 0;
    }
    return s[n - 4] == '.' && s[n - 3] == 'x' && s[n - 2] == 'p' && s[n - 1] == 'p';
}

#define LSP_SCAN_MAX_FILES 1200
#define LSP_SCAN_MAX_FILE_BYTES 65536
#define LSP_SCAN_MAX_TOTAL_BYTES 2097152

static void lsp_scan_dir(const char* root, LspList* out, int depth, long long* total) {
    DIR* d;
    struct dirent* e;
    if (depth > 32 || out->len >= LSP_SCAN_MAX_FILES) {
        return;
    }
    d = opendir(root);
    if (d == NULL) {
        return;
    }
    while ((e = readdir(d)) != NULL) {
        char path[4096];
        struct stat st;
        if (out->len >= LSP_SCAN_MAX_FILES) {
            break;
        }
        if (e->d_name[0] == '.') {
            continue;
        }
        if (strcmp(e->d_name, "build") == 0 || strcmp(e->d_name, "target") == 0) {
            continue;
        }
        snprintf(path, sizeof(path), "%s/%s", root, e->d_name);
        if (stat(path, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            lsp_scan_dir(path, out, depth + 1, total);
        } else if (S_ISREG(st.st_mode) && lsp_ends_xpp(e->d_name)) {
            if (st.st_size > LSP_SCAN_MAX_FILE_BYTES) {
                continue;
            }
            if (*total + (long long)st.st_size > LSP_SCAN_MAX_TOTAL_BYTES) {
                continue;
            }
            if (lsp_list_push(out, path)) {
                *total += (long long)st.st_size;
            }
        }
    }
    closedir(d);
}

char** lsp_scan_xpp(const char* root, uint64_t* count) {
    LspList list;
    list.items = NULL;
    list.len = 0;
    list.cap = 0;
    if (root != NULL && root[0] != 0) {
        long long total = 0;
        lsp_scan_dir(root, &list, 0, &total);
    }
    if (count != NULL) {
        *count = (uint64_t)list.len;
    }
    return list.items;
}

void lsp_free_scan(char** items, uint64_t count) {
    uint64_t i;
    if (items == NULL) {
        return;
    }
    for (i = 0; i < count; i = i + 1) {
        free(items[i]);
    }
    free(items);
}
