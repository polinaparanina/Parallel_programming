#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <string.h> /* memset */

/* Физические и численные параметры задачи */
#define L 1.0   /* Длина струны */
#define A 1.0   /* Скорость распространения волны */
#define CFL 0.9 /* Число Куранта (условие устойчивости явной схемы) */

/* Возвращает текущее время в секундах по монотонным часам (удобно для замеров) */
static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + 1e-9 * ts.tv_nsec;
}

int main(int argc, char **argv)
{
    /* Проверяем, что переданы как минимум Nx и Nt */
    if (argc < 3)
    {
        fprintf(stderr, "usage: %s Nx Nt [out.bin]\n", argv[0]);
        return 1;
    }

    long Nx = atol(argv[1]);                     /* Число узлов сетки по координате x */
    long Nt = atol(argv[2]);                     /* Число шагов по времени */
    const char *out = argc > 3 ? argv[3] : NULL; /* Опциональный путь к выходному бинарнику */

    /* Нужны хотя бы 3 узла (2 границы + минимум 1 внутренний) и хотя бы 1 шаг по времени */
    if (Nx < 3 || Nt < 1)
    {
        fprintf(stderr, "need Nx>=3, Nt>=1\n");
        return 1;
    }

    /* Параметры сетки и коэффициенты явной трёхслойной разностной схемы */
    double h = L / (Nx - 1);              /* Шаг по пространству */
    double tau = CFL * h / A;             /* Шаг по времени из условия Куранта */
    double sigma = pow((A * tau / h), 2); /* Коэффициент при второй разности по x: (a*tau/h)^2 */
    double tau2 = pow(tau, 2);            /* Квадрат шага по времени для правой части */

    /* Выделяем три слоя по времени; calloc сразу обнуляет память => u^0 = u^1 = 0 и нулевые края */
    /* Выделяем три слоя по времени */
    double *up = malloc(Nx * sizeof(double)); /* Слой j - 1 (предыдущий) */
    double *uc = malloc(Nx * sizeof(double)); /* Слой j     (текущий) */
    double *un = malloc(Nx * sizeof(double)); /* Слой j + 1 (новый) */

    if (!up || !uc || !un)
    {
        fprintf(stderr, "out of memory\n");
        free(up);
        free(uc);
        free(un);
        return 1;
    }

    /* Инициализируем начальные условия: u^0 = u^1 = 0 */
    memset(up, 0, Nx * sizeof(double));
    memset(uc, 0, Nx * sizeof(double));
    memset(un, 0, Nx * sizeof(double));

    /* Замеряем время выполнения только самого расчётного цикла */
    double t0 = now();
    for (long j = 1; j < Nt; j++)
    {
        double t = j * tau; /* Текущий момент времени */

        /* Обновляем только внутренние узлы [1 .. Nx-2]; границы i=0 и i=Nx-1 остаются равными 0 */
        for (long i = 1; i < Nx - 1; i++)
        {
            double x = i * h; /* Координата i-го узла */
            un[i] = 2.0 * uc[i] - up[i] + sigma * (uc[i + 1] - 2.0 * uc[i] + uc[i - 1]) + tau2 * x * t;
        }

        /* Циклический сдвиг указателей слоёв без копирования массивов в памяти */
        double *tmp = up;
        up = uc;
        uc = un;
        un = tmp;
    }
    double t1 = now();

    /* Если задан путь out.bin, сохраняем финальный слой uc как массив double (float64) */
    if (out)
    {
        FILE *f = fopen(out, "wb");
        if (!f)
        {
            perror("fopen");
            free(up);
            free(uc);
            free(un);
            return 1;
        }
        fwrite(uc, sizeof(double), Nx, f);
        fclose(f);
    }

    /* Выводим затраченное на расчёт время */
    printf("time=%.6f\n", t1 - t0);

    /* Освобождаем выделенную динамическую память */
    free(up);
    free(uc);
    free(un);
    return 0;
}