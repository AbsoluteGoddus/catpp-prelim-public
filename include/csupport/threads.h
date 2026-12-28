/* Catpp v0 C support part: threads.h. Included by csupport.h and, in size mode, directly by generated C. */
#ifndef CATPP_CSUPPORT_THREADS_H
#define CATPP_CSUPPORT_THREADS_H

#include "core.h"

/* Number of usable CPUs for the default split-build job count. */
static int catpp_cpu_count(void) {
#ifdef _WIN32
    const char* v = getenv("NUMBER_OF_PROCESSORS");
    int n = (v != NULL) ? atoi(v) : 0;
    if (n < 1) { n = 1; }
    if (n > 64) { n = 64; }
    return n;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n < 1) { n = 1; }
    if (n > 64) { n = 64; }
    return (int)n;
#endif
}

/* Optional Windows process API declarations, kept local and limited to names
 * user programs do not declare themselves (Os.xpp declares GetStdHandle,
 * WaitForSingleObject and CloseHandle). The types match the Windows headers
 * so a program that includes windows.h later still compiles; startup and
 * process structures stay opaque byte buffers with the documented offsets. */
#ifdef _WIN32
struct _SECURITY_ATTRIBUTES;
struct _STARTUPINFOA;
struct _PROCESS_INFORMATION;
__declspec(dllimport) int __stdcall CreateProcessA(const char* app, char* cmd, struct _SECURITY_ATTRIBUTES* pa, struct _SECURITY_ATTRIBUTES* ta, int inherit, unsigned long flags, void* env, const char* dir, struct _STARTUPINFOA* si, struct _PROCESS_INFORMATION* pi);
__declspec(dllimport) unsigned long __stdcall WaitForMultipleObjects(unsigned long count, void* const* handles, int wait_all, unsigned long ms);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void* proc, unsigned long* code);
#endif

#endif
