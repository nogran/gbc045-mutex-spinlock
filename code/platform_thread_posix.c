/*
 * platform_thread_posix.c — backend pthreads (Linux e FreeBSD)
 */
#ifndef _WIN32

#define _GNU_SOURCE
#include "platform_thread.h"

#include <sched.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>

/* --------------------------- threads ---------------------------- */

int pt_thread_create(pt_thread_t *t, pt_thread_fn fn, void *arg)
{
    return pthread_create(t, NULL, fn, arg);
}

int pt_thread_join(pt_thread_t *t, void **ret)
{
    return pthread_join(*t, ret);
}

void pt_thread_yield(void)
{
    sched_yield();
}

int pt_cpu_count(void)
{
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int)n : 1;
}

/* ---------------------------- mutex ----------------------------- */
/* pthread_mutex_t com atributos padrão (PTHREAD_MUTEX_DEFAULT).
 * Na glibc ele é construído sobre o futex: sem disputa, lock/unlock são
 * uma operação atômica em espaço de usuário; com disputa, a thread faz
 * a syscall futex(FUTEX_WAIT) e dorme. Não há fase de spin no padrão. */

int pt_mutex_init(pt_mutex_t *m)
{
    return pthread_mutex_init(m, NULL);
}

void pt_mutex_lock(pt_mutex_t *m)    { pthread_mutex_lock(m); }
void pt_mutex_unlock(pt_mutex_t *m)  { pthread_mutex_unlock(m); }
void pt_mutex_destroy(pt_mutex_t *m) { pthread_mutex_destroy(m); }

void pt_mutex_set_win_spincount(long spincount) { (void)spincount; }
long pt_mutex_get_win_spincount(void)           { return -1; }

/* ---------------------------- tempo ----------------------------- */

uint64_t pt_now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint64_t pt_process_cpu_ns(void)
{
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    uint64_t us = (uint64_t)(ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) * 1000000ull
                + (uint64_t)(ru.ru_utime.tv_usec + ru.ru_stime.tv_usec);
    return us * 1000ull;
}

const char *pt_os_name(void)
{
#if defined(__FreeBSD__)
    return "freebsd";
#elif defined(__linux__)
    return "linux";
#else
    return "posix";
#endif
}

#endif /* !_WIN32 */
