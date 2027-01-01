/* Catpp v0 C support helpers.
 * Small static functions included by the generated C file (AetherC emits the
 * same helpers itself for user programs). Static, so one generated C file can
 * include this header through several X++ modules without clashes.
 *
 * The parts live in include/csupport/. Size mode includes only the parts a
 * program uses; normal mode includes all of them here.
 */
#ifndef CATPP_CSUPPORT_H
#define CATPP_CSUPPORT_H

#include "csupport/core.h"
#include "csupport/format.h"
#include "csupport/strings.h"
#include "csupport/fs.h"
#include "csupport/var.h"
#include "csupport/apex.h"
#include "csupport/compiler.h"

/* Direct declarations kept here so simple header scanners see every support entry point. */
static int catpp_view_offset(const char* p, uint64_t len, const char* base, uint64_t base_len, uint64_t* out_off);
static unsigned long long catpp_fnv64(const unsigned char* data, unsigned long long len);
static uint32_t catpp_sha256_rotr(uint32_t x, uint32_t n);
static void catpp_sha256_compress(uint32_t state[8], const unsigned char block[64]);
static void catpp_sha256_hex(const char* data, unsigned long long len, char* out65);
static const char* catpp_cc_level(int opt);
static const char* catpp_cc_size_compile(int opt);
static const char* catpp_cc_size_link(int opt);
static int catpp_cc_build(const char* cfile, const char* exe, int opt);
static int catpp_cc_compile(const char* cfile, const char* ofile, int opt);
static int catpp_cc_compile_batch(const char* list, int opt, int jobs);
static int catpp_cc_link(const char* exe, const char* objects, int opt, const char* flags);
static unsigned long long catpp_now_ms(void);
static int catpp_copy_file(const char* src, const char* dst);
static int catpp_link_valid(const char* stamp_path, const char* exe, const char* key);
static int catpp_link_record(const char* stamp_path, const char* exe, const char* key);
static int catpp_spawn(const char* exe, const char* args);
static void catpp_print(const char* fmt, ...);
static void print(const char* fmt, ...);
static unsigned char* catpp_alloc_zero(unsigned long long size, unsigned long long align);
static unsigned char* catpp_resize(unsigned char* old_ptr, unsigned long long old_size, unsigned long long new_size, unsigned long long align);
static void catpp_free(void* p);
static void catpp_out(const char* s);
static void catpp_out_n(const char* s, unsigned long long n);
static void catpp_err(const char* s);
static void catpp_err_n(const char* s, unsigned long long n);
static unsigned long long catpp_f64_bits(double v);
static double catpp_f64_from_bits(unsigned long long u);
static const char* catpp_getenv(const char* name);
static char* catpp_real_path(const char* path);
static char* catpp_read_file(const char* path, uint64_t* out_len);
static int catpp_write_file(const char* path, const char* data, unsigned long long len);
static int catpp_file_exists(const char* path);
static int catpp_mkdir(const char* dir);
static int catpp_file_stamp(const char* path, uint64_t* out_size, uint64_t* out_mtime);
static int catpp_mkdir_p(const char* dir);
static int catpp_make_junction(const char* link, const char* target);
static int catpp_remove_junction(const char* link);
static int catpp_rename_replace(const char* from, const char* to);
static int catpp_remove_file(const char* path);
static char* catpp_cache_path(const char* dir, const char* name);
static char* catpp_cache_read_file(const char* dir, const char* name, uint64_t* out_len);
static int catpp_cache_write_file(const char* dir, const char* name, const unsigned char* data, unsigned long long len);
static char* catpp_read_trimmed(const char* path);
static int catpp_read_expected_exit(const char* path, int def);
static char* catpp_list_kind(const char* dir, int want_dirs);
static char* catpp_list_dirs(const char* dir);
static char* catpp_list_files(const char* dir);
static char* catpp_list_next(char* list, int* pos);
static int catpp_getc_norm(FILE* f);
static int catpp_files_equal(const char* a, const char* b);
static int catpp_run_test(const char* exe, const char* xpp, const char* args, const char* in_path, const char* out_path, const char* err_path);
static char* catpp_str_concat3(const char* a, const char* b, const char* c);
static char* catpp_path_join(const char* a, const char* b);
static char* catpp_path_join_ext(const char* dir, const char* name, const char* ext);
static int catpp_str_is_hidden(const char* s);
static int catpp_cpu_count(void);
static unsigned long long catpp_var_new_box(int kind);
static CatppVarBox* catpp_var_box(unsigned long long id);
static unsigned long long catpp_var_from_int_t(long long x, int tc, const char* tn);
static unsigned long long catpp_var_from_uint_t(unsigned long long x, int tc, const char* tn);
static unsigned long long catpp_var_from_int(long long x);
static unsigned long long catpp_var_from_float_t(double x, int tc, const char* tn);
static unsigned long long catpp_var_from_float(double x);
static unsigned long long catpp_var_from_bool_t(int x, const char* tn);
static unsigned long long catpp_var_from_bool(int x);
static unsigned long long catpp_var_from_cstr_t(const char* x, int tc, const char* tn);
static unsigned long long catpp_var_from_str(const char* x);
static unsigned long long catpp_var_from_view_t(const char* x, size_t n, const char* tn);
static unsigned long long catpp_var_new_table(void);
static unsigned long long catpp_var_from_obj(const void* p, size_t sz, const char* tag, const char* disp);
static void* catpp_var_obj(unsigned long long id, size_t* sz);
static void* catpp_var_obj_match(unsigned long long id, size_t need, const char* tag);
static void* catpp_var_unwrap_obj(unsigned long long id, size_t need, const char* tag);
static unsigned long long catpp_var_copy_id(unsigned long long id);
static unsigned long long catpp_var_get(unsigned long long tid, const char* key);
static void catpp_var_set(unsigned long long tid, const char* key, unsigned long long child);
static const char* catpp_var_tname_fallback(int kind, int tc);
static const char* catpp_var_type_name(unsigned long long id);
static int catpp_var_range_ok(int tcode, long long x, long long* out);
static int catpp_var_tcode_unsigned(int tc);
static int catpp_var_as_i64(unsigned long long id, int tcode, long long* out);
static long long catpp_var_unwrap_i64(unsigned long long id, int tcode);
static int catpp_var_as_f64(unsigned long long id, int tcode, double* out);
static double catpp_var_unwrap_f64(unsigned long long id, int tcode);
static int catpp_var_as_bool(unsigned long long id, int* out);
static int catpp_var_unwrap_bool(unsigned long long id);
static const char* catpp_var_as_str(unsigned long long id, int* ok);
static const char* catpp_var_unwrap_str(unsigned long long id);
static char* catpp_var_str_data(unsigned long long id);
static size_t catpp_var_str_len(unsigned long long id);
static int catpp_var_kind(unsigned long long id);
static void catpp_var_tb_reserve(CatppVarTextBuf* b, size_t add);
static void catpp_var_tb_add(CatppVarTextBuf* b, const char* s, size_t n);
static void catpp_var_tb_cstr(CatppVarTextBuf* b, const char* s);
static void catpp_var_text_rec(unsigned long long id, CatppVarTextBuf* out, int depth);
static char* catpp_var_text(unsigned long long id, size_t* out_len);
static int catpp_var_eq_rec(unsigned long long a, unsigned long long b, int depth);
static int catpp_var_eq(unsigned long long a, unsigned long long b);

static char* catpp_shell_quote(const char* s);
static char* catpp_make_temp_dir(const char* tag);
static int catpp_run_capture(const char* cwd, const char* command, const char* out_path, const char* err_path);
static int catpp_run_shell(const char* cwd, const char* command);
static int catpp_remove_tree(const char* path);
static int catpp_move_dir(const char* from, const char* to);
static int catpp_proj_new(const char* name, int no_git);
static int catpp_proj_init(int no_git);
static int catpp_proj_add(const char* url, const char* version, int local);
static int catpp_proj_task(const char* task);
static char* catpp_proj_root(void);
static char* catpp_proj_resolve_entry(void);
static int catpp_read_line(char* buf, int cap);
static int catpp_stdout_is_tty(void);
static void catpp_clear_screen(void);

#endif
