/* Catpp v0 project commands: new, init, add, task and project file resolution.
 * Included at the end of fs.h so the file, process and list helpers are ready. */
#ifndef CATPP_CSUPPORT_PROJECT_H
#define CATPP_CSUPPORT_PROJECT_H

typedef struct CatppProjBuf {
    char* data;
    size_t len;
    size_t cap;
} CatppProjBuf;

static void catpp_proj_buf_init(CatppProjBuf* b) {
    b->data = (char*)malloc(1);
    b->len = 0;
    b->cap = 1;
    if (b->data != NULL) { b->data[0] = '\0'; }
}

static void catpp_proj_buf_free(CatppProjBuf* b) {
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static void catpp_proj_buf_reserve(CatppProjBuf* b, size_t add) {
    size_t need;
    size_t cap;
    char* next;
    if (b->data == NULL) { catpp_proj_buf_init(b); }
    if (b->data == NULL) { return; }
    need = b->len + add + 1;
    if (need <= b->cap) { return; }
    cap = b->cap;
    while (cap < need) { cap = cap * 2 + 16; }
    next = (char*)realloc(b->data, cap);
    if (next == NULL) { return; }
    b->data = next;
    b->cap = cap;
}

static void catpp_proj_buf_addn(CatppProjBuf* b, const char* s, size_t n) {
    if (s == NULL || n == 0) { return; }
    catpp_proj_buf_reserve(b, n);
    if (b->data == NULL) { return; }
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void catpp_proj_buf_add(CatppProjBuf* b, const char* s) {
    if (s == NULL) { return; }
    catpp_proj_buf_addn(b, s, strlen(s));
}

static void catpp_proj_buf_addc(CatppProjBuf* b, char c) {
    catpp_proj_buf_addn(b, &c, 1);
}

static char* catpp_proj_strdup(const char* s) {
    size_t n;
    char* out;
    if (s == NULL) { s = ""; }
    n = strlen(s);
    out = (char*)malloc(n + 1);
    if (out != NULL) { memcpy(out, s, n + 1); }
    return out;
}

static char* catpp_proj_join(const char* a, const char* b) {
    size_t na;
    size_t nb;
    char* out;
    if (a == NULL) { a = ""; }
    if (b == NULL) { b = ""; }
    na = strlen(a);
    nb = strlen(b);
    out = (char*)malloc(na + nb + 2);
    if (out == NULL) { return NULL; }
    memcpy(out, a, na);
    if (na > 0 && a[na - 1] != '/' && a[na - 1] != '\\' && nb > 0) {
        out[na++] = '/';
    }
    memcpy(out + na, b, nb + 1);
    return out;
}

static int catpp_proj_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static char* catpp_proj_trim(const char* s) {
    const char* a;
    const char* e;
    char* out;
    if (s == NULL) { return catpp_proj_strdup(""); }
    a = s;
    e = s + strlen(s);
    while (a < e && catpp_proj_is_space(*a)) { a++; }
    while (e > a && catpp_proj_is_space(e[-1])) { e--; }
    out = (char*)malloc((size_t)(e - a) + 1);
    if (out == NULL) { return NULL; }
    memcpy(out, a, (size_t)(e - a));
    out[e - a] = '\0';
    return out;
}

static int catpp_proj_ends_ci(const char* s, const char* suffix) {
    size_t ns;
    size_t nf;
    size_t i;
    if (s == NULL || suffix == NULL) { return 0; }
    ns = strlen(s);
    nf = strlen(suffix);
    if (nf > ns) { return 0; }
    for (i = 0; i < nf; i++) {
        char a = s[ns - nf + i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z') { a = (char)(a - 'A' + 'a'); }
        if (b >= 'A' && b <= 'Z') { b = (char)(b - 'A' + 'a'); }
        if (a != b) { return 0; }
    }
    return 1;
}

static int catpp_proj_starts(const char* s, const char* prefix) {
    size_t n;
    if (s == NULL || prefix == NULL) { return 0; }
    n = strlen(prefix);
    return strncmp(s, prefix, n) == 0;
}

static int catpp_proj_contains_ci(const char* s, const char* needle) {
    size_t ns;
    size_t nn;
    size_t i;
    size_t j;
    if (s == NULL || needle == NULL) { return 0; }
    ns = strlen(s);
    nn = strlen(needle);
    if (nn == 0 || nn > ns) { return 0; }
    for (i = 0; i + nn <= ns; i++) {
        for (j = 0; j < nn; j++) {
            char a = s[i + j];
            char b = needle[j];
            if (a >= 'A' && a <= 'Z') { a = (char)(a - 'A' + 'a'); }
            if (b >= 'A' && b <= 'Z') { b = (char)(b - 'A' + 'a'); }
            if (a != b) { break; }
        }
        if (j == nn) { return 1; }
    }
    return 0;
}

static int catpp_proj_error(const char* msg) {
    fprintf(stderr, "catpp: error: %s\n", msg == NULL ? "" : msg);
    return 1;
}

static char* catpp_proj_cwd(void) {
#ifdef _WIN32
    char buf[4096];
    if (_getcwd(buf, sizeof(buf)) == NULL) { return catpp_proj_strdup("."); }
    return catpp_proj_strdup(buf);
#else
    char buf[4096];
    if (getcwd(buf, sizeof(buf)) == NULL) { return catpp_proj_strdup("."); }
    return catpp_proj_strdup(buf);
#endif
}

static char* catpp_proj_basename(const char* path) {
    size_t n;
    size_t i;
    if (path == NULL) { return catpp_proj_strdup("project"); }
    n = strlen(path);
    while (n > 0 && (path[n - 1] == '/' || path[n - 1] == '\\')) { n--; }
    i = n;
    while (i > 0 && path[i - 1] != '/' && path[i - 1] != '\\') { i--; }
    if (i == n) { return catpp_proj_strdup("project"); }
    {
        char* out = (char*)malloc(n - i + 1);
        if (out == NULL) { return NULL; }
        memcpy(out, path + i, n - i);
        out[n - i] = '\0';
        return out;
    }
}

static char* catpp_proj_parent(const char* path) {
    size_t n;
    size_t i;
    if (path == NULL) { return NULL; }
    n = strlen(path);
    while (n > 0 && (path[n - 1] == '/' || path[n - 1] == '\\')) { n--; }
    if (n == 0) { return NULL; }
    i = n;
    while (i > 0 && path[i - 1] != '/' && path[i - 1] != '\\') { i--; }
    if (i == 0) { return NULL; }
#ifdef _WIN32
    if (i == 1) { return NULL; }
    if (i == 3 && path[1] == ':') { return catpp_proj_strdup(path); }
#endif
    {
        char* out = (char*)malloc(i + 1);
        if (out == NULL) { return NULL; }
        memcpy(out, path, i);
        out[i] = '\0';
        return out;
    }
}

static int catpp_proj_valid_field(const char* s) {
    size_t i;
    if (s == NULL || s[0] == '\0') { return 0; }
    if (strcmp(s, ".") == 0 || strcmp(s, "..") == 0) { return 0; }
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '/' || c == '\\' || c == ':' || c == '"' || c == '\n' || c == '\r' || c == '\t') { return 0; }
    }
    return 1;
}

static char* catpp_proj_find_lib_root(void) {
    char* dir = catpp_proj_cwd();
    int guard = 0;
    if (dir == NULL) { return NULL; }
    while (dir != NULL && guard < 128) {
        char* lp = catpp_proj_join(dir, "lib.xpp");
        int ok = lp != NULL && catpp_file_exists(lp) == 1;
        free(lp);
        if (ok) { return dir; }
        {
            char* up = catpp_proj_parent(dir);
            free(dir);
            dir = up;
        }
        guard++;
    }
    free(dir);
    return NULL;
}

/* Parses a quoted string starting at *pos (which must point at a double
 * quote). Decodes backslash escapes and appends the text to out. */
static int catpp_proj_parse_string(const char* s, size_t n, size_t* pos, CatppProjBuf* out) {
    size_t i = *pos;
    if (i >= n || s[i] != '"') { return 0; }
    i++;
    while (i < n) {
        char c = s[i++];
        if (c == '"') {
            *pos = i;
            return 1;
        }
        if (c == '\\' && i < n) {
            char e = s[i++];
            if (e == 'n') { c = '\n'; }
            else if (e == 't') { c = '\t'; }
            else if (e == 'r') { c = '\r'; }
            else { c = e; }
        }
        catpp_proj_buf_addc(out, c);
    }
    return 0;
}

static void catpp_proj_skip_string(const char* s, size_t n, size_t* pos) {
    size_t i = *pos;
    if (i >= n || s[i] != '"') { return; }
    i++;
    while (i < n) {
        if (s[i] == '\\' && i + 1 < n) { i += 2; continue; }
        if (s[i] == '"') { i++; break; }
        i++;
    }
    *pos = i;
}

static int catpp_proj_attr_strlist(const char* text, const char* attr, char*** out_items, int* out_count) {
    size_t n;
    size_t i = 0;
    *out_items = NULL;
    *out_count = 0;
    if (text == NULL || attr == NULL) { return 0; }
    n = strlen(text);
    while (i < n) {
        char c = text[i];
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            i += 2;
            while (i < n && text[i] != '\n') { i++; }
            continue;
        }
        if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(text[i] == '*' && text[i + 1] == '/')) { i++; }
            if (i + 1 < n) { i += 2; }
            continue;
        }
        if (c == '"') { catpp_proj_skip_string(text, n, &i); continue; }
        if (c == '@') {
            size_t as = i + 1;
            size_t ae = as;
            while (ae < n && ((text[ae] >= 'a' && text[ae] <= 'z') || (text[ae] >= 'A' && text[ae] <= 'Z') || (text[ae] >= '0' && text[ae] <= '9') || text[ae] == '_')) { ae++; }
            if (ae > as && strlen(attr) == ae - as && strncmp(text + as, attr, ae - as) == 0) {
                size_t p = ae;
                int found = 0;
                char** items = NULL;
                int count = 0;
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && text[p] == ':') { p++; }
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && text[p] == '"') {
                    CatppProjBuf b;
                    catpp_proj_buf_init(&b);
                    if (catpp_proj_parse_string(text, n, &p, &b)) { found = 1; }
                    items = (char**)malloc(sizeof(char*));
                    if (items != NULL) {
                        items[0] = catpp_proj_strdup(b.data == NULL ? "" : b.data);
                        count = 1;
                    }
                    catpp_proj_buf_free(&b);
                } else if (p < n && text[p] == '[') {
                    p++;
                    found = 1;
                    while (p < n) {
                        while (p < n && (catpp_proj_is_space(text[p]) || text[p] == ',')) { p++; }
                        if (p >= n || text[p] == ']') { p++; break; }
                        if (text[p] == '"') {
                            CatppProjBuf b;
                            char** next;
                            catpp_proj_buf_init(&b);
                            if (!catpp_proj_parse_string(text, n, &p, &b)) {
                                catpp_proj_buf_free(&b);
                                break;
                            }
                            next = (char**)realloc(items, sizeof(char*) * (size_t)(count + 1));
                            if (next != NULL) {
                                items = next;
                                items[count] = catpp_proj_strdup(b.data == NULL ? "" : b.data);
                                count++;
                            }
                            catpp_proj_buf_free(&b);
                        } else {
                            break;
                        }
                    }
                }
                if (found) {
                    *out_items = items;
                    *out_count = count;
                    return 1;
                }
                free(items);
            }
            i = ae;
            continue;
        }
        i++;
    }
    return 0;
}

