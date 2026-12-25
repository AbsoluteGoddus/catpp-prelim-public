#ifndef EXTERN_C_HELPER_H
#define EXTERN_C_HELPER_H

#include <stdint.h>

int32_t add2(int32_t x);
int32_t call_add2(int32_t x) { return add2(x) * 2; }

#endif
