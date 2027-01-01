/* Catpp v0 C support part: var.h. Included by csupport.h and, in size mode, directly by generated C. */
#ifndef CATPP_CSUPPORT_VAR_H
#define CATPP_CSUPPORT_VAR_H

#include "core.h"

/* ---- Catpp Var runtime ----
 * Boxes are 1-based handles in a static table. Kinds: 0 empty, 1 int,
 * 2 float, 3 bool, 4 string (c8* or String::View bytes), 5 table, 7 missing key,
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
    if (kind == 4) { if (tc == 13) { return "String::View"; }; return "c8*"; };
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
    /* 1 u8 2 i8 3 u16 4 i16 5 u32 6 i32 7 u64 8 i64 9 bool 10 f32 11 f64 12 c8* 13 String::View 14 c8 */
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
static char* catpp_var_str_data(unsigned long long id) {
    return (char*)catpp_var_unwrap_str(id);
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

#endif
