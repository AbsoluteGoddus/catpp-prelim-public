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

#endif
