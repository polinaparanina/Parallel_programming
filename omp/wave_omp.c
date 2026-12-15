#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

#define L 1.0
#define A 1.0
#define SIGMA 0.9

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: %s Nx Nt [out.bin]\n", argv[0]);
        return 1;
    }
    long Nx = atol(argv[1]), Nt = atol(argv[2]);
    const char *out = argc > 3 ? argv[3] : NULL;
    if (Nx < 3 || Nt < 1)
    {
        fprintf(stderr, "need Nx>=3, Nt>=1\n");
        return 1;
    }

    double h = L / (Nx - 1);
    double tau = SIGMA * h / A;
    double r = A * tau / h, s = r * r;
    double tau2 = tau * tau;

    double *up = calloc(Nx, sizeof(double));
    double *uc = calloc(Nx, sizeof(double));
    double *un = calloc(Nx, sizeof(double));
    if (!up || !uc || !un)
    {
        fprintf(stderr, "out of memory\n");
        return 1;
    }

/* "первое касание" памяти параллельно: страницы размещаются рядом с потоками (NUMA) */
#pragma omp parallel for schedule(static)
    for (long i = 0; i < Nx; i++)
    {
        up[i] = 0.0;
        uc[i] = 0.0;
        un[i] = 0.0;
    }

    double t0 = omp_get_wtime();
#pragma omp parallel
    {
        for (long j = 1; j < Nt; j++)
        { /* j - своя копия у каждого потока */
            double t = j * tau;

#pragma omp for schedule(static)
            for (long i = 1; i < Nx - 1; i++)
            {
                double x = i * h;
                un[i] = 2.0 * uc[i] - up[i] + s * (uc[i + 1] - 2.0 * uc[i] + uc[i - 1]) + tau2 * x * t;
            } /* неявный барьер: все досчитали слой */

#pragma omp single
            {
                double *tmp = up;
                up = uc;
                uc = un;
                un = tmp;
            } /* неявный барьер: все видят новые указатели */
        }
    }
    double t1 = omp_get_wtime();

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
    free(up);
    free(uc);
    free(un);
    return 0;
}
