/* Версия pthreads.
 * Запуск: ./wave_pth Nx Nt nthreads [out.bin]
 *
 * Каждый поток владеет своим диапазоном внутренних узлов [start, end).
 * На каждом шаге: расчёт -> барьер -> один поток меняет слои местами -> барьер.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>

#define L 1.0
#define A 1.0
#define SIGMA 0.9

static long Nx, Nt, nthreads;
static double h, tau, s, tau2;
static double *up, *uc, *un; /* общие указатели на слои */

/* ---- Барьер. На Linux берём штатный pthread_barrier. На macOS его нет,
 * поэтому там (или при сборке с -DUSE_OWN_BARRIER) используем свой
 * на мьютексе и условной переменной. Интерфейс одинаковый. ---- */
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
    { /* последний пришедший открывает барьер */
        b->count = 0;
        b->phase++;
        pthread_cond_broadcast(&b->c);
        pthread_mutex_unlock(&b->m);
        return BARRIER_SERIAL_THREAD;
    }
    while (ph == b->phase) /* защита от ложных пробуждений */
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

static void *worker(void *arg)
{
    long id = (long)(intptr_t)arg;

    /* делим m = Nx-2 внутренних узлов на nthreads частей; остаток - первым потокам */
    long m = Nx - 2;
    long base = m / nthreads, rem = m % nthreads;
    long start = 1 + id * base + (id < rem ? id : rem);
    long end = start + base + (id < rem ? 1 : 0);

    for (long j = 1; j < Nt; j++)
    {
        double t = j * tau;
        /* локальные копии указателей: читаем их сразу после барьера предыдущего шага */
        const double *p = up, *c = uc;
        double *n = un;

        for (long i = start; i < end; i++)
        {
            double x = i * h;
            n[i] = 2.0 * c[i] - p[i] + s * (c[i + 1] - 2.0 * c[i] + c[i - 1]) + tau2 * x * t;
        }

        /* 1-й барьер: все закончили считать слой j+1 */
        int rc = barrier_wait(&barrier);
        if (rc == BARRIER_SERIAL_THREAD)
        { /* ровно один поток */
            double *tmp = up;
            up = uc;
            uc = un;
            un = tmp;
        }
        /* 2-й барьер: никто не начнёт новый шаг, пока указатели не обновлены */
        barrier_wait(&barrier);
    }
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

    up = calloc(Nx, sizeof(double));
    uc = calloc(Nx, sizeof(double));
    un = calloc(Nx, sizeof(double));
    if (!up || !uc || !un)
    {
        fprintf(stderr, "out of memory\n");
        return 1;
    }

    pthread_t *th = malloc(nthreads * sizeof(pthread_t));
    barrier_init(&barrier, (unsigned)nthreads);

    double t0 = now();
    for (long k = 0; k < nthreads; k++)
        pthread_create(&th[k], NULL, worker, (void *)(intptr_t)k);
    for (long k = 0; k < nthreads; k++)
        pthread_join(th[k], NULL);
    double t1 = now();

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
    printf("time=%.6f\n", t1 - t0);
    barrier_destroy(&barrier);
    free(th);
    free(up);
    free(uc);
    free(un);
    return 0;
}
