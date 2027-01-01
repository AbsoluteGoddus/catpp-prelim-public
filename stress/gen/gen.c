// Deterministic X++ stress-program generator.
// Usage: gen <seed> [outdir]
// Prints one valid X++ program to stdout. If outdir is given, companions are
// written into it. No dependencies beyond libc.
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static uint64_t state;
static uint32_t rnd(uint32_t n) {
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    uint64_t x = state * 2685821657736338717ULL;
    return (uint32_t)((x >> 32) % n);
}

static uint32_t val(void) { return 1 + rnd(900); }

enum {
    F_ARITH = 0,
    F_ARRAY,
    F_STRING,
    F_STRUCT,
    F_TEMPLATE,
    F_COMPTIME,
    F_EMIT,
    F_TRAIT,
    F_CONTRACT,
    F_VAR,
    F_APEX,
    F_THREAD,
    F_SANDBOX,
    F_CLASS,
    F_OPERATOR,
    F_LAMBDA,
    F_EXTENSION,
    F_TRAIT_METHOD,
    F_MULTIFILE,
    F_APEX_TOK,
    F_APEX_AST,
    F_CONTRACT_CALL,
    F_SANDBOX_ENV,
    F_HTML,
    F_VAR_TABLE,
    F_COUNT
};

static const char *feat_name[F_COUNT] = {
    "arith", "array", "string", "struct", "template", "comptime",
    "emit", "trait", "contract", "var", "apex", "thread", "sandbox",
    "class", "operator", "lambda", "extension", "trait_method",
    "multifile", "apex_tok", "apex_ast", "contract_call", "sandbox_env",
    "html", "var_table"
};