static void catpp_proj_free_list(char** items, int count) {
    int i;
    if (items == NULL) { return; }
    for (i = 0; i < count; i++) { free(items[i]); }
    free(items);
}

static void catpp_proj_append_quoted(CatppProjBuf* b, const char* s) {
    size_t i;
    catpp_proj_buf_addc(b, '"');
    if (s != NULL) {
        for (i = 0; s[i] != '\0'; i++) {
            if (s[i] == '"' || s[i] == '\\') { catpp_proj_buf_addc(b, '\\'); }
            catpp_proj_buf_addc(b, s[i]);
        }
    }
    catpp_proj_buf_addc(b, '"');
}

static int catpp_proj_attr_replace_text(const char* text, const char* attr, char** items, int count, char** out) {
    CatppProjBuf repl;
    CatppProjBuf result;
    size_t n;
    size_t i = 0;
    size_t at_start = 0;
    size_t at_end = 0;
    int found = 0;
    int k;
    *out = NULL;
    if (text == NULL || attr == NULL) { return 0; }
    n = strlen(text);
    while (i < n) {
        char c = text[i];
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            i += 2;
            while (i < n && text[i] != '\n') { i++; }
            continue;
        }
        if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(text[i] == '*' && text[i + 1] == '/')) { i++; }
            if (i + 1 < n) { i += 2; }
            continue;
        }
        if (c == '"') { catpp_proj_skip_string(text, n, &i); continue; }
        if (c == '@') {
            size_t as = i + 1;
            size_t ae = as;
            while (ae < n && ((text[ae] >= 'a' && text[ae] <= 'z') || (text[ae] >= 'A' && text[ae] <= 'Z') || (text[ae] >= '0' && text[ae] <= '9') || text[ae] == '_')) { ae++; }
            if (ae > as && strlen(attr) == ae - as && strncmp(text + as, attr, ae - as) == 0) {
                size_t p = ae;
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && text[p] == ':') { p++; }
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && (text[p] == '"' || text[p] == '[')) {
                    at_start = i;
                    while (p < n) {
                        if (text[p] == '"') { catpp_proj_skip_string(text, n, &p); continue; }
                        if (text[p] == ';') { p++; break; }
                        p++;
                    }
                    at_end = p;
                    found = 1;
                    break;
                }
            }
            i = ae;
            continue;
        }
        i++;
    }
    catpp_proj_buf_init(&repl);
    catpp_proj_buf_addc(&repl, '@');
    catpp_proj_buf_add(&repl, attr);
    catpp_proj_buf_add(&repl, ": [");
    for (k = 0; k < count; k++) {
        if (k > 0) { catpp_proj_buf_add(&repl, ", "); }
        catpp_proj_append_quoted(&repl, items[k]);
    }
    catpp_proj_buf_add(&repl, "];");
    catpp_proj_buf_init(&result);
    if (found) {
        catpp_proj_buf_addn(&result, text, at_start);
        catpp_proj_buf_add(&result, repl.data);
        catpp_proj_buf_add(&result, text + at_end);
    } else {
        catpp_proj_buf_add(&result, repl.data);
        catpp_proj_buf_addc(&result, '\n');
        catpp_proj_buf_add(&result, text);
    }
    catpp_proj_buf_free(&repl);
    *out = result.data;
    return result.data != NULL;
}

