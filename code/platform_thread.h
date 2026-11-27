/*
 * platform_thread.h — camada de abstração de threads (GBC045, Tema 1)
 *
 * Uma API única (pt_*) para criar threads e sincronizar, traduzida
 * internamente para a API nativa de cada SO:
 *   - Linux / FreeBSD : pthreads  (platform_thread_posix.c)
 *   - Windows         : Win32     (platform_thread_win32.c)
 *                       CreateThread + CRITICAL_SECTION, sem winpthreads.
 *
 * O spinlock (pt_spinlock.c) é o MESMO algoritmo nos dois SOs:
 * test-and-test-and-set sobre uma troca atômica (XCHG em x86 = a
 * instrução TSL da aula). Assim, a diferença medida entre Linux e
 * Windows vem do SO (escalonador, preempção), não de implementações
 * diferentes do lock.
 */
#ifndef PLATFORM_THREAD_H
#define PLATFORM_THREAD_H

#include <stdint.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <pthread.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------- */
/* Threads                                                          */
/* ---------------------------------------------------------------- */

typedef void *(*pt_thread_fn)(void *arg);

#ifdef _WIN32
/* No Win32 a função da thread tem outra assinatura (DWORD WINAPI f(LPVOID)).
 * Guardamos fn/arg/ret aqui e usamos um trampolim. O pt_thread_t precisa
 * continuar vivo até o pt_thread_join. */
typedef struct {
    HANDLE       handle;
    pt_thread_fn fn;
    void        *arg;
    void        *ret;
} pt_thread_t;
#else
typedef pthread_t pt_thread_t;
#endif

/* Retornam 0 em sucesso. */
int  pt_thread_create(pt_thread_t *t, pt_thread_fn fn, void *arg);
int  pt_thread_join(pt_thread_t *t, void **ret);
void pt_thread_yield(void);           /* sched_yield / SwitchToThread */
int  pt_cpu_count(void);              /* núcleos lógicos visíveis     */

/* ---------------------------------------------------------------- */
/* Mutex (bloqueante: a thread dorme se o lock estiver ocupado)     */
/* ---------------------------------------------------------------- */

#ifdef _WIN32
typedef CRITICAL_SECTION pt_mutex_t;
#else
typedef pthread_mutex_t pt_mutex_t;
#endif

int  pt_mutex_init(pt_mutex_t *m);
void pt_mutex_lock(pt_mutex_t *m);
void pt_mutex_unlock(pt_mutex_t *m);
void pt_mutex_destroy(pt_mutex_t *m);

/* Só Windows: spin count da CRITICAL_SECTION. -1 = padrão do sistema
 * (InitializeCriticalSection). >= 0 = InitializeCriticalSectionAndSpinCount.
 * No Linux a chamada é ignorada. Deve ser chamada antes de pt_mutex_init. */
void pt_mutex_set_win_spincount(long spincount);
long pt_mutex_get_win_spincount(void);

/* ---------------------------------------------------------------- */
/* Spinlock (espera ocupada: a thread gira até o lock ficar livre)  */
/* ---------------------------------------------------------------- */

typedef struct {
    volatile long locked;   /* 0 = livre, 1 = ocupado */
} pt_spinlock_t;

int  pt_spin_init(pt_spinlock_t *s);
void pt_spin_lock(pt_spinlock_t *s);
void pt_spin_unlock(pt_spinlock_t *s);
void pt_spin_destroy(pt_spinlock_t *s);

/* ---------------------------------------------------------------- */
/* Tempo                                                            */
/* ---------------------------------------------------------------- */

/* Relógio monotônico de alta resolução, em nanossegundos.
 * Linux: clock_gettime(CLOCK_MONOTONIC). Windows: QueryPerformanceCounter. */
uint64_t pt_now_ns(void);

/* Tempo de CPU (usuário + sistema) consumido pelo processo, em ns.
 * Linux: getrusage. Windows: GetProcessTimes. */
uint64_t pt_process_cpu_ns(void);

/* Nome do SO para o CSV ("linux", "windows", "freebsd"). */
const char *pt_os_name(void);

#ifdef __cplusplus
}
#endif

#endif /* PLATFORM_THREAD_H */