static void emit_helpers(FILE *f, uint64_t seed, int *chosen, int n,
                         int has_multi, int has_thread, int has_sandbox,
                         int has_template, int u1, int u2, int u3, int k1) {
    unsigned long long s = (unsigned long long)seed;
    fprintf(f, "module genaux%llu {\n", s);
    fprintf(f, "    @static_root: true;\n");
    fprintf(f, "    extern(\"C\") { i32 printf(c8* fmt, ...); };\n");
    if (has_multi) fprintf(f, "    pub u32 gen_aux_add_%llu(u32 a, u32 b) { return a + b; };\n", s);
    fprintf(f, "    i32 gen_assert(bool cond, c8* label) {\n");
    fprintf(f, "    if cond { printf(\"%%s\\n\", label); return 0; };\n");
    fprintf(f, "    printf(\"GEN_FAIL\\n\");\n");
    fprintf(f, "    return 1;\n");
    fprintf(f, "};\n");

    for (int i = 0; i < n; i++) {
        int fl = chosen[i];
        if (fl == F_STRUCT) {
            if ((seed & 1ULL) == 0) {
                fprintf(f, "struct GenS3 {\n    public:\n    u32 a;\n    u32 b;\n");
                fprintf(f, "    u32 sum() { return this->a + this->b; };\n};\n");
            } else {
                fprintf(f, "class GenC3 {\n    public:\n    u32 v;\n");
                fprintf(f, "    GenC3(u32 x) { this->v = x; };\n");
                fprintf(f, "    u32 twice() { return this->v + this->v; };\n};\n");
            }
        } else if (fl == F_TEMPLATE) {
            fprintf(f, "struct GenBox4<T: type> {\n    public:\n    T v;\n");
            fprintf(f, "    T get() { return this->v; };\n};\n");
            fprintf(f, "T gen_id4<T: type>(T x) { return x; };\n");
        } else if (fl == F_COMPTIME) {
            fprintf(f, "comptime(2) u32 CT_A5 = %du32;\n", u1);
            fprintf(f, "comptime(1) u32 CT_B5 = CT_A5 + %du32;\n", u2);
        } else if (fl == F_EMIT) {
            fprintf(f, "comptime let gen_emit6<T: type>(T value) {\n");
            fprintf(f, "    emit { T emit_var6 = value; };\n};\n");
        } else if (fl == F_TRAIT) {
            fprintf(f, "comptime trait gen_tr7() {\n");
            fprintf(f, "    emit { t7 = t7 + %du32; };\n};\n", u1);
        } else if (fl == F_CONTRACT) {
            fprintf(f, "u32 gen_contract8(u32 x) {\n");
            fprintf(f, "    \xc2\xa7" "1: {\n");
            fprintf(f, "        start: { x == x; };\n");
            fprintf(f, "        end: { #res == #res; };\n");
            fprintf(f, "    };\n");
            fprintf(f, "    return x + %du32;\n};\n", (uint32_t)k1);
        } else if (fl == F_THREAD) {
            fprintf(f, "i32 gen_th11(i32 x) { return x + %di32; };\n", k1);
        } else if (fl == F_CLASS) {
            fprintf(f, "class GenClass13 {\n");
            fprintf(f, "    private:\n    u32 hidden;\n    public:\n    u32 base;\n");
            fprintf(f, "    GenClass13(u32 x) { this->base = x; this->hidden = %du32; };\n", u2);
            fprintf(f, "    u32 add_hidden(u32 d) { this->base = this->base + d; return this->base + this->hidden; };\n");
            fprintf(f, "    u32 get_base() { return this->base; };\n};\n");
        } else if (fl == F_OPERATOR) {
            fprintf(f, "struct GenOp14 {\n    i32 real;\n    i32 cache;\n");
            fprintf(f, "    GenOp14 operator+(const GenOp14& o) { return GenOp14 { .real = this->real + o.real, .cache = this->cache + o.cache }; };\n");
            fprintf(f, "    bool operator==(const GenOp14& o) { return this->real == o.real && this->cache == o.cache; };\n");
            fprintf(f, "    i32& operator.(c8* name) {\n");
            fprintf(f, "        if name[0] == c8('r') { return this->real; };\n");
            fprintf(f, "        return this->cache;\n    };\n};\n");
        } else if (fl == F_EXTENSION) {
            fprintf(f, "struct GenExt16 { i32 n; i32 get16() { return this->n; }; };\n");
            fprintf(f, "extension GenExtOps16 {\n");
            fprintf(f, "    require: { i32 get16(); };\n");
            fprintf(f, "    provide: { i32 twice16() { using this; return get16() + get16(); }; };\n");
            fprintf(f, "    define: { i32 zero16() { return 0; }; };\n");
            fprintf(f, "};\n");
            fprintf(f, "extend GenExt16 by GenExtOps16;\n");
        } else if (fl == F_TRAIT_METHOD) {
            fprintf(f, "comptime trait gen_tm17() {\n");
            fprintf(f, "    emit { u32 twice17() { return this->v + this->v; }; };\n};\n");
            fprintf(f, "gen_tm17 class GenTM17 {\n    public:\n    u32 v;\n};\n");
        } else if (fl == F_APEX_TOK) {
            fprintf(f, "comptime u32 gen_at19() {\n");
            fprintf(f, "    ApexMatch m = match_tokens(\"{7 => <!id:ident> '=' <!n:u32> ';';}\", 7, host_lex(\"genx = %d;\"));\n", u1);
            fprintf(f, "    if m.code != 0 || !m.found || !m.finished || m.path != 7 { return 1; };\n");
            fprintf(f, "    ApexSlot sl = apex_slot(m, \"n\");\n");
            fprintf(f, "    if !sl.present || sl.value != %du32 || sl.raw != \"%d\" { return 2; };\n", (uint32_t)u1, u1);
            fprintf(f, "    ApexSlot id = apex_slot(m, \"id\");\n");
            fprintf(f, "    if !id.present || id.raw != \"genx\" { return 3; };\n");
            fprintf(f, "    return 0;\n};\n");
            fprintf(f, "comptime u32 AT19 = gen_at19();\n");
        } else if (fl == F_APEX_AST) {
            fprintf(f, "comptime u32 gen_aa20() {\n");
            fprintf(f, "    ApexMatch m = match_ast(\"{7 => <!b:binary> <!l:ident> <!r:u32>;}\", 7, host_parse(\"genx * %d\"));\n", u2);
            fprintf(f, "    if m.code != 0 || !m.found || !m.finished || m.path != 7 { return 1; };\n");
            fprintf(f, "    ApexSlot b = apex_slot(m, \"b\");\n");
            fprintf(f, "    ApexSlot l = apex_slot(m, \"l\");\n");
            fprintf(f, "    ApexSlot r = apex_slot(m, \"r\");\n");
            fprintf(f, "    if !b.present || b.raw != \"*\" || b.node == 0 { return 2; };\n");
            fprintf(f, "    if !l.present || l.raw != \"genx\" || l.node == 0 { return 3; };\n");
            fprintf(f, "    if !r.present || r.raw != \"%d\" || r.value != %du32 { return 4; };\n", u2, (uint32_t)u2);
            fprintf(f, "    if m.start != 0 || m.end != 3 { return 5; };\n");
            fprintf(f, "    return 0;\n};\n");
            fprintf(f, "comptime u32 AA20 = gen_aa20();\n");
        } else if (fl == F_CONTRACT_CALL) {
            fprintf(f, "u32 gen_cc21_inner(u32 x) {\n");
            fprintf(f, "    \xc2\xa7" "1: {\n");
            fprintf(f, "        start: { x == x; };\n");
            fprintf(f, "        end: { #res == #res; };\n");
            fprintf(f, "    };\n");
            fprintf(f, "    return x + %du32;\n};\n", (uint32_t)k1);
            fprintf(f, "u32 gen_cc21_outer(u32 x) {\n");
            fprintf(f, "    \xc2\xa7" "1: {\n");
            fprintf(f, "        start: { x == x; };\n");
            fprintf(f, "        end: { #res == #res; };\n");
            fprintf(f, "    };\n");
            fprintf(f, "    return gen_cc21_inner(x) + %du32;\n};\n", (uint32_t)k1);
        }
    }
    if (has_thread) {
        fprintf(f, "i32 gen_thread_entry_%llu(i32 x) { return x + %di32; };\n", s, k1);
        fprintf(f, "i32 gen_thread_add_%llu(i32 x) {\n", s);
        fprintf(f, "    let t = libAether::async::thread_create<i32, i32>(&gen_thread_entry_%llu, x);\n", s);
        fprintf(f, "    t.launch();\n    return t.wait();\n};\n");
    }
    if (has_sandbox) {
        fprintf(f, "u32 gen_pointer_read_%llu(u32 v) {\n", s);
        fprintf(f, "    u32 sv = v;\n");
        fprintf(f, "    libAether::Sandbox::Pointer<u32> p = libAether::Sandbox::Pointer<u32> { .value = &sv };\n");
        fprintf(f, "    return *p.value;\n};\n");
    }
    if (has_template) {
        fprintf(f, "u32 gen_box_get_%llu(u32 v) {\n", s);
        fprintf(f, "    GenBox4<u32> bx = GenBox4<u32> { .v = v };\n");
        fprintf(f, "    return gen_id4<u32>(bx.get());\n};\n");
    }
    if (has_multi) {
        fprintf(f, "u32 gen_multi_add_%llu(u32 a, u32 b) { return genaux%llu::gen_aux_add_%llu(a, b); };\n", s, s, s);
    }

    int start2 = 1 + (int)rnd(3);
    int stop2 = start2 + 1 + (int)rnd(4);
    if (stop2 > 7) stop2 = 7;
    const char *str2 = "abcdefgh";

    fprintf(f, "bool gen_check() {\n    bool ok = true;\n");
    for (int i = 0; i < n; i++) {
        int fl = chosen[i];
        switch (fl) {
            case F_ARITH:
                fprintf(f, "    u32 a0 = %du32;\n", u1);
                fprintf(f, "    i64 b0 = i64(a0) + %di64;\n", u2);
                fprintf(f, "    ok = ok && (b0 == %di64);\n", u1 + u2);
                break;
            case F_ARRAY:
                fprintf(f, "    let ar1 = [u32(%d), u32(%d), u32(%d)];\n", u1, u2, u3);
                fprintf(f, "    ok = ok && (ar1.length == 3usize);\n");
                fprintf(f, "    u32 ai1 = 1;\n");
                fprintf(f, "    if ai1 < ar1.length { ok = ok && (ar1[ai1] == %du32); } else { ok = false; };\n", u2);
                break;
            case F_STRING:
                fprintf(f, "    libAether::TL::String::View sv2 = libAether::v0::str::from_cstr(\"abcdefgh\");\n");
                fprintf(f, "    libAether::TL::String::View sl2 = libAether::v0::str::slice(sv2, %dusize, %dusize);\n", start2, stop2);
                fprintf(f, "    ok = ok && (sl2.length == %dusize);\n", stop2 - start2);
                fprintf(f, "    if sl2.length > 0usize { ok = ok && (sl2.data[0] == '%c'); };\n", str2[start2]);
                break;
            case F_STRUCT:
                if ((seed & 1ULL) == 0) {
                    fprintf(f, "    GenS3 s3 = GenS3 { .a = %du32, .b = %du32 };\n", u1, u2);
                    fprintf(f, "    ok = ok && (s3.sum() == %du32);\n", u1 + u2);
                } else {
                    fprintf(f, "    GenC3 c3 = GenC3(%du32);\n", u1);
                    fprintf(f, "    ok = ok && (c3.twice() == %du32);\n", u1 * 2);
                }
                break;
            case F_TEMPLATE:
                fprintf(f, "    ok = ok && (gen_box_get_%llu(%du32) == %du32);\n", s, u1, u1);
                break;
            case F_COMPTIME:
                fprintf(f, "    ok = ok && (CT_B5 == %du32);\n", u1 + u2);
                break;
            case F_EMIT:
                fprintf(f, "    gen_emit6<u32>(%du32);\n", u1);
                fprintf(f, "    ok = ok && (emit_var6 == %du32);\n", u1);
                break;
            case F_TRAIT:
                fprintf(f, "    u32 t7 = 1u32;\n");
                fprintf(f, "    gen_tr7 { t7 = t7 + 2u32; };\n");
                fprintf(f, "    ok = ok && (t7 == %du32);\n", u1 + 3);
                break;
            case F_CONTRACT:
                fprintf(f, "    ok = ok && (gen_contract8(%du32) == %du32);\n", u1, u1 + k1);
                break;
            case F_VAR:
                fprintf(f, "    libAether::TL::Var v9 = %du32;\n", u1);
                fprintf(f, "    let rv9 = v9.as<u32>();\n");
                fprintf(f, "    bool vok9 = false;\n");
                fprintf(f, "    switch (rv9) {\n");
                fprintf(f, "        libAether::v0::alloc::Result<u32, libAether::TL::VarError>::Success: { vok9 = (rv9.val == %du32); };\n", u1);
                fprintf(f, "        libAether::v0::alloc::Result<u32, libAether::TL::VarError>::Error: { vok9 = false; };\n");
                fprintf(f, "    };\n");
                fprintf(f, "    ok = ok && vok9;\n");
                break;
            case F_APEX:
                fprintf(f, "    libAether::v0::apex::ApexValue av10 = libAether::v0::apex::val_int(%di32, 0, 1);\n", u1);
                fprintf(f, "    ok = ok && libAether::v0::apex::val_is_int(av10) && (libAether::v0::apex::val_as_int(av10) == %di32);\n", u1);
                break;
            case F_THREAD:
                fprintf(f, "    ok = ok && (gen_thread_add_%llu(%di32) == %di32);\n", s, u1, u1 + k1);
                break;
            case F_SANDBOX:
                fprintf(f, "    ok = ok && (gen_pointer_read_%llu(%du32) == %du32);\n", s, u1, u1);
                break;
            case F_CLASS:
                fprintf(f, "    GenClass13 cl13 = GenClass13(%du32);\n", u1);
                fprintf(f, "    ok = ok && (cl13.get_base() == %du32);\n", u1);
                fprintf(f, "    ok = ok && (cl13.add_hidden(%du32) == %du32);\n", u3, u1 + u3 + u2);
                fprintf(f, "    ok = ok && (cl13.get_base() == %du32);\n", u1 + u3);
                break;
            case F_OPERATOR:
                fprintf(f, "    GenOp14 oa14 = GenOp14 { .real = %di32, .cache = %di32 };\n", u1, u2);
                fprintf(f, "    GenOp14 ob14 = GenOp14 { .real = %di32, .cache = %di32 };\n", u2, u3);
                fprintf(f, "    GenOp14 oc14 = oa14 + ob14;\n");
                fprintf(f, "    ok = ok && (oc14 == GenOp14 { .real = %di32, .cache = %di32 });\n", u1 + u2, u2 + u3);
                fprintf(f, "    oa14.dyn = %di32;\n", u3);
                fprintf(f, "    ok = ok && (oa14.real == %di32) && (oa14.zzz == %di32);\n", u1, u3);
                break;
            case F_LAMBDA:
                fprintf(f, "    i32 lk15 = %di32;\n", u1);
                fprintf(f, "    let ladd15 = [lk15](i32 x) => { return x + lk15; };\n");
                fprintf(f, "    ok = ok && (ladd15(%di32) == %di32);\n", u2, u1 + u2);
                fprintf(f, "    i32 ln15 = 0;\n");
                fprintf(f, "    let lbump15 = [&ln15](i32 d) => { ln15 = ln15 + d; return ln15; };\n");
                fprintf(f, "    ok = ok && (lbump15(%di32) == %di32) && (ln15 == %di32);\n", u3, u3, u3);
                break;
            case F_EXTENSION:
                fprintf(f, "    GenExt16 eg16 = GenExt16 { .n = %di32 };\n", u1);
                fprintf(f, "    ok = ok && (eg16.twice16() == %di32) && (eg16.zero16() == 0);\n", 2 * u1);
                break;
            case F_TRAIT_METHOD:
                fprintf(f, "    GenTM17 tm17 = GenTM17 { .v = %du32 };\n", u1);
                fprintf(f, "    ok = ok && (tm17.twice17() == %du32);\n", 2 * u1);
                break;
            case F_MULTIFILE:
                fprintf(f, "    ok = ok && (gen_multi_add_%llu(%du32, %du32) == %du32);\n", s, u1, u2, u1 + u2);
                break;
            case F_APEX_TOK:
                fprintf(f, "    ok = ok && (AT19 == 0u32);\n");
                break;
            case F_APEX_AST:
                fprintf(f, "    ok = ok && (AA20 == 0u32);\n");
                break;
            case F_CONTRACT_CALL:
                fprintf(f, "    ok = ok && (gen_cc21_outer(%du32) == %du32);\n", u1, u1 + 2 * k1);
                break;
            case F_SANDBOX_ENV:
                fprintf(f, "    bool saw22 = libAether::v0::io::write_file(\"./build/.gen/case_%llu/sandbox_allowed.txt\", \"allowed\", 7usize);\n", s);
                fprintf(f, "    ok = ok && saw22;\n");
                break;
            case F_HTML:
                fprintf(f, "    libAether::HTML::Builder hb23;\n");
                fprintf(f, "    ok = ok && hb23.text(\"a < b & c\");\n");
                fprintf(f, "    ok = ok && hb23.open(\"div\");\n");
                fprintf(f, "    ok = ok && hb23.text(\"x\");\n");
                fprintf(f, "    ok = ok && hb23.close(\"div\");\n");
                fprintf(f, "    libAether::TL::String hp23 = hb23.build();\n");
                fprintf(f, "    ok = ok && hp23.equals_cstr(\"a &lt; b &amp; c<div>x</div>\");\n");
                fprintf(f, "    hp23.destroy();\n");
                fprintf(f, "    hb23.destroy();\n");
                break;
            case F_VAR_TABLE:
                fprintf(f, "    libAether::TL::Var vt24 = libAether::TL::Var::table();\n");
                fprintf(f, "    vt24.answer = %du32;\n", u1);
                fprintf(f, "    vt24.note = %du32;\n", u2);
                fprintf(f, "    libAether::TL::Var va24 = vt24.answer;\n");
                fprintf(f, "    libAether::TL::Var vb24 = vt24.note;\n");
                fprintf(f, "    let ra24 = va24.as<u32>();\n");
                fprintf(f, "    let rb24 = vb24.as<u32>();\n");
                fprintf(f, "    bool vtok24 = false;\n");
                fprintf(f, "    switch (ra24) {\n");
                fprintf(f, "        libAether::v0::alloc::Result<u32, libAether::TL::VarError>::Success: { vtok24 = (ra24.val == %du32); };\n", u1);
                fprintf(f, "        libAether::v0::alloc::Result<u32, libAether::TL::VarError>::Error: { vtok24 = false; };\n");
                fprintf(f, "    };\n");
                fprintf(f, "    switch (rb24) {\n");
                fprintf(f, "        libAether::v0::alloc::Result<u32, libAether::TL::VarError>::Success: { vtok24 = vtok24 && (rb24.val == %du32); };\n", u2);
                fprintf(f, "        libAether::v0::alloc::Result<u32, libAether::TL::VarError>::Error: { vtok24 = false; };\n");
                fprintf(f, "    };\n");
                fprintf(f, "    ok = ok && vtok24;\n");
                break;
        }
    }
    fprintf(f, "    return ok;\n};\n");
    fprintf(f, "    pub i32 run() { return gen_assert(gen_check(), \"GEN_OK_%llu\"); };\n", s);
    fprintf(f, "};\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: gen <seed> [outdir]\n");
        return 2;
    }
    uint64_t seed = strtoull(argv[1], NULL, 10);
    const char *outdir = argc >= 3 ? argv[2] : NULL;
    state = seed * 0x9E3779B97F4A7C15ULL + 0xD1B54A32D192ED03ULL;
    if (state == 0) state = 1;
    for (int i = 0; i < 8; i++) (void)rnd(2);

    int chosen[F_COUNT];
    int n = 0;
    int want = 4 + (int)rnd(4); // 4..7 features
    int order[F_COUNT];
    for (int i = 0; i < F_COUNT; i++) order[i] = i;
    for (int i = F_COUNT - 1; i > 0; i--) {
        int j = (int)rnd((uint32_t)(i + 1));
        int t = order[i]; order[i] = order[j]; order[j] = t;
    }
    for (int i = 0; i < want; i++) chosen[n++] = order[i];

    int has_str = 0, has_var = 0, has_apex = 0, has_thread = 0;
    int has_sandbox = 0, has_sbx_env = 0, has_html = 0, has_vt = 0;
    int has_multi = 0, has_template = 0;
    for (int i = 0; i < n; i++) {
        switch (chosen[i]) {
            case F_STRING: has_str = 1; break;
            case F_VAR: has_var = 1; break;
            case F_APEX: has_apex = 1; break;
            case F_THREAD: has_thread = 1; break;
            case F_SANDBOX: has_sandbox = 1; break;
            case F_SANDBOX_ENV: has_sbx_env = 1; break;
            case F_HTML: has_html = 1; break;
            case F_VAR_TABLE: has_vt = 1; has_var = 1; break;
            case F_MULTIFILE: has_multi = 1; break;
            case F_TEMPLATE: has_template = 1; break;
        }
    }

    int u1 = val(), u2 = val(), u3 = val();
    int k1 = 1 + (int)rnd(40);

    if (outdir) {
        char path[1024];
        if (has_multi || has_thread || has_sandbox || has_template || 1) {
            snprintf(path, sizeof(path), "%s/gen_aux_%llu.xpp", outdir, (unsigned long long)seed);
            FILE *af = fopen(path, "w");
            if (!af) {
                fprintf(stderr, "gen: cannot write %s\n", path);
                return 3;
            }
            emit_helpers(af, seed, chosen, n, has_multi, has_thread, has_sandbox, has_template, u1, u2, u3, k1);
            fclose(af);
        }
    }
    if (has_sbx_env && outdir) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/sandbox_%llu.conf", outdir, (unsigned long long)seed);
        FILE *cf = fopen(path, "w");
        if (!cf) {
            fprintf(stderr, "gen: cannot write %s\n", path);
            return 3;
        }
        fprintf(cf, "extern true\n");
        fprintf(cf, "allow AllowDirectory<\"./include/\", _>\n");
        fprintf(cf, "allow AllowDirectory<\"./build/.gen/case_%llu/\", _>\n", (unsigned long long)seed);
        fprintf(cf, "allow libAether::v0::io::write_file\n");
        fclose(cf);
        snprintf(path, sizeof(path), "%s/blocked_%llu.xpp", outdir, (unsigned long long)seed);
        FILE *bf = fopen(path, "w");
        if (!bf) {
            fprintf(stderr, "gen: cannot write %s\n", path);
            return 3;
        }
        fprintf(bf, "// generated blocked-write probe seed=%llu\n", (unsigned long long)seed);
        fprintf(bf, "@static_include: [\"../../../libs/libAether/0.4.0/v0.xpp\"];\n");
        fprintf(bf, "i32 main() {\n");
        fprintf(bf, "    bool ok = libAether::v0::io::write_file(\"./build/.gen/blocked_%llu/bad.txt\", \"blocked\", 7usize);\n", (unsigned long long)seed);
        fprintf(bf, "    if ok { return 2; };\n    return 0;\n};\n");
        fclose(bf);
        snprintf(path, sizeof(path), "%s/allowed_%llu.xpp", outdir, (unsigned long long)seed);
        FILE *wf = fopen(path, "w");
        if (!wf) {
            fprintf(stderr, "gen: cannot write %s\n", path);
            return 3;
        }
        fprintf(wf, "// generated allowed-write probe seed=%llu\n", (unsigned long long)seed);
        fprintf(wf, "@static_include: [\"../../../libs/libAether/0.4.0/v0.xpp\"];\n");
        fprintf(wf, "@c_include: [\"stdio.h\"];\n");
        fprintf(wf, "extern(\"C\") { i32 printf(c8* fmt, ...); };\n");
        fprintf(wf, "i32 main() {\n");
        fprintf(wf, "    bool ok = libAether::v0::io::write_file(\"./build/.gen/case_%llu/sandbox_allowed.txt\", \"allowed\", 7usize);\n", (unsigned long long)seed);
        fprintf(wf, "    if !ok { return 1; };\n");
        fprintf(wf, "    printf(\"GEN_OK_%llu\\n\");\n    return 0;\n};\n", (unsigned long long)seed);
        fclose(wf);
    }

    printf("// generated by stress/gen/gen.c seed=%llu features=", (unsigned long long)seed);
    for (int i = 0; i < n; i++) printf("%s%s", i ? "," : "", feat_name[chosen[i]]);
    printf("\n");
    printf("@c_include: [\"stdio.h\"%s];\n", has_str && !has_sbx_env ? ", \"string.h\"" : "");
    if (has_sbx_env) {
        printf("@static_include: [\"../../../libs/libAether/0.4.0/v0.xpp\"];\n");
    } else {
        if (has_str || has_apex) printf("@static_include: [\"../../../libs/libAether/0.4.0/v0/str.xpp\"];\n");
        if (has_var) printf("@static_include: [\"../../../libs/libAether/0.4.0/TL/Var.xpp\"];\n");
        if (has_apex) printf("@static_include: [\"../../../libs/libAether/0.4.0/apex/core.xpp\"];\n");
        if (has_sandbox) printf("@static_include: [\"../../../libs/libAether/0.4.0/Sandbox/Pointer.xpp\"];\n");
    }
    if (has_thread) printf("@static_include: [\"../../../libs/libAether/0.4.0/async/Thread.xpp\"];\n");
    if (has_html) printf("@static_include: [\"../../../libs/libAether/0.4.0/HTML.xpp\"];\n");
    if (outdir) {
        printf("@static_include: [\"gen_aux_%llu.xpp\"];\n", (unsigned long long)seed);
        printf("extern(\"C\") { i32 printf(c8* fmt, ...); };\n");
    } else {
        emit_helpers(stdout, seed, chosen, n, has_multi, has_thread, has_sandbox, has_template, u1, u2, u3, k1);
    }
    printf("\ni32 main() {\n");
    printf("    return genaux%llu::run();\n", (unsigned long long)seed);
    printf("};\n");
    return 0;
}
