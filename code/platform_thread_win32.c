/*
 * platform_thread_win32.c — backend Win32 nativo (Windows)
 *
 * Usa apenas a API do Windows: CreateThread, WaitForSingleObject,
 * CRITICAL_SECTION, QueryPerformanceCounter, GetProcessTimes.
 * NÃO usa winpthreads (proibido pelo enunciado).
 */
#ifdef _WIN32

#include "platform_thread.h"

/* --------------------------- threads ---------------------------- */

/* Trampolim: adapta DWORD WINAPI f(LPVOID) para void *f(void *). */
static DWORD WINAPI pt_trampoline(LPVOID p)
{
    pt_thread_t *t = (pt_thread_t *)p;
    t->ret = t->fn(t->arg);
    return 0;
}

int pt_thread_create(pt_thread_t *t, pt_thread_fn fn, void *arg)
{
    t->fn  = fn;
    t->arg = arg;
    t->ret = NULL;
    t->handle = CreateThread(NULL, 0, pt_trampoline, t, 0, NULL);
    return t->handle ? 0 : (int)GetLastError();
}

int pt_thread_join(pt_thread_t *t, void **ret)
{
    DWORD r = WaitForSingleObject(t->handle, INFINITE);
    if (r != WAIT_OBJECT_0)
        return (int)GetLastError();
    CloseHandle(t->handle);
    t->handle = NULL;
    if (ret)
        *ret = t->ret;
    return 0;
}

void pt_thread_yield(void)
{
    SwitchToThread();
}

int pt_cpu_count(void)
{
    DWORD n = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    return n > 0 ? (int)n : 1;
}

/* ---------------------------- mutex ----------------------------- */
/* CRITICAL_SECTION: sem disputa, entrar/sair é uma operação atômica em
 * espaço de usuário. Com disputa, a thread pode girar "spin count"
 * vezes antes de bloquear num evento do kernel. -1 = comportamento
 * padrão do sistema (InitializeCriticalSection). */

static long g_win_spincount = -1;

void pt_mutex_set_win_spincount(long spincount) { g_win_spincount = spincount; }
long pt_mutex_get_win_spincount(void)           { return g_win_spincount; }

int pt_mutex_init(pt_mutex_t *m)
{
    if (g_win_spincount < 0) {
        InitializeCriticalSection(m);
        return 0;
    }
    return InitializeCriticalSectionAndSpinCount(m, (DWORD)g_win_spincount) ? 0 : 1;
}

void pt_mutex_lock(pt_mutex_t *m)    { EnterCriticalSection(m); }
void pt_mutex_unlock(pt_mutex_t *m)  { LeaveCriticalSection(m); }
void pt_mutex_destroy(pt_mutex_t *m) { DeleteCriticalSection(m); }

/* ---------------------------- tempo ----------------------------- */

uint64_t pt_now_ns(void)
{
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER c;
    if (freq.QuadPart == 0)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    /* divide em duas partes para não estourar 64 bits */
    uint64_t q = (uint64_t)c.QuadPart / (uint64_t)freq.QuadPart;
    uint64_t r = (uint64_t)c.QuadPart % (uint64_t)freq.QuadPart;
    return q * 1000000000ull + r * 1000000000ull / (uint64_t)freq.QuadPart;
}

static uint64_t ft_to_100ns(FILETIME ft)
{
    return ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

uint64_t pt_process_cpu_ns(void)
{
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (ft_to_100ns(k) + ft_to_100ns(u)) * 100ull;
}

const char *pt_os_name(void)
{
    return "windows";
}

#endif /* _WIN32 */
