/*
 * bench_lock.c — experimento do Tema 1 (Mutex e Spinlock)
 *
 * N threads executam, juntas, um total FIXO de aquisições do lock.
 * Em cada aquisição a thread entra na seção crítica, incrementa um
 * contador compartilhado, executa um trabalho de duração controlada e sai.
 *
 * Modos:
 *   --matrix   matriz do enunciado: threads {1,2,4,8,16} x seção {curta,
 *              media, longa} x primitiva {mutex, spin}, R repetições cada.
 *   --sweep    varredura extra de duração da seção (0,1 a 100 us) para
 *              achar em que duração o spinlock deixa de compensar.
 *   --single   uma configuração só (útil para demonstração no vídeo).
 *
 * Cada execução vira UMA linha no CSV, escrita pelo próprio programa
 * (os dados brutos nunca são editados à mão).
 *
 * Exemplos:
 *   ./bench_lock --matrix --reps 30 --out ../dados/linux_matriz.csv
 *   ./bench_lock --sweep  --reps 30 --out ../dados/linux_varredura.csv
 *   ./bench_lock --single --prim spin --threads 4 --cs media --reps 3
 *   ./bench_lock --single --prim ingenuo --threads 4 --cs curta --reps 1
 */
#define __USE_MINGW_ANSI_STDIO 1   /* printf com %llu correto no MinGW */
#include "platform_thread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ================================================================ */
/* Trabalho dentro da seção crítica                                 */
/* ================================================================ */

/* Laço com variável volatile: o compilador não pode eliminar nem
 * resumir o laço. Usamos laço ativo (e não sleep) porque sleep entrega
 * a CPU ao escalonador e mudaria justamente o que queremos medir. */
static void cs_work(uint64_t iters)
{
    volatile uint64_t x = 0;
    uint64_t i;
    for (i = 0; i < iters; i++)
        x += i;
}

static double g_ns_per_iter = 1.0;

/* Mede quantos ns custa uma iteração de cs_work nesta máquina.
 * Mediana de 21 tentativas (a mediana representa o regime sustentado
 * melhor que o mínimo), depois de ~200 ms de aquecimento para a CPU
 * sair do modo de economia de energia. */
static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : (x > y ? 1 : 0);
}

static void calibrate(void)
{
    const uint64_t n = 5000000;
    uint64_t d[21];
    uint64_t t0 = pt_now_ns();
    int k;
    while (pt_now_ns() - t0 < 200000000ull)
        cs_work(10000);
    for (k = 0; k < 21; k++) {
        uint64_t a = pt_now_ns();
        cs_work(n);
        d[k] = pt_now_ns() - a;
    }
    qsort(d, 21, sizeof(d[0]), cmp_u64);
    g_ns_per_iter = (double)d[10] / (double)n;
}

static uint64_t iters_for_us(double us)
{
    if (us <= 0.0)
        return 0;
    double it = us * 1000.0 / g_ns_per_iter;
    return it < 1.0 ? 1 : (uint64_t)(it + 0.5);
}

/* ================================================================ */
/* Primitivas                                                       */
/* ================================================================ */

typedef enum { PRIM_MUTEX, PRIM_SPIN, PRIM_INGENUO } prim_t;

static const char *prim_name(prim_t p)
{
    switch (p) {
    case PRIM_MUTEX: return "mutex";
    case PRIM_SPIN:  return "spin";
    default:         return "ingenuo";
    }
}

/* "Lock" ingênuo do slide (tentativa_lock.c): testa e depois seta em
 * dois passos separados. Entre o teste e o set outra thread pode entrar
 * junto, então NÃO garante exclusão mútua. Só existe para demonstrar a
 * falha; não entra na matriz de experimentos. */
typedef struct { volatile long lock; } ingenuo_t;

static void ingenuo_lock(ingenuo_t *l)
{
    while (l->lock == 1)
        ;
    l->lock = 1;
}

static void ingenuo_unlock(ingenuo_t *l)
{
    l->lock = 0;
}