static int catpp_proj_attr_write(const char* path, const char* text, const char* attr, char** items, int count) {
    char* next = NULL;
    int rc;
    if (!catpp_proj_attr_replace_text(text, attr, items, count, &next)) { return -1; }
    rc = catpp_write_file(path, next, strlen(next));
    free(next);
    return rc;
}

static int catpp_proj_name_match(const char* entry, const char* name) {
    size_t i = 0;
    size_t n;
    if (entry == NULL || name == NULL) { return 0; }
    n = strlen(name);
    while (entry[i] != '\0' && entry[i] != '@') { i++; }
    return i == n && strncmp(entry, name, n) == 0;
}

/* Reads the four string fields of each @deps entry, flattened into one list.
 * Returns 1 when @deps exists, 0 when it is absent, -1 when it is malformed. */
static int catpp_proj_read_deps(const char* text, char*** out_items, int* out_count) {
    size_t n;
    size_t i = 0;
    *out_items = NULL;
    *out_count = 0;
    if (text == NULL) { return 0; }
    n = strlen(text);
    while (i < n) {
        char c = text[i];
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            i += 2;
            while (i < n && text[i] != '\n') { i++; }
            continue;
        }
        if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(text[i] == '*' && text[i + 1] == '/')) { i++; }
            if (i + 1 < n) { i += 2; }
            continue;
        }
        if (c == '"') { catpp_proj_skip_string(text, n, &i); continue; }
        if (c == '@') {
            size_t as = i + 1;
            size_t ae = as;
            while (ae < n && ((text[ae] >= 'a' && text[ae] <= 'z') || (text[ae] >= 'A' && text[ae] <= 'Z') || (text[ae] >= '0' && text[ae] <= '9') || text[ae] == '_')) { ae++; }
            if (ae - as == 4 && strncmp(text + as, "deps", 4) == 0) {
                size_t p = ae;
                char** items = NULL;
                int count = 0;
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && text[p] == ':') { p++; }
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p >= n || text[p] != '[') { return -1; }
                p++;
                for (;;) {
                    while (p < n && (catpp_proj_is_space(text[p]) || text[p] == ',')) { p++; }
                    if (p >= n) { break; }
                    if (text[p] == ']') { *out_items = items; *out_count = count; return 1; }
                    if (text[p] != '{') { catpp_proj_free_list(items, count); return -1; }
                    p++;
                    for (;;) {
                        CatppProjBuf b;
                        char** next;
                        while (p < n && (catpp_proj_is_space(text[p]) || text[p] == ',')) { p++; }
                        if (p >= n) { catpp_proj_free_list(items, count); return -1; }
                        if (text[p] == '}') { p++; break; }
                        if (text[p] != '"') { catpp_proj_free_list(items, count); return -1; }
                        catpp_proj_buf_init(&b);
                        if (!catpp_proj_parse_string(text, n, &p, &b)) { catpp_proj_buf_free(&b); catpp_proj_free_list(items, count); return -1; }
                        next = (char**)realloc(items, sizeof(char*) * (size_t)(count + 1));
                        if (next == NULL) { catpp_proj_buf_free(&b); catpp_proj_free_list(items, count); return -1; }
                        items = next;
                        items[count] = catpp_proj_strdup(b.data == NULL ? "" : b.data);
                        count++;
                        catpp_proj_buf_free(&b);
                    };
                };
                catpp_proj_free_list(items, count);
                return -1;
            };
            i = ae;
            continue;
        };
        i++;
    };
    return 0;
}

static int catpp_proj_replace_deps_text(const char* text, char** fields, int count, char** out) {
    CatppProjBuf repl;
    CatppProjBuf result;
    size_t n;
    size_t i = 0;
    size_t at_start = 0;
    size_t at_end = 0;
    int found = 0;
    int k;
    *out = NULL;
    if (text == NULL) { return 0; }
    n = strlen(text);
    while (i < n) {
        char c = text[i];
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            i += 2;
            while (i < n && text[i] != '\n') { i++; }
            continue;
        }
        if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(text[i] == '*' && text[i + 1] == '/')) { i++; }
            if (i + 1 < n) { i += 2; }
            continue;
        }
        if (c == '"') { catpp_proj_skip_string(text, n, &i); continue; }
        if (c == '@') {
            size_t as = i + 1;
            size_t ae = as;
            while (ae < n && ((text[ae] >= 'a' && text[ae] <= 'z') || (text[ae] >= 'A' && text[ae] <= 'Z') || (text[ae] >= '0' && text[ae] <= '9') || text[ae] == '_')) { ae++; }
            if (ae - as == 4 && strncmp(text + as, "deps", 4) == 0) {
                size_t p = ae;
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && text[p] == ':') { p++; }
                while (p < n && catpp_proj_is_space(text[p])) { p++; }
                if (p < n && (text[p] == '[' || text[p] == '"')) {
                    at_start = i;
                    while (p < n) {
                        if (text[p] == '"') { catpp_proj_skip_string(text, n, &p); continue; }
                        if (text[p] == '/' && p + 1 < n && text[p + 1] == '/') {
                            p += 2;
                            while (p < n && text[p] != '\n') { p++; }
                            continue;
                        };
                        if (text[p] == '/' && p + 1 < n && text[p + 1] == '*') {
                            p += 2;
                            while (p + 1 < n && !(text[p] == '*' && text[p + 1] == '/')) { p++; }
                            if (p + 1 < n) { p += 2; }
                            continue;
                        };
                        if (text[p] == ';') { p++; break; }
                        p++;
                    };
                    at_end = p;
                    found = 1;
                    break;
                };
            };
            i = ae;
            continue;
        };
        i++;
    };
    catpp_proj_buf_init(&repl);
    catpp_proj_buf_add(&repl, "@deps: [");
    if (count > 0) { catpp_proj_buf_add(&repl, "\n"); }
    for (k = 0; k + 3 < count; k += 4) {
        catpp_proj_buf_add(&repl, "    { ");
        catpp_proj_append_quoted(&repl, fields[k]);
        catpp_proj_buf_add(&repl, ", ");
        catpp_proj_append_quoted(&repl, fields[k + 1]);
        catpp_proj_buf_add(&repl, ", ");
        catpp_proj_append_quoted(&repl, fields[k + 2]);
        catpp_proj_buf_add(&repl, ", ");
        catpp_proj_append_quoted(&repl, fields[k + 3]);
        catpp_proj_buf_add(&repl, " },\n");
    };
    catpp_proj_buf_add(&repl, "];");
    catpp_proj_buf_init(&result);
    if (found) {
        catpp_proj_buf_addn(&result, text, at_start);
        catpp_proj_buf_add(&result, repl.data);
        catpp_proj_buf_add(&result, text + at_end);
    } else {
        catpp_proj_buf_add(&result, repl.data);
        catpp_proj_buf_addc(&result, '\n');
        catpp_proj_buf_add(&result, text);
    };
    catpp_proj_buf_free(&repl);
    *out = result.data;
    return result.data != NULL;
}

