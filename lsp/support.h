#ifndef CATPP_LSP_SUPPORT_H
#define CATPP_LSP_SUPPORT_H
#include <stdint.h>

int lsp_binary_stdio(void);
long long lsp_read_stdin(char* buf, uint64_t max);
int lsp_write_stdout(const char* buf, uint64_t len);
char** lsp_scan_xpp(const char* root, uint64_t* count);
void lsp_free_scan(char** items, uint64_t count);

#endif
