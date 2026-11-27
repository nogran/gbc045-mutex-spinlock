/*
 * pt_spinlock.c — spinlock test-and-test-and-set (TTAS)
 *
 * Mesmo algoritmo em Linux e Windows. A única coisa que muda é como o
 * compilador expõe a troca atômica:
 *   - GCC/Clang (Linux, FreeBSD, MinGW): __atomic_exchange_n
 *   - MSVC (Windows):                    InterlockedExchange
 * Em x86-64 as duas viram a instrução XCHG com LOCK implícito, que é a
 * instrução TSL ("Test and Set Lock") vista em aula: lê o valor antigo
 * e grava 1 numa única operação indivisível.
 *
 * Por que "test-and-TEST-and-set"? O TSL puro escreve na linha de cache
 * a cada tentativa, e cada escrita invalida a cópia dos outros núcleos
 * (ping-pong de cache). No TTAS a thread só tenta o TSL quando uma
 * leitura simples mostra o lock livre; enquanto espera, gira lendo a
 * própria cópia em cache, sem tráfego no barramento.
 */
#include "platform_thread.h"

/* --------- primitivas atômicas, escolhidas pelo compilador -------- */

#if defined(_MSC_VER)
#  include <intrin.h>
static __inline long atomic_xchg(volatile long *p, long v) { return InterlockedExchange(p, v); }
static __inline long atomic_load_relaxed(volatile long *p) { return *p; }
static __inline void atomic_store_release(volatile long *p, long v)
{
    _ReadWriteBarrier();   /* impede o compilador de reordenar; em x86 o store já é release */
    *p = v;
}
static __inline void cpu_relax(void) { YieldProcessor(); }   /* instrução PAUSE */
#else
static inline long atomic_xchg(volatile long *p, long v)
{
    return __atomic_exchange_n(p, v, __ATOMIC_ACQUIRE);
}
static inline long atomic_load_relaxed(volatile long *p)
{
    return __atomic_load_n(p, __ATOMIC_RELAXED);
}
static inline void atomic_store_release(volatile long *p, long v)
{
    __atomic_store_n(p, v, __ATOMIC_RELEASE);
}
static inline void cpu_relax(void)
{
#  if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();                 /* instrução PAUSE */
#  elif defined(__aarch64__) || defined(__arm__)
    __asm__ __volatile__("yield");
#  endif
}
#endif

/* ---------------------------- API ------------------------------- */

int pt_spin_init(pt_spinlock_t *s)
{
    s->locked = 0;
    return 0;
}

void pt_spin_lock(pt_spinlock_t *s)
{
    for (;;) {
        /* TSL: devolve o valor antigo e grava 1. Se era 0, o lock é nosso. */
        if (atomic_xchg(&s->locked, 1) == 0)
            return;
        /* Ocupado: gira lendo (sem escrever) até parecer livre. */
        while (atomic_load_relaxed(&s->locked) != 0)
            cpu_relax();
    }
}

void pt_spin_unlock(pt_spinlock_t *s)
{
    atomic_store_release(&s->locked, 0);
}

void pt_spin_destroy(pt_spinlock_t *s)
{
    (void)s;
}
