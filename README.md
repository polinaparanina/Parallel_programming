# Волновое уравнение: параллельные реализации
 
Задача: 
$$u_tt = a² u_xx + x·t, 0<x<l, u(x,0)=u_t(x,0)=0, u(0,t)=u(l,t)=0 (l=a=1).$$
Явная схема, число Куранта $σ=0.9$, $τ = σh/a$, время $t_j = j·τ.$ Три слоя по времени.
 
Параметры: `Nx` - число узлов, `Nt` - число шагов (T = Nt·τ).
Каждая программа печатает `time=<секунды>` (только счёт, без ввода-вывода)
и, если указан файл, пишет u на последнем слое (Nx значений float64).
 
## Сборка
    make            # нужны gcc с OpenMP и mpicc
 
## Запуск
    ./seq/wave_seq Nx Nt [out.bin]
    OMP_NUM_THREADS=p ./omp/wave_omp Nx Nt [out.bin]
    ./pthreads/wave_pth Nx Nt p [out.bin]
    mpirun -n p ./mpi_c/wave_mpi Nx Nt [out.bin]
    mpirun -n p python3 mpi_py/wave_mpi.py Nx Nt [out.bin]
    python3 ref/wave_ref.py Nx Nt [out.bin]        # эталон
 
## Тесты
    python3 tests/run_tests.py
Тест 1: эталон против аналитического решения (ошибка убывает ~ в 4 раза при удвоении Nx).
Тест 2: все реализации против эталона при p = 1, 2, 3, 4, 7 и разных Nx (допуск 1e-10).
Если на машине мало ядер: `MPIRUN="mpirun --oversubscribe" python3 tests/run_tests.py`.
 