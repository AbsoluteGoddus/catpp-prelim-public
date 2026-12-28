#ifndef CATPP_ANALYSIS_SUPPORT_H
#define CATPP_ANALYSIS_SUPPORT_H

#include <stdint.h>

int analysis_binary_stdio(void);
long long analysis_read_stdin_line(char* buf, uint64_t cap);
int analysis_write_stdout(const char* buf, uint64_t len);
long long analysis_now_us(void);
char** analysis_scan_xpp(const char* root, uint64_t* count);
void analysis_free_scan(char** items, uint64_t count);
int analysis_path_exists(const char* path);
int analysis_make_dir(const char* path);

#endif