static int catpp_proj_update_pin(const char* libpath, const char* name, const char* version, const char* url, const char* hash) {
    CatppProjBuf libtext;
    char** fields = NULL;
    int count = 0;
    char** next = NULL;
    int nnext = 0;
    int rc;
    int got;
    uint64_t len = 0;
    char* raw;
    char* out = NULL;
    int i;
    raw = catpp_read_file(libpath, &len);
    if (raw == NULL) { return catpp_proj_error("cannot read project lib.xpp"); }
    catpp_proj_buf_init(&libtext);
    catpp_proj_buf_addn(&libtext, raw, (size_t)len);
    free(raw);
    got = catpp_proj_read_deps(libtext.data, &fields, &count);
    if (got < 0 || (count % 4) != 0) {
        catpp_proj_free_list(fields, count);
        catpp_proj_buf_free(&libtext);
        return catpp_proj_error("invalid @deps entry in project lib.xpp");
    };
    next = (char**)malloc(sizeof(char*) * (size_t)(count + 5));
    if (next == NULL) { catpp_proj_free_list(fields, count); catpp_proj_buf_free(&libtext); return catpp_proj_error("out of memory"); }
    for (i = 0; i + 3 < count; i += 4) {
        if (strcmp(fields[i], name) != 0) {
            next[nnext++] = catpp_proj_strdup(fields[i]);
            next[nnext++] = catpp_proj_strdup(fields[i + 1]);
            next[nnext++] = catpp_proj_strdup(fields[i + 2]);
            next[nnext++] = catpp_proj_strdup(fields[i + 3]);
        };
    };
    next[nnext++] = catpp_proj_strdup(name);
    next[nnext++] = catpp_proj_strdup(version);
    next[nnext++] = catpp_proj_strdup(url);
    next[nnext++] = catpp_proj_strdup(hash);
    if (!catpp_proj_replace_deps_text(libtext.data, next, nnext, &out)) {
        rc = catpp_proj_error("cannot write project lib.xpp");
    } else if (catpp_write_file(libpath, out, strlen(out)) != 0) {
        rc = catpp_proj_error("cannot write project lib.xpp");
    } else {
        rc = 0;
    };
    free(out);
    for (i = 0; i < nnext; i++) { free(next[i]); }
    free(next);
    catpp_proj_free_list(fields, count);
    catpp_proj_buf_free(&libtext);
    return rc;
}

static int catpp_proj_write_file_text(const char* path, const char* text) {
    return catpp_write_file(path, text, strlen(text));
}

static int catpp_proj_inside_git_repo(void) {
    char* dir = catpp_proj_cwd();
    int guard = 0;
    if (dir == NULL) { return 0; }
    while (dir != NULL && guard < 128) {
        char* g = catpp_proj_join(dir, ".git");
        int ok = g != NULL && catpp_file_exists(g) == 1;
        free(g);
        if (ok) { free(dir); return 1; }
        {
            char* up = catpp_proj_parent(dir);
            free(dir);
            dir = up;
        }
        guard++;
    }
    free(dir);
    return 0;
}

static int catpp_proj_git_setup(const char* dir, int no_git) {
    char* gitignore;
    char* temp;
    char* outp;
    char* errp;
    char* errraw;
    uint64_t elen = 0;
    int rc;
    char msg[2048];
    const char* content;
    if (no_git) { return 0; }
    gitignore = catpp_proj_join(dir, ".gitignore");
    if (gitignore == NULL) { return catpp_proj_error("out of memory"); }
    if (catpp_file_exists(gitignore) != 1) {
        content = "# Catpp build output\n.catpp/\n.catpp-cache/\n*.exe\n*.exe.c\n*.o\n*.tokens.txt\n*.ast.txt\n*.apex.txt\n*.ir\n";
        if (catpp_write_file(gitignore, content, (unsigned long long)strlen(content)) != 0) {
            free(gitignore);
            return catpp_proj_error("cannot write .gitignore");
        };
    };
    free(gitignore);
    if (catpp_proj_inside_git_repo()) { return 0; }
    temp = catpp_make_temp_dir("git");
    if (temp == NULL) { return catpp_proj_error("cannot make a temporary folder for git init"); }
    outp = catpp_proj_join(temp, "out.txt");
    errp = catpp_proj_join(temp, "err.txt");
    if (outp == NULL || errp == NULL) {
        free(outp);
        free(errp);
        catpp_remove_tree(temp);
        free(temp);
        return catpp_proj_error("out of memory");
    };
    rc = catpp_run_capture(dir, "git init --quiet", outp, errp);
    if (rc != 0) {
        errraw = catpp_read_file(errp, &elen);
        if (errraw != NULL && elen > 0) {
            snprintf(msg, sizeof(msg), "git init failed: %s", errraw);
            if (strchr(msg, '\n') != NULL) { *strchr(msg, '\n') = '\0'; }
            catpp_proj_error(msg);
        } else {
            catpp_proj_error("git init failed");
        };
        free(errraw);
        free(outp);
        free(errp);
        catpp_remove_tree(temp);
        free(temp);
        return 1;
    };
    free(outp);
    free(errp);
    catpp_remove_tree(temp);
    free(temp);
    return 0;
}

static int catpp_proj_new(const char* name, int no_git) {
    char* lib;
    char* app;
    char* content;
    size_t need;
    int rc = 0;
    if (name == NULL || !catpp_proj_valid_field(name)) {
        fprintf(stderr, "catpp: error: invalid project name `%s` (use one folder name with no path separators)\n", name == NULL ? "" : name);
        return 2;
    }
    if (catpp_file_exists(name) == 1) {
        char msg[1200];
        snprintf(msg, sizeof(msg), "project folder already exists: %s", name);
        return catpp_proj_error(msg);
    }
    if (catpp_mkdir_p(name) != 0) { return catpp_proj_error("cannot create project folder"); }
    lib = catpp_proj_join(name, "lib.xpp");
    app = catpp_proj_join(name, "app.xpp");
    need = strlen(name) * 2 + 256;
    content = (char*)malloc(need);
    if (content == NULL) { free(lib); free(app); return catpp_proj_error("out of memory"); }
    snprintf(content, need, "@name: \"%s\";\n@version: \"0.1.0\";\n@deps: [];\n", name);
    if (catpp_proj_write_file_text(lib, content) != 0) { rc = catpp_proj_error("cannot write project lib.xpp"); }
    free(content);
    if (rc == 0) {
        char* apptext = (char*)malloc(strlen(name) + 256);
        if (apptext == NULL) { rc = catpp_proj_error("out of memory"); }
        else {
            snprintf(apptext, strlen(name) + 256, "@name: \"%s\";\n@version: \"0.1.0\";\n@deps: [];\n// Project entry file. Run it with `catpp run`.\ni32 main() { return 0; };\n", name);
            if (catpp_proj_write_file_text(app, apptext) != 0) { rc = catpp_proj_error("cannot write project app.xpp"); }
            free(apptext);
        };
    }
    if (rc == 0) { rc = catpp_proj_git_setup(name, no_git); }
    if (rc == 0) { printf("created project %s in %s/\n", name, name); }
    free(lib);
    free(app);
    return rc;
}

