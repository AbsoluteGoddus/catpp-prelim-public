/* Small platform shims for libAether::async. Thread.xpp, Os.xpp and the
 * atomic/mutex helpers call these wrappers. The wrappers hide the Windows
 * header types (DWORD, HANDLE, SRWLOCK, ...) so Net.xpp and Thread.xpp can be
 * included in one generated C file without conflicting prototypes. */
#ifndef CATPP_ASYNC_OS_H
#define CATPP_ASYNC_OS_H

#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>

static void* catpp_os_create_thread(void* attrs, size_t stack, uint32_t (*start)(void*), void* param, uint32_t flags, uint32_t* tid) {
    DWORD out_tid = 0;
    HANDLE h = CreateThread((LPSECURITY_ATTRIBUTES)attrs, (SIZE_T)stack, (LPTHREAD_START_ROUTINE)start, (LPVOID)param, (DWORD)flags, &out_tid);
    if (tid != NULL) {
        *tid = (uint32_t)out_tid;
    }
    return (void*)h;
}

static uint32_t catpp_os_wait_single(void* handle, uint32_t ms) {
    return (uint32_t)WaitForSingleObject((HANDLE)handle, (DWORD)ms);
}

static int32_t catpp_os_close_handle(void* handle) {
    return (int32_t)CloseHandle((HANDLE)handle);
}

static uint32_t catpp_os_current_thread_id(void) {
    return (uint32_t)GetCurrentThreadId();
}

static void catpp_os_exit_thread(uint32_t code) {
    ExitThread((DWORD)code);
}

static void catpp_os_sleep(uint32_t ms) {
    Sleep((DWORD)ms);
}

static uint32_t catpp_os_switch_to_thread(void) {
    return (uint32_t)SwitchToThread();
}

static void catpp_os_srw_init(void* lock) {
    InitializeSRWLock((PSRWLOCK)lock);
}

static void catpp_os_srw_lock(void* lock) {
    AcquireSRWLockExclusive((PSRWLOCK)lock);
}

static void catpp_os_srw_unlock(void* lock) {
    ReleaseSRWLockExclusive((PSRWLOCK)lock);
}

static void catpp_os_cv_init(void* cond) {
    InitializeConditionVariable((PCONDITION_VARIABLE)cond);
}

static uint32_t catpp_os_cv_wait(void* cond, void* lock, uint32_t ms, uint32_t flags) {
    return (uint32_t)SleepConditionVariableSRW((PCONDITION_VARIABLE)cond, (PSRWLOCK)lock, (DWORD)ms, (ULONG)flags);
}

static void catpp_os_cv_wake_all(void* cond) {
    WakeAllConditionVariable((PCONDITION_VARIABLE)cond);
}

static int32_t catpp_os_interlocked_cmp_xchg(int32_t* target, int32_t value, int32_t compare) {
    return (int32_t)_InterlockedCompareExchange((volatile LONG*)target, (LONG)value, (LONG)compare);
}

static int32_t catpp_os_interlocked_xchg(int32_t* target, int32_t value) {
    return (int32_t)_InterlockedExchange((volatile LONG*)target, (LONG)value);
}

static int32_t catpp_os_interlocked_add(int32_t* target, int32_t value) {
    return (int32_t)_InterlockedExchangeAdd((volatile LONG*)target, (LONG)value);
}

static int64_t catpp_os_interlocked_cmp_xchg64(int64_t* target, int64_t value, int64_t compare) {
    return (int64_t)_InterlockedCompareExchange64((volatile LONG64*)target, (LONG64)value, (LONG64)compare);
}

static int64_t catpp_os_interlocked_xchg64(int64_t* target, int64_t value) {
    return (int64_t)_InterlockedExchange64((volatile LONG64*)target, (LONG64)value);
}

static int64_t catpp_os_interlocked_add64(int64_t* target, int64_t value) {
    return (int64_t)_InterlockedExchangeAdd64((volatile LONG64*)target, (LONG64)value);
}