/* ================================================================ */
/* Uma execução                                                     */
/* ================================================================ */

typedef struct {
    prim_t            prim;
    pt_mutex_t        mutex;
    pt_spinlock_t     spin;
    ingenuo_t         ingenuo;
    volatile uint64_t counter;      /* protegido pelo lock */
    uint64_t          work_iters;
    /* largada simultânea */
    pt_mutex_t        gate_mutex;
    volatile int      ready;
    volatile int      go;
} shared_t;

typedef struct {
    shared_t   *sh;
    uint64_t    quota;              /* aquisições desta thread */
    pt_thread_t th;
} worker_t;

static void *worker_main(void *arg)
{
    worker_t *w  = (worker_t *)arg;
    shared_t *sh = w->sh;
    uint64_t i, q = w->quota, it = sh->work_iters;

    pt_mutex_lock(&sh->gate_mutex);
    sh->ready++;
    pt_mutex_unlock(&sh->gate_mutex);
    while (!sh->go)
        pt_thread_yield();

    switch (sh->prim) {
    case PRIM_MUTEX:
        for (i = 0; i < q; i++) {
            pt_mutex_lock(&sh->mutex);
            sh->counter++;
            cs_work(it);
            pt_mutex_unlock(&sh->mutex);
        }
        break;
    case PRIM_SPIN:
        for (i = 0; i < q; i++) {
            pt_spin_lock(&sh->spin);
            sh->counter++;
            cs_work(it);
            pt_spin_unlock(&sh->spin);
        }
        break;
    case PRIM_INGENUO:
        for (i = 0; i < q; i++) {
            ingenuo_lock(&sh->ingenuo);
            sh->counter++;
            cs_work(it);
            ingenuo_unlock(&sh->ingenuo);
        }
        break;
    }
    return NULL;
}

typedef struct {
    uint64_t wall_ns;
    uint64_t cpu_ns;
    uint64_t counter;
} result_t;

static int run_once(prim_t prim, int nthreads, uint64_t total,
                    uint64_t work_iters, result_t *res)
{
    shared_t  sh;
    worker_t *w = (worker_t *)calloc((size_t)nthreads, sizeof(worker_t));
    int t;
    if (!w)
        return -1;

    memset(&sh, 0, sizeof(sh));
    sh.prim = prim;
    sh.work_iters = work_iters;
    pt_mutex_init(&sh.mutex);
    pt_spin_init(&sh.spin);
    pt_mutex_init(&sh.gate_mutex);

    /* divide o total fixo entre as threads (as primeiras levam o resto) */
    for (t = 0; t < nthreads; t++) {
        w[t].sh = &sh;
        w[t].quota = total / (uint64_t)nthreads
                   + ((uint64_t)t < total % (uint64_t)nthreads ? 1 : 0);
        if (pt_thread_create(&w[t].th, worker_main, &w[t]) != 0) {
            fprintf(stderr, "erro ao criar thread %d\n", t);
            exit(1);
        }
    }

    /* espera todas ficarem prontas, então dispara o cronômetro */
    for (;;) {
        int r;
        pt_mutex_lock(&sh.gate_mutex);
        r = sh.ready;
        pt_mutex_unlock(&sh.gate_mutex);
        if (r == nthreads)
            break;
        pt_thread_yield();
    }

    uint64_t cpu0 = pt_process_cpu_ns();
    uint64_t t0   = pt_now_ns();
    sh.go = 1;
    for (t = 0; t < nthreads; t++)
        pt_thread_join(&w[t].th, NULL);
    uint64_t t1   = pt_now_ns();
    uint64_t cpu1 = pt_process_cpu_ns();

    res->wall_ns = t1 - t0;
    res->cpu_ns  = cpu1 - cpu0;
    res->counter = sh.counter;

    pt_mutex_destroy(&sh.mutex);
    pt_spin_destroy(&sh.spin);
    pt_mutex_destroy(&sh.gate_mutex);
    free(w);
    return 0;
}

