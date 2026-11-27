/*
 * test_ops.c — programa de usuário que testa cada operação da camada
 * platform_thread (o enunciado pede um teste para cada operação).
 *
 * Testes:
 *   1. pt_thread_create / pt_thread_join (com valor de retorno)
 *   2. pt_cpu_count / pt_thread_yield
 *   3. pt_now_ns (monotônico) e pt_process_cpu_ns
 *   4. pt_mutex_*  : contador exato + nunca 2 threads na seção crítica
 *   5. pt_spin_*   : idem
 *   6. demonstração: lock ingênuo do slide (tentativa_lock.c) PERDE
 *      incrementos, porque testar e setar são dois passos separados.
 */
#define __USE_MINGW_ANSI_STDIO 1
#include "platform_thread.h"

#include <stdio.h>
#include <stdlib.h>

#define NTHREADS 4
#define ITERS    250000

static int g_fail = 0;

static void check(int cond, const char *name)
{
    printf("  [%s] %s\n", cond ? " OK " : "FALHOU", name);
    if (!cond)
        g_fail++;
}

/* ------------------------- 1. threads --------------------------- */

static void *ret_double(void *arg)
{
    long v = (long)(size_t)arg;
    return (void *)(size_t)(v * 2);
}

static void test_threads(void)
{
    pt_thread_t t[NTHREADS];
    int i, ok = 1;
    printf("1. pt_thread_create / pt_thread_join\n");
    for (i = 0; i < NTHREADS; i++)
        if (pt_thread_create(&t[i], ret_double, (void *)(size_t)(i + 10)) != 0)
            ok = 0;
    check(ok, "criar 4 threads");
    for (i = 0; i < NTHREADS; i++) {
        void *r = NULL;
        if (pt_thread_join(&t[i], &r) != 0 || (long)(size_t)r != (i + 10) * 2)
            ok = 0;
    }
    check(ok, "join devolve o retorno de cada thread");
}

/* ----------------------- 2. cpu e yield ------------------------- */

static void test_misc(void)
{
    int i;
    printf("2. pt_cpu_count / pt_thread_yield\n");
    int n = pt_cpu_count();
    printf("     CPUs logicas = %d, SO = %s\n", n, pt_os_name());
    check(n >= 1, "pt_cpu_count >= 1");
    for (i = 0; i < 1000; i++)
        pt_thread_yield();
    check(1, "pt_thread_yield 1000x sem travar");
}

/* --------------------------- 3. tempo --------------------------- */

static void test_time(void)
{
    int i, mono = 1;
    volatile uint64_t x = 0;
    printf("3. pt_now_ns / pt_process_cpu_ns\n");
    uint64_t prev = pt_now_ns();
    for (i = 0; i < 100000; i++) {
        uint64_t now = pt_now_ns();
        if (now < prev) mono = 0;
        prev = now;
    }
    check(mono, "pt_now_ns nunca volta no tempo (100k leituras)");

    uint64_t c0 = pt_process_cpu_ns(), w0 = pt_now_ns();
    while (pt_now_ns() - w0 < 200000000ull)   /* 200 ms ocupando a CPU */
        x++;
    uint64_t c1 = pt_process_cpu_ns(), w1 = pt_now_ns();
    double ratio = (double)(c1 - c0) / (double)(w1 - w0);
    printf("     200 ms de laco ativo -> tempo de CPU / tempo real = %.2f\n", ratio);
    check(ratio > 0.5 && ratio < 1.5, "pt_process_cpu_ns acompanha o laco ativo");
}

/* -------------------- 4/5/6. exclusão mútua --------------------- */

typedef enum { USE_MUTEX, USE_SPIN, USE_INGENUO } kind_t;

typedef struct {
    kind_t            kind;
    pt_mutex_t        m;
    pt_spinlock_t     s;
    volatile long     naive;
    volatile long     counter;
    volatile int      inside;      /* quantas threads estão na seção crítica */
    volatile int      violations;  /* vezes em que viu mais de uma lá dentro */
} excl_t;

static void *excl_worker(void *arg)
{
    excl_t *e = (excl_t *)arg;
    int i;
    for (i = 0; i < ITERS; i++) {
        if (e->kind == USE_MUTEX)      pt_mutex_lock(&e->m);
        else if (e->kind == USE_SPIN)  pt_spin_lock(&e->s);
        else { while (e->naive == 1) ; e->naive = 1; }   /* tentativa_lock.c */

        e->inside++;
        if (e->inside != 1)
            e->violations++;
        e->counter++;
        e->inside--;

        if (e->kind == USE_MUTEX)      pt_mutex_unlock(&e->m);
        else if (e->kind == USE_SPIN)  pt_spin_unlock(&e->s);
        else e->naive = 0;
    }
    return NULL;
}

static void run_excl(kind_t kind, long *counter, int *viol)
{
    static excl_t e;     /* static: fica fora da pilha */
    pt_thread_t t[NTHREADS];
    int i;
    e.kind = kind; e.naive = 0; e.counter = 0; e.inside = 0; e.violations = 0;
    pt_mutex_init(&e.m);
    pt_spin_init(&e.s);
    for (i = 0; i < NTHREADS; i++) pt_thread_create(&t[i], excl_worker, &e);
    for (i = 0; i < NTHREADS; i++) pt_thread_join(&t[i], NULL);
    pt_mutex_destroy(&e.m);
    pt_spin_destroy(&e.s);
    *counter = e.counter;
    *viol = e.violations;
}

static void test_lock(kind_t kind, const char *title)
{
    long c; int v;
    long expect = (long)NTHREADS * ITERS;
    printf("%s\n", title);
    run_excl(kind, &c, &v);
    printf("     contador = %ld (esperado %ld), violacoes = %d\n", c, expect, v);
    check(c == expect, "contador exato");
    check(v == 0, "nunca duas threads na secao critica");
}

int main(void)
{
    long c; int v;
    printf("== test_ops: camada platform_thread (%s) ==\n", pt_os_name());
    test_threads();
    test_misc();
    test_time();
    test_lock(USE_MUTEX, "4. pt_mutex_init / lock / unlock / destroy");
    test_lock(USE_SPIN,  "5. pt_spin_init / lock / unlock / destroy");

    printf("6. Demonstracao: lock ingenuo do slide (teste e set separados)\n");
    run_excl(USE_INGENUO, &c, &v);
    printf("     contador = %ld (esperado %ld), violacoes = %d\n",
           c, (long)NTHREADS * ITERS, v);
    printf("     -> %s\n", (c != (long)NTHREADS * ITERS || v > 0)
           ? "falhou como esperado: sem TSL atomico nao ha exclusao mutua"
           : "desta vez nao falhou (rode de novo; a falha depende do escalonamento)");

    printf("\nResultado: %s (%d falha(s))\n", g_fail ? "FALHOU" : "TUDO OK", g_fail);
    return g_fail ? 1 : 0;
}
