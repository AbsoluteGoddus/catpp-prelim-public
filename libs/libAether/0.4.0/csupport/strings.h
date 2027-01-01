/* Catpp v0 C support part: strings.h. Included by csupport.h and, in size mode, directly by generated C. */
#ifndef CATPP_CSUPPORT_STRINGS_H
#define CATPP_CSUPPORT_STRINGS_H

#include "core.h"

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

/* 1 when the name starts with a dot (hidden helper folders, skipped by the
 * test runner). */
static int catpp_str_is_hidden(const char* s) {
    return s != NULL && s[0] == '.';
}


#ifndef CATPP_UTF8_HELPERS
#define CATPP_UTF8_HELPERS

/* ---- Amendment 015 string methods ---- */
typedef struct CatppStrView { const char* data; unsigned long long length; } CatppStrView;

static unsigned int catpp_utf8_len_u32(unsigned int cp) {
    if (cp <= 0x7Fu) { return 1u; }
    if (cp <= 0x7FFu) { return 2u; }
    if (cp <= 0xFFFFu) { return 3u; }
    return 4u;
}

static int catpp_utf8_cont(unsigned char b) { return (b & 0xC0u) == 0x80u; }

static unsigned int catpp_utf8_decode_at(const unsigned char* s, unsigned long long n, unsigned long long i, unsigned long long* adv) {
    unsigned char b0 = s[i];
    if (b0 < 0x80u) { *adv = 1; return (unsigned int)b0; }
    if (b0 >= 0xC2u && b0 <= 0xDFu && i + 1 < n && catpp_utf8_cont(s[i + 1])) {
        *adv = 2; return ((unsigned int)(b0 & 0x1Fu) << 6) | (unsigned int)(s[i + 1] & 0x3Fu);
    }
    if (b0 >= 0xE0u && b0 <= 0xEFu && i + 2 < n && catpp_utf8_cont(s[i + 1]) && catpp_utf8_cont(s[i + 2])) {
        unsigned int cp = ((unsigned int)(b0 & 0x0Fu) << 12) | ((unsigned int)(s[i + 1] & 0x3Fu) << 6) | (unsigned int)(s[i + 2] & 0x3Fu);
        if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) { *adv = 3; return cp; }
    }
    if (b0 >= 0xF0u && b0 <= 0xF4u && i + 3 < n && catpp_utf8_cont(s[i + 1]) && catpp_utf8_cont(s[i + 2]) && catpp_utf8_cont(s[i + 3])) {
        unsigned int cp = ((unsigned int)(b0 & 0x07u) << 18) | ((unsigned int)(s[i + 1] & 0x3Fu) << 12) | ((unsigned int)(s[i + 2] & 0x3Fu) << 6) | (unsigned int)(s[i + 3] & 0x3Fu);
        if (cp >= 0x10000u && cp <= 0x10FFFFu) { *adv = 4; return cp; }
    }
    *adv = 1; return 0xFFFDu;
}

static uint32_t* catpp_utf8_points(const char* s, unsigned long long n, unsigned long long* out_n) {
    uint32_t* out = (uint32_t*)malloc(sizeof(uint32_t) * (size_t)(n + 1));
    unsigned long long i = 0, k = 0;
    if (out == NULL) { *out_n = 0; return NULL; }
    const unsigned char* u = (const unsigned char*)s;
    while (i < n) {
        unsigned long long adv = 1;
        uint32_t cp = (uint32_t)catpp_utf8_decode_at(u, n, i, &adv);
        out[k++] = cp;
        i += adv;
    }
    *out_n = k;
    return out;
}

