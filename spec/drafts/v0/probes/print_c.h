#ifndef CATPP_PROBE_PRINT_C_H
#define CATPP_PROBE_PRINT_C_H
#include <stdarg.h>
#include <stdio.h>
void print(char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}
#endif