/* ================================================================ */
/* Plano de experimentos                                            */
/* ================================================================ */

typedef struct {
    prim_t      prim;
    int         threads;
    const char *cs_label;
    double      cs_us;
    uint64_t    total;
    int         rep;            /* 0 = aquecimento (descartado) */
} job_t;

/* gerador pseudoaleatório portátil (xorshift64*) para embaralhar */
static uint64_t g_rng;
static uint64_t rng_next(void)
{
    g_rng ^= g_rng >> 12;
    g_rng ^= g_rng << 25;
    g_rng ^= g_rng >> 27;
    return g_rng * 2685821657736338717ull;
}

static void shuffle(job_t *v, size_t n)
{
    size_t i;
    for (i = n - 1; i > 0; i--) {
        size_t j = (size_t)(rng_next() % (uint64_t)(i + 1));
        job_t tmp = v[i];
        v[i] = v[j];
        v[j] = tmp;
    }
}

typedef struct {
    const char *label;
    double      us;
    uint64_t    total;
} cs_cfg_t;

/* Matriz do enunciado. O total é fixo por duração de seção e igual para
 * todo N e para as duas primitivas, como pede o experimento. */
static const cs_cfg_t MATRIX_CS[] = {
    { "curta", 0.0,   1000000 },   /* só incrementa o contador          */
    { "media", 1.0,    200000 },   /* ~1 us de trabalho  -> >= 0,2 s    */
    { "longa", 100.0,   10000 },   /* ~100 us de trabalho -> >= 1 s     */
};
static const int MATRIX_THREADS[] = { 1, 2, 4, 8, 16 };

/* Varredura extra de duração: total escolhido para ~0,1 s de seção
 * crítica serializada em cada ponto. */
static const double SWEEP_US[]      = { 0.1, 0.25, 0.5, 1, 2, 5, 10, 25, 50, 100 };
static const int    SWEEP_THREADS[] = { 2, 4, 8, 16 };

static uint64_t sweep_total(double us)
{
    double t = 100000.0 / us;
    if (t > 500000.0) t = 500000.0;
    if (t < 1000.0)   t = 1000.0;
    return (uint64_t)t;
}

#define NELEM(a) (sizeof(a) / sizeof((a)[0]))

/* ================================================================ */
/* main                                                             */
/* ================================================================ */

static void usage(void)
{
    fprintf(stderr,
        "uso:\n"
        "  bench_lock --matrix [--reps 30] [--out arq.csv]\n"
        "  bench_lock --sweep  [--reps 30] [--out arq.csv]\n"
        "  bench_lock --single --prim mutex|spin|ingenuo --threads N\n"
        "             --cs curta|media|longa|<us> [--total T] [--reps R]\n"
        "  bench_lock --calibrate            (imprime ns por iteracao)\n"
        "opcoes: --ns-per-iter X  --seed S  --no-warmup  --win-spincount K (so Windows)\n");
    exit(2);
}

