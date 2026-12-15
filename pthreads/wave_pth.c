/* Версия pthreads.
 * Запуск: ./wave_pth Nx Nt nthreads [out.bin]
 *
 * Каждый поток владеет своим диапазоном внутренних узлов [start, end).
 * На каждом шаге: расчёт -> барьер -> один поток меняет слои местами -> барьер.
 *
 * Изменения относительно прежней версии:
 *  - поток привязывается к ядру из разрешённой маски (sched_getaffinity), Linux;
 *  - массивы обнуляются самими потоками (first touch, NUMA) ДО старта таймера;
 *  - время меряется внутри потока 0 между барьерами (без создания/join потоков),
 *    как в OpenMP-версии.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#ifdef __linux__
#include <sched.h>
#endif

#define L 1.0
#define A 1.0
#define SIGMA 0.9

static long Nx, Nt, nthreads;
static double h, tau, s, tau2;
static double *up, *uc, *un; /* общие указатели на слои */
static double t_start, t_end;

#if defined(__APPLE__) || defined(USE_OWN_BARRIER)
typedef struct
{
    pthread_mutex_t m;
    pthread_cond_t c;
    unsigned count, n, phase;
} barrier_t;
#define BARRIER_SERIAL_THREAD 1

static void barrier_init(barrier_t *b, unsigned n)
{
    pthread_mutex_init(&b->m, NULL);
    pthread_cond_init(&b->c, NULL);
    b->count = 0;
    b->n = n;
    b->phase = 0;
}
static int barrier_wait(barrier_t *b)
{
    pthread_mutex_lock(&b->m);
    unsigned ph = b->phase;
    if (++b->count == b->n)
    {
        b->count = 0;
        b->phase++;
        pthread_cond_broadcast(&b->c);
        pthread_mutex_unlock(&b->m);
        return BARRIER_SERIAL_THREAD;
    }
    while (ph == b->phase)
        pthread_cond_wait(&b->c, &b->m);
    pthread_mutex_unlock(&b->m);
    return 0;
}
static void barrier_destroy(barrier_t *b)
{
    pthread_mutex_destroy(&b->m);
    pthread_cond_destroy(&b->c);
}
#else
typedef pthread_barrier_t barrier_t;
#define BARRIER_SERIAL_THREAD PTHREAD_BARRIER_SERIAL_THREAD
static void barrier_init(barrier_t *b, unsigned n) { pthread_barrier_init(b, NULL, n); }
static int barrier_wait(barrier_t *b) { return pthread_barrier_wait(b); }
static void barrier_destroy(barrier_t *b) { pthread_barrier_destroy(b); }
#endif

static barrier_t barrier;

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + 1e-9 * ts.tv_nsec;
}

/* привязка потока id к id-му ядру из маски, выданной планировщиком (SLURM/cgroup) */
static void pin_thread(long id)
{
#ifdef __linux__
    cpu_set_t all;
    if (sched_getaffinity(0, sizeof all, &all) != 0)
        return;
    int n = CPU_COUNT(&all);
    if (n <= 0)
        return;
    int want = (int)(id % n), k = 0;
    for (int c = 0; c < CPU_SETSIZE; c++)
        if (CPU_ISSET(c, &all) && k++ == want)
        {
            cpu_set_t one;
            CPU_ZERO(&one);
            CPU_SET(c, &one);
            pthread_setaffinity_np(pthread_self(), sizeof one, &one);
            break;
        }
#else
    (void)id;
#endif
}

static void *worker(void *arg)
{
    long id = (long)(intptr_t)arg;
    pin_thread(id);

    /* first touch: каждый поток обнуляет свою долю всех трёх слоёв (включая границы) */
    long lo = id * Nx / nthreads, hi = (id + 1) * Nx / nthreads;
    memset(up + lo, 0, (hi - lo) * sizeof(double));
    memset(uc + lo, 0, (hi - lo) * sizeof(double));
    memset(un + lo, 0, (hi - lo) * sizeof(double));

    /* делим m = Nx-2 внутренних узлов на nthreads частей; остаток - первым потокам */
    long m = Nx - 2;
    long base = m / nthreads, rem = m % nthreads;
    long start = 1 + id * base + (id < rem ? id : rem);
    long end = start + base + (id < rem ? 1 : 0);

    barrier_wait(&barrier); /* все обнулили память */
    if (id == 0)
        t_start = now();

    for (long j = 1; j < Nt; j++)
    {
        double t = j * tau;
        const double *p = up, *c = uc;
        double *n = un;

        for (long i = start; i < end; i++)
        {
            double x = i * h;
            n[i] = 2.0 * c[i] - p[i] + s * (c[i + 1] - 2.0 * c[i] + c[i - 1]) + tau2 * x * t;
        }

        int rc = barrier_wait(&barrier); /* все закончили слой j+1 */
        if (rc == BARRIER_SERIAL_THREAD)
        {
            double *tmp = up;
            up = uc;
            uc = un;
            un = tmp;
        }
        barrier_wait(&barrier); /* указатели обновлены */
    }
    if (id == 0)
        t_end = now();
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc < 4)
    {
        fprintf(stderr, "usage: %s Nx Nt nthreads [out.bin]\n", argv[0]);
        return 1;
    }
    Nx = atol(argv[1]);
    Nt = atol(argv[2]);
    nthreads = atol(argv[3]);
    const char *out = argc > 4 ? argv[4] : NULL;
    if (Nx < 3 || Nt < 1 || nthreads < 1)
    {
        fprintf(stderr, "bad arguments\n");
        return 1;
    }

    h = L / (Nx - 1);
    tau = SIGMA * h / A;
    double r = A * tau / h;
    s = r * r;
    tau2 = tau * tau;

    up = malloc(Nx * sizeof(double));
    uc = malloc(Nx * sizeof(double));
    un = malloc(Nx * sizeof(double));
    if (!up || !uc || !un)
    {
        fprintf(stderr, "out of memory\n");
        return 1;
    }

    pthread_t *th = malloc(nthreads * sizeof(pthread_t));
    barrier_init(&barrier, (unsigned)nthreads);

    for (long k = 0; k < nthreads; k++)
        pthread_create(&th[k], NULL, worker, (void *)(intptr_t)k);
    for (long k = 0; k < nthreads; k++)
        pthread_join(th[k], NULL);

    if (out)
    {
        FILE *f = fopen(out, "wb");
        if (!f)
        {
            perror("fopen");
            return 1;
        }
        fwrite(uc, sizeof(double), Nx, f);
        fclose(f);
    }
    printf("time=%.6f\n", t_end - t_start);
    barrier_destroy(&barrier);
    free(th);
    free(up);
    free(uc);
    free(un);
    return 0;
}