static int catpp_proj_init(int no_git) {
    char* cwd = catpp_proj_cwd();
    char* base = catpp_proj_basename(cwd);
    char* lib = catpp_proj_join(cwd, "lib.xpp");
    char* app = catpp_proj_join(cwd, "app.xpp");
    char* mainp = catpp_proj_join(cwd, "main.xpp");
    char* content;
    size_t need;
    int rc = 0;
    if (!catpp_proj_valid_field(base)) {
        free(cwd);
        free(base);
        free(lib);
        free(app);
        free(mainp);
        return catpp_proj_error("cannot use this folder name as a project name; run `catpp new <name>` instead");
    }
    if (catpp_file_exists(lib) == 1) {
        free(cwd); free(base); free(lib); free(app); free(mainp);
        return catpp_proj_error("project already initialized (lib.xpp exists)");
    }
    need = strlen(base) + 256;
    content = (char*)malloc(need);
    if (content == NULL) { free(cwd); free(base); free(lib); free(app); free(mainp); return catpp_proj_error("out of memory"); }
    snprintf(content, need, "@name: \"%s\";\n@version: \"0.1.0\";\n@deps: [];\n", base);
    if (catpp_proj_write_file_text(lib, content) != 0) { rc = catpp_proj_error("cannot write project lib.xpp"); }
    free(content);
    if (rc == 0 && catpp_file_exists(app) != 1 && catpp_file_exists(mainp) != 1) {
        char* apptext = (char*)malloc(strlen(base) + 256);
        if (apptext == NULL) { rc = catpp_proj_error("out of memory"); }
        else {
            snprintf(apptext, strlen(base) + 256, "@name: \"%s\";\n@version: \"0.1.0\";\n@deps: [];\n// Project entry file. Run it with `catpp run`.\ni32 main() { return 0; };\n", base);
            if (catpp_proj_write_file_text(app, apptext) != 0) { rc = catpp_proj_error("cannot write project app.xpp"); }
            free(apptext);
        };
    }
    if (rc == 0) { rc = catpp_proj_git_setup(cwd, no_git); }
    if (rc == 0) { printf("initialized project %s in %s\n", base, cwd); }
    free(cwd);
    free(base);
    free(lib);
    free(app);
    free(mainp);
    return rc;
}

static int catpp_proj_url_kind(const char* url) {
    if (url == NULL || url[0] == '\0') { return 0; }
    if (catpp_proj_ends_ci(url, ".tar") || catpp_proj_ends_ci(url, ".tar.gz") || catpp_proj_ends_ci(url, ".tgz") || catpp_proj_ends_ci(url, ".zip") || catpp_proj_ends_ci(url, ".gz")) { return -1; }
    if (catpp_proj_starts(url, "file://")) {
        if (url[7] == '\0') { return 0; }
        return 2;
    }
    if (catpp_proj_starts(url, "https://")) {
        if (url[8] == '\0') { return 0; }
        return 3;
    }
    if (catpp_proj_starts(url, "ssh://")) {
        if (url[6] == '\0') { return 0; }
        return 4;
    }
    if (strstr(url, "://") != NULL) { return 0; }
    /* scp-like ssh URL: user@host:path */
    {
        const char* at = strchr(url, '@');
        const char* colon = strchr(url, ':');
        const char* slash = strchr(url, '/');
        if (at != NULL && colon != NULL && at > url && colon > at && (slash == NULL || colon < slash)) {
            return 4;
        }
    }
    if (catpp_file_exists(url) == 1) { return 1; }
    /* A missing local path is still a local-path candidate: the store scan
     * may find it already installed and skip the fetch. */
    return 5;
}

static int catpp_proj_capture(const char* cwd, const char* cmd, CatppProjBuf* out, CatppProjBuf* err) {
    char* temp;
    char* outp;
    char* errp;
    char* raw;
    uint64_t len;
    int rc;
    if (out != NULL) { catpp_proj_buf_init(out); }
    if (err != NULL) { catpp_proj_buf_init(err); }
    temp = catpp_make_temp_dir("cap");
    if (temp == NULL) { return -1; }
    outp = catpp_proj_join(temp, "out.txt");
    errp = catpp_proj_join(temp, "err.txt");
    rc = catpp_run_capture(cwd, cmd, outp, errp);
    if (out != NULL) {
        len = 0;
        raw = catpp_read_file(outp, &len);
        if (raw != NULL) { catpp_proj_buf_addn(out, raw, (size_t)len); free(raw); }
    }
    if (err != NULL) {
        len = 0;
        raw = catpp_read_file(errp, &len);
        if (raw != NULL) { catpp_proj_buf_addn(err, raw, (size_t)len); free(raw); }
    }
    free(outp);
    free(errp);
    catpp_remove_tree(temp);
    free(temp);
    return rc;
}

static char* catpp_proj_origin_url(const char* dir) {
    char* cfg = catpp_proj_join(dir, ".git/config");
    char* text = catpp_read_file(cfg, NULL);
    char* result = NULL;
    char* line;
    free(cfg);
    if (text == NULL) { return NULL; }
    line = text;
    while (line != NULL && *line != '\0') {
        char* end = strchr(line, '\n');
        if (end != NULL) { *end = '\0'; }
        {
            char* p = line;
            while (*p == ' ' || *p == '\t') { p++; }
            if (strncmp(p, "url =", 5) == 0) {
                p += 5;
                while (*p == ' ' || *p == '\t') { p++; }
                result = catpp_proj_trim(p);
                break;
            }
        }
        if (end == NULL) { break; }
        line = end + 1;
    }
    free(text);
    return result;
}

static int catpp_proj_url_same(const char* a, const char* b) {
    if (a == NULL || b == NULL) { return 0; }
    if (strcmp(a, b) == 0) { return 1; }
    if (strstr(a, "://") == NULL && strchr(a, '@') == NULL && strstr(b, "://") == NULL && strchr(b, '@') == NULL) {
        char* ra = catpp_real_path(a);
        char* rb = catpp_real_path(b);
        int eq = ra != NULL && rb != NULL && strcmp(ra, rb) == 0;
        free(ra);
        free(rb);
        return eq;
    }
    return 0;
}