int main(int argc, char **argv)
{
    enum { M_NONE, M_MATRIX, M_SWEEP, M_SINGLE } mode = M_NONE;
    const char *out_path = NULL;
    const char *s_prim = "mutex", *s_cs = "curta";
    int reps = 30, s_threads = 4, warmup = 1;
    uint64_t s_total = 0, seed = 20261127ull;
    double fixed_ns = 0.0;
    int i;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if      (!strcmp(a, "--matrix")) mode = M_MATRIX;
        else if (!strcmp(a, "--sweep"))  mode = M_SWEEP;
        else if (!strcmp(a, "--single")) mode = M_SINGLE;
        else if (!strcmp(a, "--no-warmup")) warmup = 0;
        else if (!strcmp(a, "--calibrate")) {
            calibrate();
            printf("%.4f\n", g_ns_per_iter);
            return 0;
        }
        else if (!v) usage();
        else if (!strcmp(a, "--reps"))    { reps = atoi(v); i++; }
        else if (!strcmp(a, "--out"))     { out_path = v; i++; }
        else if (!strcmp(a, "--prim"))    { s_prim = v; i++; }
        else if (!strcmp(a, "--threads")) { s_threads = atoi(v); i++; }
        else if (!strcmp(a, "--cs"))      { s_cs = v; i++; }
        else if (!strcmp(a, "--total"))   { s_total = strtoull(v, NULL, 10); i++; }
        else if (!strcmp(a, "--ns-per-iter")) { fixed_ns = atof(v); i++; }
        else if (!strcmp(a, "--seed"))    { seed = strtoull(v, NULL, 10); i++; }
        else if (!strcmp(a, "--win-spincount")) {
            pt_mutex_set_win_spincount(atol(v)); i++;
        }
        else usage();
    }
    if (mode == M_NONE || reps < 1)
        usage();
    g_rng = seed ? seed : 1;

    /* ------------------------- monta os jobs ------------------------ */
    size_t cap = 4096, n = 0;
    job_t *jobs = (job_t *)malloc(cap * sizeof(job_t));
    int r0 = warmup ? 0 : 1;

