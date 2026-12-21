# Волновое уравнение

**Вариант 16:**
$$u_{tt} = a²·u_{xx} + x t$$ 
$0<x<l$, 
$u(x,0)=u_t(x,0)=0$,
$u(0,t)=u(l,t)=0$,
$l=a=1$.


## Отчёт
[Файл с отчетом по результатам](report/report.md)

[Файл с подробным аналитическим решением](report/Аналитическое_решение_волнового_уравниния.pdf)

<!-- Явная схема, число Куранта `aτ/h = 0.9`. 
`τ = 0.9·h/a`, `t_j = j·τ`, `h = l/(Nx-1)`. Начальные слои: `u⁰=u¹=0`
(допустимо, так как `u_tt(x,0)=0`).

Параметры программ: `Nx` — число узлов, `Nt` — число шагов по времени (`T = Nt·τ`).
Каждая программа печатает `time=<секунды>` (только счёт, без ввода-вывода) и, если указан файл,
записывает `u` на последнем слое (`Nx` значений `float64`). -->

## Структура

| Каталог           | Содержимое                                                  |
| ----------------- | ----------------------------------------------------------- |
| `seq/`            | последовательная версия             |
| `omp/`            | C + OpenMP                                                  |
| `pthreads/`       | C + POSIX threads      |
| `mpi_c/`          | C + MPI     |
| `mpi_py/`         | Python + mpi4py + numpy                                     |
| `ref/`            | эталон на numpy и аналитическое решение        |
| `tests/`          | тесты корректности                                          |
| `scripts/`        | `bench.py` (замеры), `plot.py` (таблицы и графики)          |
| `slurm/`          | задания для суперкомпьютера                                 |
| `docs/CLUSTER.md` | инструкция по запуску на кластере и снятию метрик |
| `report/`         | отчёт                                                       |

## Сборка

Нужны `gcc` с поддержкой OpenMP и `mpicc`.

```
make
```

Для Python-версии: `python3`, `numpy`, `mpi4py`; для графиков `matplotlib`.

## Запуск одной программы

```
./seq/wave_seq Nx Nt [out.bin]
OMP_NUM_THREADS=p ./omp/wave_omp Nx Nt [out.bin]
./pthreads/wave_pth Nx Nt p [out.bin]
mpirun -n p ./mpi_c/wave_mpi Nx Nt [out.bin]
mpirun -n p python3 mpi_py/wave_mpi.py Nx Nt [out.bin]
python3 ref/wave_ref.py Nx Nt [out.bin]       
```

<!-- Ограничения: `Nx >= 3`, `Nt >= 1`; для MPI дополнительно `Nx >= p`.
Для OpenMP рекомендуется `OMP_PROC_BIND=close OMP_PLACES=cores`. -->

## Тесты корректности

```
python3 tests/run_tests.py
```

<!-- - Тест 1: эталон против аналитического решения. Ошибка должна убывать примерно в 4 раза при удвоении `Nx` (схема второго порядка).
- Тест 2: все реализации против эталона при `p = 1, 2, 3, 4, 7` и разных `Nx`, включая случаи, когда `Nx` не делится на `p`. Допуск `1e-10`.

Команда запуска MPI задаётся переменной `MPIRUN` (по умолчанию `mpirun --oversubscribe`):

```
MPIRUN="mpirun --oversubscribe" python3 tests/run_tests.py
MPIRUN="srun" python3 tests/run_tests.py                    
``` -->

## Запуск на суперкомпьютере 

Раздел `tornado-k40`: потоки — один узел, 1–48; MPI — 4 узла × 28 процессов, 1–112.


```
module load <gcc> <mpi> <python>      # имена: module avail
make
sbatch slurm/job_threads.sbatch       # seq, omp, pthreads: p = 1..48
sbatch slurm/job_mpi.sbatch           # mpi_c, mpi_py:      p = 1..112
```

<!-- Результаты: `results/<JOBID>/` — `results.csv` (сырые замеры), `summary.md` (таблицы),
`speedup_*.png`, `efficiency_*.png`, `env.txt` (окружение). Размеры и список `p` меняются
переменными `NX`, `NT`, `REPS`, `P_LIST` (см. `docs/CLUSTER.md`).

Метрики: время `T(p)` (медиана по повторам), ускорение `S(p)=T(1)/T(p)`, эффективность `E(p)=S(p)/p`,
для потоков дополнительно `T_seq/T(p)`. -->