static int catpp_proj_hash_at(const char* dir, char** out_hash) {
    CatppProjBuf b;
    char* cmd;
    char* q;
    int rc;
    *out_hash = NULL;
    q = catpp_shell_quote(dir);
    if (q == NULL) { return -1; }
    cmd = (char*)malloc(strlen(q) + 64);
    if (cmd == NULL) { free(q); return -1; }
    sprintf(cmd, "git -C %s rev-parse HEAD", q);
    free(q);
    rc = catpp_proj_capture(NULL, cmd, &b, NULL);
    free(cmd);
    if (rc != 0) { catpp_proj_buf_free(&b); return -1; }
    {
        char* t = catpp_proj_trim(b.data);
        catpp_proj_buf_free(&b);
        if (t == NULL || t[0] == '\0') { free(t); return -1; }
        /* A commit hash is hex; keep only the first token. */
        {
            char* p = t;
            while (*p != '\0' && !catpp_proj_is_space(*p)) { p++; }
            *p = '\0';
        }
        *out_hash = t;
        return 0;
    }
}

static int catpp_proj_scan_store(const char* store, const char* url, const char* version, char** out_path, char** out_name, char** out_hash) {
    char* list;
    int pos = 0;
    char* nm;
    int found = 0;
    *out_path = NULL;
    *out_name = NULL;
    *out_hash = NULL;
    if (store == NULL || catpp_file_exists(store) != 1) { return 0; }
    list = catpp_list_dirs(store);
    if (list == NULL) { return 0; }
    while ((nm = catpp_list_next(list, &pos)) != NULL) {
        if (strcmp(nm, ".") != 0 && strcmp(nm, "..") != 0) {
            char* d1 = catpp_proj_join(store, nm);
            char* d2 = catpp_proj_join(d1, version);
            char* lp = catpp_proj_join(d2, "lib.xpp");
            if (catpp_file_exists(lp) == 1) {
                char* origin = catpp_proj_origin_url(d2);
                if (catpp_proj_url_same(origin, url)) {
                    char* h = NULL;
                    if (catpp_proj_hash_at(d2, &h) == 0) {
                        *out_path = d2;
                        *out_name = catpp_proj_strdup(nm);
                        *out_hash = h;
                        found = 1;
                        free(lp);
                        free(origin);
                        free(d1);
                        free(nm);
                        break;
                    }
                    free(h);
                }
                free(origin);
            }
            free(lp);
            free(d1);
        }
        free(nm);
    }
    free(list);
    return found;
}

static int catpp_proj_is_auth_error(const char* err) {
    if (err == NULL) { return 0; }
    return catpp_proj_contains_ci(err, "authentication failed") ||
        catpp_proj_contains_ci(err, "could not read username") ||
        catpp_proj_contains_ci(err, "could not read password") ||
        catpp_proj_contains_ci(err, "terminal prompts disabled") ||
        catpp_proj_contains_ci(err, "permission denied") ||
        catpp_proj_contains_ci(err, "publickey") ||
        catpp_proj_contains_ci(err, "invalid username or token") ||
        catpp_proj_contains_ci(err, "access denied") ||
        catpp_proj_contains_ci(err, "repository not found") ||
        catpp_proj_contains_ci(err, "support for password authentication");
}