static void* catpp_os_get_std_handle(int32_t which) {
    return (void*)GetStdHandle((DWORD)which);
}

static uint32_t catpp_os_write_file(void* handle, void* data, uint32_t count, uint32_t* written, void* overlapped) {
    DWORD out_written = 0;
    BOOL ok = WriteFile((HANDLE)handle, (LPCVOID)data, (DWORD)count, &out_written, (LPOVERLAPPED)overlapped);
    if (written != NULL) {
        *written = (uint32_t)out_written;
    }
    return ok ? 1u : 0u;
}

static uint32_t catpp_os_tls_alloc(void) {
    return (uint32_t)TlsAlloc();
}

static void* catpp_os_tls_get_value(uint32_t slot) {
    return (void*)TlsGetValue((DWORD)slot);
}

static uint32_t catpp_os_tls_set_value(uint32_t slot, void* value) {
    return (uint32_t)TlsSetValue((DWORD)slot, (LPVOID)value);
}

#else

static void* catpp_os_create_thread(void* attrs, size_t stack, uint32_t (*start)(void*), void* param, uint32_t flags, uint32_t* tid) {
    (void)attrs; (void)stack; (void)start; (void)param; (void)flags;
    if (tid != NULL) { *tid = 0; }
    return NULL;
}
static uint32_t catpp_os_wait_single(void* handle, uint32_t ms) { (void)handle; (void)ms; return 0; }
static int32_t catpp_os_close_handle(void* handle) { (void)handle; return 0; }
static uint32_t catpp_os_current_thread_id(void) { return 0; }
static void catpp_os_exit_thread(uint32_t code) { (void)code; }
static void catpp_os_sleep(uint32_t ms) { (void)ms; }
static uint32_t catpp_os_switch_to_thread(void) { return 0; }
static void catpp_os_srw_init(void* lock) { (void)lock; }
static void catpp_os_srw_lock(void* lock) { (void)lock; }
static void catpp_os_srw_unlock(void* lock) { (void)lock; }
static void catpp_os_cv_init(void* cond) { (void)cond; }
static uint32_t catpp_os_cv_wait(void* cond, void* lock, uint32_t ms, uint32_t flags) { (void)cond; (void)lock; (void)ms; (void)flags; return 0; }
static void catpp_os_cv_wake_all(void* cond) { (void)cond; }
static int32_t catpp_os_interlocked_cmp_xchg(int32_t* target, int32_t value, int32_t compare) { (void)target; (void)value; (void)compare; return 0; }
static int32_t catpp_os_interlocked_xchg(int32_t* target, int32_t value) { (void)target; (void)value; return 0; }
static int32_t catpp_os_interlocked_add(int32_t* target, int32_t value) { (void)target; (void)value; return 0; }
static int64_t catpp_os_interlocked_cmp_xchg64(int64_t* target, int64_t value, int64_t compare) { (void)target; (void)value; (void)compare; return 0; }
static int64_t catpp_os_interlocked_xchg64(int64_t* target, int64_t value) { (void)target; (void)value; return 0; }
static int64_t catpp_os_interlocked_add64(int64_t* target, int64_t value) { (void)target; (void)value; return 0; }
static void* catpp_os_get_std_handle(int32_t which) { (void)which; return NULL; }
static uint32_t catpp_os_write_file(void* handle, void* data, uint32_t count, uint32_t* written, void* overlapped) { (void)handle; (void)data; (void)count; (void)overlapped; if (written != NULL) { *written = 0; } return 1; }
static uint32_t catpp_os_tls_alloc(void) { return 0xFFFFFFFFu; }
static void* catpp_os_tls_get_value(uint32_t slot) { (void)slot; return NULL; }
static uint32_t catpp_os_tls_set_value(uint32_t slot, void* value) { (void)slot; (void)value; return 0; }

#endif

#endif
