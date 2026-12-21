/* Версия MPI (C).
 * Запуск: mpirun -n P ./wave_mpi Nx Nt [out.bin]
 *
 * Сетка из Nx узлов делится на P непрерывных блоков. У каждого процесса
 * локальный массив длины nloc+2: индексы 1..nloc - свои узлы,
 * индексы 0 и nloc+1 - "гало" (копии крайних узлов соседей).
 * Локальный индекс k <-> глобальный i = offset + k - 1.
 */
#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>

#define L 1.0
#define A 1.0
#define SIGMA 0.9

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rank, P;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &P);

    if (argc < 3)
    {
        if (rank == 0)
            fprintf(stderr, "usage: %s Nx Nt [out.bin]\n", argv[0]);
        MPI_Finalize();
        return 1;
    }
    long Nx = atol(argv[1]), Nt = atol(argv[2]);
    const char *out = argc > 3 ? argv[3] : NULL;
    if (Nx < 3 || Nt < 1 || Nx < P)
    {
        if (rank == 0)
            fprintf(stderr, "need Nx>=3, Nt>=1 and Nx>=P\n");
        MPI_Finalize();
        return 1;
    }

    double h = L / (Nx - 1);
    double tau = SIGMA * h / A;
    double r = A * tau / h, s = r * r;
    double tau2 = tau * tau;

    /* разбиение: первые rem процессов получают на 1 узел больше */
    long base = Nx / P, rem = Nx % P;
    long nloc = base + (rank < rem ? 1 : 0);
    long offset = rank * base + (rank < rem ? rank : rem);

    double *up = calloc(nloc + 2, sizeof(double));
    double *uc = calloc(nloc + 2, sizeof(double));
    double *un = calloc(nloc + 2, sizeof(double));

    int left = (rank > 0) ? rank - 1 : MPI_PROC_NULL;
    int right = (rank < P - 1) ? rank + 1 : MPI_PROC_NULL;

    /* какие локальные узлы считаем: глобальные 0 и Nx-1 - границы, их пропускаем */
    long kstart = (offset == 0) ? 2 : 1;
    long kend = (offset + nloc == Nx) ? nloc - 1 : nloc;

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();
    for (long j = 1; j < Nt; j++)
    {
        double t = j * tau;

        /* обмен гало слоя uc: отдаём свой крайний узел, получаем соседский */
        MPI_Sendrecv(&uc[1], 1, MPI_DOUBLE, left, 0,
                     &uc[nloc + 1], 1, MPI_DOUBLE, right, 0,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        MPI_Sendrecv(&uc[nloc], 1, MPI_DOUBLE, right, 1,
                     &uc[0], 1, MPI_DOUBLE, left, 1,
                     MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        for (long k = kstart; k <= kend; k++)
        {
            double x = (offset + k - 1) * h; /* x по ГЛОБАЛЬНОМУ индексу */
            un[k] = 2.0 * uc[k] - up[k] + s * (uc[k + 1] - 2.0 * uc[k] + uc[k - 1]) + tau2 * x * t;
        }
        double *tmp = up;
        up = uc;
        uc = un;
        un = tmp;
    }
    double t1 = MPI_Wtime();
    double tloc = t1 - t0, tmax;
    MPI_Reduce(&tloc, &tmax, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    /* сбор результата на процесс 0 (не входит в замеряемое время) */
    if (out)
    {
        int *counts = NULL, *displs = NULL;
        double *full = NULL;
        if (rank == 0)
        {
            counts = malloc(P * sizeof(int));
            displs = malloc(P * sizeof(int));
            for (int q = 0; q < P; q++)
            {
                counts[q] = (int)(base + (q < rem ? 1 : 0));
                displs[q] = (int)(q * base + (q < rem ? q : rem));
            }
            full = malloc(Nx * sizeof(double));
        }
        MPI_Gatherv(&uc[1], (int)nloc, MPI_DOUBLE,
                    full, counts, displs, MPI_DOUBLE, 0, MPI_COMM_WORLD);
        if (rank == 0)
        {
            FILE *f = fopen(out, "wb");
            if (!f)
            {
                perror("fopen");
                MPI_Abort(MPI_COMM_WORLD, 1);
            }
            fwrite(full, sizeof(double), Nx, f);
            fclose(f);
            free(full);
            free(counts);
            free(displs);
        }
    }
    if (rank == 0)
    {
        printf("procs=%d\n", P);
        printf("time=%.6f\n", tmax);
    }
    
    free(up);
    free(uc);
    free(un);
    MPI_Finalize();
    return 0;
}