static int catpp_proj_add(const char* url, const char* version, int local) {
    char* cwd = NULL;
    char* root = NULL;
    char* libpath = NULL;
    char* store = NULL;
    char* self = NULL;
    char* temp = NULL;
    char* repo = NULL;
    char* outp = NULL;
    char* errp = NULL;
    char* cmdbuf = NULL;
    char* qurl = NULL;
    char* qver = NULL;
    char* qrepo = NULL;
    char* qtag = NULL;
    char* name = NULL;
    char* ver = NULL;
    char* hash = NULL;
    char* target = NULL;
    char* existing_path = NULL;
    char* existing_name = NULL;
    char* existing_hash = NULL;
    char** meta_name = NULL;
    char** meta_ver = NULL;
    int meta_name_count = 0;
    int meta_ver_count = 0;
    CatppProjBuf outb;
    CatppProjBuf errb;
    CatppProjBuf repotext;
    int kind;
    int local_missing = 0;
    int rc;
    int result = 1;
    char msg[2048];
    const char* tag_cmd;
    uint64_t flen = 0;
    char* raw;

    catpp_proj_buf_init(&outb);
    catpp_proj_buf_init(&errb);
    catpp_proj_buf_init(&repotext);
    kind = catpp_proj_url_kind(url);
    if (kind <= 0) {
        if (kind < 0) {
            snprintf(msg, sizeof(msg), "bad URL `%s`: tarballs are not supported; use a local path, file://, https or ssh git URL", url);
        } else {
            snprintf(msg, sizeof(msg), "bad URL `%s`: use a local path, file://, https or ssh git URL", url);
        }
        catpp_proj_error(msg);
        goto done;
    }
    if (kind == 5) { local_missing = 1; }
    if (version == NULL || version[0] == '\0') {
        catpp_proj_error("missing version for add (use: catpp add <url> <version>)");
        goto done;
    }
    if (!catpp_proj_valid_field(version)) {
        catpp_proj_error("invalid version: use one version name with no path separators");
        goto done;
    }
    cwd = catpp_proj_cwd();
    root = catpp_proj_find_lib_root();
    if (root == NULL) {
        snprintf(msg, sizeof(msg), "no project lib.xpp in `%s`; run `catpp init` or create lib.xpp, then add again", cwd == NULL ? "." : cwd);
        catpp_proj_error(msg);
        goto done;
    }
    libpath = catpp_proj_join(root, "lib.xpp");
    if (local) {
        store = catpp_proj_join(root, "libs");
    } else {
        self = catpp_self_dir();
        if (self == NULL) { catpp_proj_error("cannot find the compiler folder for the global library store"); goto done; }
        store = catpp_proj_join(self, "libs");
    }
    /* If the store already has this URL in the requested version folder, do
     * not fetch it again. */
    if (catpp_proj_scan_store(store, url, version, &existing_path, &existing_name, &existing_hash)) {
        snprintf(msg, sizeof(msg), "library %s@%s is already there: %s", existing_name, version, existing_path);
        printf("%s\n", msg);
        result = catpp_proj_update_pin(libpath, existing_name, version, url, existing_hash);
        goto done;
    }
    if (local_missing) {
        snprintf(msg, sizeof(msg), "bad URL `%s`: local path does not exist", url);
        catpp_proj_error(msg);
        goto done;
    }
    temp = catpp_make_temp_dir("add");
    if (temp == NULL) { catpp_proj_error("cannot make a temporary folder for the fetch"); goto done; }
    repo = catpp_proj_join(temp, "repo");
    outp = catpp_proj_join(temp, "out.txt");
    errp = catpp_proj_join(temp, "err.txt");
    qurl = catpp_shell_quote(url);
    qrepo = catpp_shell_quote(repo);
    if (qurl == NULL || qrepo == NULL) { catpp_proj_error("out of memory"); goto done; }
    cmdbuf = (char*)malloc(strlen(qurl) + strlen(qrepo) + 80);
    if (cmdbuf == NULL) { catpp_proj_error("out of memory"); goto done; }
    sprintf(cmdbuf, "git clone --quiet %s %s", qurl, qrepo);
    catpp_proj_buf_free(&outb);
    catpp_proj_buf_free(&errb);
    rc = catpp_proj_capture(cwd, cmdbuf, &outb, &errb);
    if (rc != 0) {
        if (catpp_proj_is_auth_error(errb.data)) {
            snprintf(msg, sizeof(msg), "authentication failed for `%s`: check your git credentials (Git never prompts)", url);
            catpp_proj_error(msg);
        } else {
            snprintf(msg, sizeof(msg), "git clone failed for `%s`: %s", url, (errb.data != NULL && errb.data[0] != '\0') ? errb.data : "git returned an error");
            /* Keep the message one clear line. */
            if (strchr(msg, '\n') != NULL) { *strchr(msg, '\n') = '\0'; }
            catpp_proj_error(msg);
        }
        goto done;
    }
    /* Tag with the requested name wins; otherwise keep default branch HEAD. */
    {
        CatppProjBuf tagcomb;
        catpp_proj_buf_init(&tagcomb);
        catpp_proj_buf_add(&tagcomb, "refs/tags/");
        catpp_proj_buf_add(&tagcomb, version);
        qtag = catpp_shell_quote(tagcomb.data);
        catpp_proj_buf_free(&tagcomb);
        if (qtag == NULL) { catpp_proj_error("out of memory"); goto done; }
        cmdbuf[0] = '\0';
        {
            char* tmpcmd = (char*)malloc(strlen(qtag) + 80);
            if (tmpcmd == NULL) { catpp_proj_error("out of memory"); goto done; }
            sprintf(tmpcmd, "git rev-parse --verify --quiet %s", qtag);
            catpp_proj_buf_free(&outb);
            catpp_proj_buf_free(&errb);
            rc = catpp_proj_capture(repo, tmpcmd, &outb, &errb);
            free(tmpcmd);
        }
        if (rc == 0 && outb.data != NULL && outb.data[0] != '\0') {
            char* tmpcmd;
            qver = catpp_shell_quote(version);
            if (qver == NULL) { catpp_proj_error("out of memory"); goto done; }
            tmpcmd = (char*)malloc(strlen(qver) + 96);
            if (tmpcmd == NULL) { catpp_proj_error("out of memory"); goto done; }
            sprintf(tmpcmd, "git checkout --quiet %s", qver);
            catpp_proj_buf_free(&outb);
            catpp_proj_buf_free(&errb);
            rc = catpp_proj_capture(repo, tmpcmd, &outb, &errb);
            free(tmpcmd);
            if (rc != 0) {
                snprintf(msg, sizeof(msg), "cannot check out version tag `%s`: %s", version, (errb.data != NULL && errb.data[0] != '\0') ? errb.data : "git checkout failed");
                if (strchr(msg, '\n') != NULL) { *strchr(msg, '\n') = '\0'; }
                catpp_proj_error(msg);
                goto done;
            }
        }
    }
    if (catpp_proj_hash_at(repo, &hash) != 0 || hash == NULL) {
        catpp_proj_error("cannot resolve the fetched commit hash");
        goto done;
    }
    {
        char* rlib = catpp_proj_join(repo, "lib.xpp");
        raw = catpp_read_file(rlib, &flen);
        free(rlib);
        if (raw == NULL) {
            snprintf(msg, sizeof(msg), "invalid lib.xpp in `%s`: no lib.xpp at the repository root", url);
            catpp_proj_error(msg);
            goto done;
        }
        catpp_proj_buf_reserve(&repotext, (size_t)flen);
        catpp_proj_buf_addn(&repotext, raw, (size_t)flen);
        free(raw);
    }
    catpp_proj_attr_strlist(repotext.data, "name", &meta_name, &meta_name_count);
    catpp_proj_attr_strlist(repotext.data, "version", &meta_ver, &meta_ver_count);
    if (meta_name_count < 1 || meta_name[0][0] == '\0') {
        snprintf(msg, sizeof(msg), "invalid lib.xpp in `%s`: missing @name", url);
        catpp_proj_error(msg);
        goto done;
    }
    if (meta_ver_count < 1 || meta_ver[0][0] == '\0') {
        snprintf(msg, sizeof(msg), "invalid lib.xpp in `%s`: missing @version", url);
        catpp_proj_error(msg);
        goto done;
    }
    name = catpp_proj_strdup(meta_name[0]);
    ver = catpp_proj_strdup(meta_ver[0]);
    if (!catpp_proj_valid_field(name)) {
        snprintf(msg, sizeof(msg), "invalid lib.xpp in `%s`: bad @name `%s`", url, name);
        catpp_proj_error(msg);
        goto done;
    }
    if (!catpp_proj_valid_field(ver)) {
        snprintf(msg, sizeof(msg), "invalid lib.xpp in `%s`: bad @version `%s`", url, ver);
        catpp_proj_error(msg);
        goto done;
    }
    if (strcmp(ver, version) != 0) {
        snprintf(msg, sizeof(msg), "version mismatch: requested `%s`, but lib.xpp in `%s` says @version `%s`", version, url, ver);
        catpp_proj_error(msg);
        goto done;
    }
    {
        char* d1 = catpp_proj_join(store, name);
        target = catpp_proj_join(d1, ver);
        free(d1);
    }
    if (catpp_file_exists(target) == 1) {
        char* h = NULL;
        if (catpp_proj_hash_at(target, &h) != 0 || h == NULL) {
            h = catpp_proj_strdup(hash);
        }
        snprintf(msg, sizeof(msg), "library %s@%s is already there: %s", name, ver, target);
        printf("%s\n", msg);
        result = catpp_proj_update_pin(libpath, name, ver, url, h);
        free(h);
        goto done;
    }
    {
        char* parent = catpp_proj_parent(target);
        int created_parent = 0;
        if (parent != NULL && catpp_file_exists(parent) != 1) {
            if (catpp_mkdir_p(parent) == 0) { created_parent = 1; }
        }
        if (catpp_move_dir(repo, target) != 0) {
            if (created_parent && parent != NULL) { catpp_remove_tree(parent); }
            free(parent);
            snprintf(msg, sizeof(msg), "cannot move fetched library into `%s`", target);
            catpp_proj_error(msg);
            goto done;
        }
        free(parent);
    }
    if (catpp_proj_update_pin(libpath, name, ver, url, hash) != 0) { goto done; }
    snprintf(msg, sizeof(msg), "added %s@%s (%s) to %s", name, ver, hash, target);
    printf("%s\n", msg);
    result = 0;

done:
    catpp_proj_buf_free(&outb);
    catpp_proj_buf_free(&errb);
    catpp_proj_buf_free(&repotext);
    catpp_proj_free_list(meta_name, meta_name_count);
    catpp_proj_free_list(meta_ver, meta_ver_count);
    free(cwd);
    free(root);
    free(libpath);
    free(store);
    free(self);
    if (temp != NULL) { catpp_remove_tree(temp); }
    free(temp);
    free(repo);
    free(outp);
    free(errp);
    free(cmdbuf);
    free(qurl);
    free(qver);
    free(qrepo);
    free(qtag);
    free(name);
    free(ver);
    free(hash);
    free(target);
    free(existing_path);
    free(existing_name);
    free(existing_hash);
    return result;
}