static int catpp_gcb_extend(unsigned int cp) {
    if (cp == 0x200Du || cp == 0x200Cu) { return 1; }
    if (cp >= 0x0300u && cp <= 0x036Fu) { return 1; }
    if (cp >= 0x0483u && cp <= 0x0489u) { return 1; }
    if (cp >= 0x0591u && cp <= 0x05BDu) { return 1; }
    if (cp >= 0x0610u && cp <= 0x061Au) { return 1; }
    if (cp >= 0x064Bu && cp <= 0x065Fu) { return 1; }
    if (cp >= 0x0670u && cp <= 0x0670u) { return 1; }
    if (cp >= 0x0900u && cp <= 0x0903u) { return 1; }
    if (cp >= 0x093Au && cp <= 0x094Fu) { return 1; }
    if (cp >= 0x0951u && cp <= 0x0957u) { return 1; }
    if (cp >= 0x0962u && cp <= 0x0963u) { return 1; }
    if (cp >= 0x1AB0u && cp <= 0x1AFFu) { return 1; }
    if (cp >= 0x1DC0u && cp <= 0x1DFFu) { return 1; }
    if (cp >= 0x20D0u && cp <= 0x20FFu) { return 1; }
    if (cp >= 0xFE00u && cp <= 0xFE0Fu) { return 1; }
    if (cp >= 0xFE20u && cp <= 0xFE2Fu) { return 1; }
    if (cp >= 0x1F3FBu && cp <= 0x1F3FFu) { return 1; }
    if (cp >= 0xE0020u && cp <= 0xE007Fu) { return 1; }
    if (cp >= 0xE0100u && cp <= 0xE01EFu) { return 1; }
    return 0;
}
static int catpp_gcb_spacing(unsigned int cp) {
    if (cp == 0x0903u || cp == 0x093Bu || cp == 0x093Eu || cp == 0x0940u || cp == 0x0949u || cp == 0x094Du) { return 1; }
    if (cp >= 0x0982u && cp <= 0x0983u) { return 1; }
    if (cp >= 0x0E33u && cp <= 0x0E33u) { return 1; }
    return 0;
}
static int catpp_gcb_control(unsigned int cp) {
    if (cp < 0x20u || (cp >= 0x7Fu && cp <= 0x9Fu)) { return cp != 0x200Du; }
    if (cp == 0x2028u || cp == 0x2029u) { return 1; }
    if (cp >= 0x200Bu && cp <= 0x200Fu) { return 1; }
    if (cp == 0xFEFFu) { return 1; }
    return 0;
}
static int catpp_gcb_ri(unsigned int cp) { return cp >= 0x1F1E6u && cp <= 0x1F1FFu; }
static int catpp_gcb_pict(unsigned int cp) {
    if (cp >= 0x1F000u && cp <= 0x1FAFFu) { return 1; }
    if (cp >= 0x2600u && cp <= 0x27BFu) { return 1; }
    if (cp >= 0x231Au && cp <= 0x23FFu) { return 1; }
    if (cp == 0x00A9u || cp == 0x00AEu || cp == 0x203Cu || cp == 0x2049u || cp == 0x2122u || cp == 0x2139u) { return 1; }
    return 0;
}
static int catpp_gcb_hangul_l(unsigned int cp) { return (cp >= 0x1100u && cp <= 0x115Fu) || (cp >= 0xA960u && cp <= 0xA97Cu); }
static int catpp_gcb_hangul_v(unsigned int cp) { return (cp >= 0x1160u && cp <= 0x11A7u) || (cp >= 0xD7B0u && cp <= 0xD7C6u); }
static int catpp_gcb_hangul_t(unsigned int cp) { return (cp >= 0x11A8u && cp <= 0x11FFu) || (cp >= 0xD7CBu && cp <= 0xD7FBu); }
static int catpp_gcb_hangul_lv(unsigned int cp) { return cp >= 0xAC00u && cp <= 0xD7A3u && ((cp - 0xAC00u) % 28u == 0u); }
static int catpp_gcb_hangul_lvt(unsigned int cp) { return cp >= 0xAC00u && cp <= 0xD7A3u && ((cp - 0xAC00u) % 28u != 0u); }

static void* catpp_utf8_graphemes(const char* s, unsigned long long n, unsigned long long* out_n) {
    CatppStrView* out = (CatppStrView*)malloc(sizeof(CatppStrView) * (size_t)(n + 1));
    unsigned long long i = 0, k = 0;
    if (out == NULL) { *out_n = 0; return NULL; }
    const unsigned char* u = (const unsigned char*)s;
    while (i < n) {
        unsigned long long start = i;
        unsigned long long adv = 1;
        unsigned int prev = catpp_utf8_decode_at(u, n, i, &adv);
        i += adv;
        int ri = catpp_gcb_ri(prev);
        while (i < n) {
            unsigned long long a2 = 1;
            unsigned int cp = catpp_utf8_decode_at(u, n, i, &a2);
            if (prev == 0x0Du && cp == 0x0Au) { prev = cp; i += a2; continue; }
            if (cp == 0x200Du) { prev = cp; i += a2; continue; }
            if (prev == 0x200Du && catpp_gcb_pict(cp)) { prev = cp; i += a2; continue; }
            if (catpp_gcb_control(cp)) { break; }
            if (catpp_gcb_extend(cp) || catpp_gcb_spacing(cp)) { prev = cp; i += a2; continue; }
            if (catpp_gcb_ri(cp)) { if (ri == 1) { prev = cp; ri = 0; i += a2; continue; } break; }
            if (catpp_gcb_hangul_l(prev) && (catpp_gcb_hangul_l(cp) || catpp_gcb_hangul_v(cp) || catpp_gcb_hangul_lv(cp) || catpp_gcb_hangul_lvt(cp))) { prev = cp; i += a2; continue; }
            if ((catpp_gcb_hangul_lv(prev) || catpp_gcb_hangul_v(prev)) && (catpp_gcb_hangul_v(cp) || catpp_gcb_hangul_t(cp))) { prev = cp; i += a2; continue; }
            if ((catpp_gcb_hangul_lvt(prev) || catpp_gcb_hangul_t(prev)) && catpp_gcb_hangul_t(cp)) { prev = cp; i += a2; continue; }
            break;
        };
        out[k].data = s + start;
        out[k].length = i - start;
        k++;
    }
    *out_n = k;
    return (void*)out;
}

#endif

#endif /* CATPP_CSUPPORT_STRINGS_H */