#define ADD_JOB(P, T, L, US, TOT)                                         \
    do {                                                                  \
        int r_;                                                           \
        for (r_ = r0; r_ <= reps; r_++) {                                 \
            if (n == cap) {                                               \
                cap *= 2;                                                 \
                jobs = (job_t *)realloc(jobs, cap * sizeof(job_t));       \
            }                                                             \
            jobs[n].prim = (P); jobs[n].threads = (T);                    \
            jobs[n].cs_label = (L); jobs[n].cs_us = (US);                 \
            jobs[n].total = (TOT); jobs[n].rep = r_; n++;                 \
        }                                                                 \
    } while (0)

    if (mode == M_MATRIX) {
        size_t c, t; int p;
        for (c = 0; c < NELEM(MATRIX_CS); c++)
            for (t = 0; t < NELEM(MATRIX_THREADS); t++)
                for (p = PRIM_MUTEX; p <= PRIM_SPIN; p++)
                    ADD_JOB((prim_t)p, MATRIX_THREADS[t], MATRIX_CS[c].label,
                            MATRIX_CS[c].us, MATRIX_CS[c].total);
    } else if (mode == M_SWEEP) {
        size_t c, t; int p;
        for (c = 0; c < NELEM(SWEEP_US); c++)
            for (t = 0; t < NELEM(SWEEP_THREADS); t++)
                for (p = PRIM_MUTEX; p <= PRIM_SPIN; p++)
                    ADD_JOB((prim_t)p, SWEEP_THREADS[t], "varredura",
                            SWEEP_US[c], sweep_total(SWEEP_US[c]));
    } else {
        prim_t p;
        const char *label = s_cs;
        double us = -1;
        uint64_t total = 0;
        size_t c;
        if      (!strcmp(s_prim, "mutex"))   p = PRIM_MUTEX;
        else if (!strcmp(s_prim, "spin"))    p = PRIM_SPIN;
        else if (!strcmp(s_prim, "ingenuo")) p = PRIM_INGENUO;
        else usage();
        for (c = 0; c < NELEM(MATRIX_CS); c++)
            if (!strcmp(s_cs, MATRIX_CS[c].label)) {
                us = MATRIX_CS[c].us; total = MATRIX_CS[c].total;
            }
        if (us < 0) {                       /* duração numérica em us */
            us = atof(s_cs);
            label = "custom";
            total = us > 0 ? sweep_total(us) : 1000000;
        }
        if (s_total) total = s_total;
        if (s_threads < 1) usage();
        ADD_JOB(p, s_threads, label, us, total);
    }
    /* Aquecimentos (rep 0) vão para o início, na ordem; as repetições
     * medidas são embaralhadas, para que o ruído do sistema (um processo
     * em segundo plano, a CPU esquentando) não se concentre numa config. */
    {
        size_t a = 0, b;
        for (b = 0; b < n; b++)
            if (jobs[b].rep == 0) {
                job_t tmp = jobs[a]; jobs[a] = jobs[b]; jobs[b] = tmp; a++;
            }
        if (n - a > 1)
            shuffle(jobs + a, n - a);
    }

    /* --------------------------- saída ----------------------------- */
    FILE *out = stdout;
    if (out_path) {
        out = fopen(out_path, "w");
        if (!out) { perror(out_path); return 1; }
    }

    /* Calibração: os scripts medem uma vez (--calibrate) e passam o mesmo
     * valor (--ns-per-iter) para a matriz e a varredura, assim "1 us"
     * significa o mesmo número de iterações em todas as execuções do SO. */
    if (fixed_ns > 0.0)
        g_ns_per_iter = fixed_ns;
    else
        calibrate();
    fprintf(stderr,
        "[bench] SO=%s  CPUs logicas=%d  calibracao=%.3f ns/iter  "
        "(1 us = %llu iter)  jobs=%llu  seed=%llu  win_spincount=%ld\n",
        pt_os_name(), pt_cpu_count(), g_ns_per_iter,
        (unsigned long long)iters_for_us(1.0), (unsigned long long)n,
        (unsigned long long)seed, pt_mutex_get_win_spincount());

    fprintf(out, "so,cpus_logicas,primitiva,threads,secao,secao_us_alvo,"
                 "iters_trabalho,ns_por_iter,aquisicoes,rep,ordem,tempo_ns,"
                 "vazao_aq_s,cpu_ns,uso_cpu_pct,contador_ok,win_spincount,seed\n");

    size_t k;
    int bad = 0;
    uint64_t start_all = pt_now_ns();
    for (k = 0; k < n; k++) {
        job_t *j = &jobs[k];
        uint64_t it = iters_for_us(j->cs_us);
        result_t res;
        if (run_once(j->prim, j->threads, j->total, it, &res) != 0) {
            fprintf(stderr, "sem memoria\n");
            return 1;
        }

        int ok = (res.counter == j->total);
        double secs = (double)res.wall_ns / 1e9;
        double thr  = secs > 0 ? (double)j->total / secs : 0.0;
        double cpu_pct = res.wall_ns ? 100.0 * (double)res.cpu_ns / (double)res.wall_ns : 0.0;

        if (!ok && j->prim != PRIM_INGENUO)
            bad++;

        fprintf(stderr, "[%llu/%llu] %-7s N=%-2d %-9s %6.2fus rep=%-2d %8.4fs  %12.0f aq/s%s%s\n",
                (unsigned long long)(k + 1), (unsigned long long)n, prim_name(j->prim), j->threads, j->cs_label, j->cs_us,
                j->rep, secs, thr, j->rep == 0 ? "  (aquecimento)" : "",
                ok ? "" : "  CONTADOR ERRADO");

        if (j->rep == 0)
            continue;   /* aquecimento não vai para o CSV */

        fprintf(out, "%s,%d,%s,%d,%s,%.3f,%llu,%.4f,%llu,%d,%llu,%llu,%.1f,%llu,%.1f,%d,%ld,%llu\n",
                pt_os_name(), pt_cpu_count(), prim_name(j->prim), j->threads,
                j->cs_label, j->cs_us, (unsigned long long)it, g_ns_per_iter,
                (unsigned long long)j->total, j->rep, (unsigned long long)k,
                (unsigned long long)res.wall_ns, thr,
                (unsigned long long)res.cpu_ns, cpu_pct, ok,
                pt_mutex_get_win_spincount(), (unsigned long long)seed);
        fflush(out);
    }

    fprintf(stderr, "[bench] fim em %.1f s. execucoes com contador errado (mutex/spin): %d\n",
            (double)(pt_now_ns() - start_all) / 1e9, bad);
    if (out != stdout)
        fclose(out);
    free(jobs);
    return bad ? 3 : 0;
}