static int catpp_proj_task(const char* task) {
    char* root = catpp_proj_find_lib_root();
    char* lp;
    char* raw;
    uint64_t len = 0;
    char** items = NULL;
    int count = 0;
    int i;
    int result = 1;
    if (root == NULL) {
        catpp_proj_error("no project lib.xpp found; run `catpp init` or create lib.xpp");
        return 1;
    }
    lp = catpp_proj_join(root, "lib.xpp");
    raw = catpp_read_file(lp, &len);
    if (raw == NULL) {
        catpp_proj_error("cannot read project lib.xpp");
        free(root);
        free(lp);
        return 1;
    }
    catpp_proj_attr_strlist(raw, "tasks", &items, &count);
    for (i = 0; i < count; i++) {
        char* entry = items[i];
        char* sep = strchr(entry, '=');
        const char* cmd;
        if (sep == NULL) { sep = strchr(entry, ':'); }
        if (sep == NULL) { continue; }
        {
            size_t nlen = (size_t)(sep - entry);
            char* tname = (char*)malloc(nlen + 1);
            char* tr;
            if (tname == NULL) { break; }
            memcpy(tname, entry, nlen);
            tname[nlen] = '\0';
            tr = catpp_proj_trim(tname);
            if (strcmp(tr, task) == 0) {
                cmd = sep + 1;
                while (*cmd == ' ' || *cmd == '\t') { cmd++; }
                if (*cmd == '\0') {
                    char msg[1200];
                    snprintf(msg, sizeof(msg), "task `%s` has no command in %s", task, lp);
                    catpp_proj_error(msg);
                    free(tr);
                    free(tname);
                    result = 1;
                    goto done;
                }
                {
                    char* cmdtrim = catpp_proj_trim(cmd);
                    if (cmdtrim == NULL) { free(tr); free(tname); result = 1; goto done; }
                    result = catpp_run_shell(root, cmdtrim);
                    if (result < 0) { result = 1; }
                    free(cmdtrim);
                    free(tr);
                    free(tname);
                    goto done;
                }
            }
            free(tr);
            free(tname);
        }
    }
    {
        char msg[1200];
        snprintf(msg, sizeof(msg), "task `%s` is not listed in @tasks in %s", task, lp);
        catpp_proj_error(msg);
    }
    result = 1;
done:
    catpp_proj_free_list(items, count);
    free(raw);
    free(lp);
    free(root);
    return result;
}

/* Returns the entry file named by @entry in app.xpp, or the default main.xpp.
 * Returns NULL when app.xpp has no @entry attribute. */
static char* catpp_proj_app_entry_name(const char* apppath) {
    char* raw = catpp_read_file(apppath, NULL);
    char** items = NULL;
    int count = 0;
    char* out = NULL;
    if (raw == NULL) { return NULL; }
    if (catpp_proj_attr_strlist(raw, "entry", &items, &count) && count > 0 && items[0][0] != '\0') {
        out = catpp_proj_strdup(items[0]);
    };
    catpp_proj_free_list(items, count);
    free(raw);
    return out;
}

static int catpp_proj_file_has_main(const char* path) {
    char* raw = catpp_read_file(path, NULL);
    int found = 0;
    if (raw != NULL) {
        /* A simple literal check keeps app.xpp files with their own main()
         * working while metadata-only app.xpp files use @entry/main.xpp. */
        if (strstr(raw, "main(") != NULL) { found = 1; }
        free(raw);
    };
    return found;
}

/* Resolves the entry for a folder that has app.xpp or lib.xpp. */
static char* catpp_proj_entry_in_dir(const char* dir, int absolute, int* out_found) {
    char* lp = catpp_proj_join(dir, "lib.xpp");
    char* ap = catpp_proj_join(dir, "app.xpp");
    char* mp = catpp_proj_join(dir, "main.xpp");
    int has_lib = catpp_file_exists(lp) == 1;
    int has_app = catpp_file_exists(ap) == 1;
    int has_main = catpp_file_exists(mp) == 1;
    char* out = NULL;
    *out_found = 0;
    if (has_lib || has_app) {
        *out_found = 1;
        if (has_app) {
            char* ename = catpp_proj_app_entry_name(ap);
            if (ename != NULL) {
                char* ep = catpp_proj_join(dir, ename);
                if (absolute) { out = ep; }
                else { out = catpp_proj_strdup(ename); free(ep); };
                free(ename);
            } else if (has_main) {
                out = absolute ? catpp_proj_strdup(mp) : catpp_proj_strdup("main.xpp");
            } else if (catpp_proj_file_has_main(ap)) {
                out = absolute ? catpp_proj_strdup(ap) : catpp_proj_strdup("app.xpp");
            } else if (has_lib) {
                out = absolute ? catpp_proj_strdup(lp) : catpp_proj_strdup("lib.xpp");
            } else {
                out = absolute ? catpp_proj_strdup(mp) : catpp_proj_strdup("main.xpp");
            };
        } else if (has_main) {
            out = absolute ? catpp_proj_strdup(mp) : catpp_proj_strdup("main.xpp");
        } else if (has_lib) {
            out = absolute ? catpp_proj_strdup(lp) : catpp_proj_strdup("lib.xpp");
        };
    };
    free(lp);
    free(ap);
    free(mp);
    return out;
}

static char* catpp_proj_resolve_entry(void) {
    char* cwd = catpp_proj_cwd();
    char* dir;
    int guard = 0;
    if (cwd == NULL) { return NULL; }
    {
        int found = 0;
        char* out = catpp_proj_entry_in_dir(cwd, 0, &found);
        if (found) { free(cwd); return out; }
    }
    dir = catpp_proj_parent(cwd);
    free(cwd);
    while (dir != NULL && guard < 128) {
        int found = 0;
        char* out = catpp_proj_entry_in_dir(dir, 1, &found);
        if (found) { free(dir); return out; }
        {
            char* up = catpp_proj_parent(dir);
            free(dir);
            dir = up;
        }
        guard++;
    }
    free(dir);
    return NULL;
}

/* Project root for task lookup: the nearest folder with lib.xpp or app.xpp. */
static char* catpp_proj_root(void) {
    char* dir = catpp_proj_cwd();
    int guard = 0;
    if (dir == NULL) { return NULL; }
    while (dir != NULL && guard < 128) {
        char* lp = catpp_proj_join(dir, "lib.xpp");
        char* ap = catpp_proj_join(dir, "app.xpp");
        int ok = (catpp_file_exists(lp) == 1) || (catpp_file_exists(ap) == 1);
        free(lp);
        free(ap);
        if (ok) { return dir; }
        {
            char* up = catpp_proj_parent(dir);
            free(dir);
            dir = up;
        }
        guard++;
    }
    free(dir);
    return NULL;
}

#endif
