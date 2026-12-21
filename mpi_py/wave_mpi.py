"""Версия Python + MPI (mpi4py + numpy).

Запуск:  mpirun -n P python3 wave_mpi.py Nx Nt [out.bin]

Логика та же, что в C-версии: блочное разбиение, гало-ячейки, Sendrecv.
Цикл по узлам векторизован срезами numpy.
"""
import sys
import numpy as np
from mpi4py import MPI

L, A, SIGMA = 1.0, 1.0, 0.9

comm = MPI.COMM_WORLD
rank, P = comm.Get_rank(), comm.Get_size()

if len(sys.argv) < 3:
    if rank == 0:
        print("usage: wave_mpi.py Nx Nt [out.bin]", file=sys.stderr)
    sys.exit(1)
Nx, Nt = int(sys.argv[1]), int(sys.argv[2])
out = sys.argv[3] if len(sys.argv) > 3 else None
if Nx < 3 or Nt < 1 or Nx < P:
    if rank == 0:
        print("need Nx>=3, Nt>=1 and Nx>=P", file=sys.stderr)
    sys.exit(1)

h = L / (Nx - 1)
tau = SIGMA * h / A
r = A * tau / h
s = r * r
tau2 = tau * tau

base, rem = divmod(Nx, P)
nloc = base + (1 if rank < rem else 0)
offset = rank * base + min(rank, rem)

# локальный массив: индексы 1..nloc - свои узлы, 0 и nloc+1 - гало
up = np.zeros(nloc + 2)
uc = np.zeros(nloc + 2)
un = np.zeros(nloc + 2)

left = rank - 1 if rank > 0 else MPI.PROC_NULL
right = rank + 1 if rank < P - 1 else MPI.PROC_NULL

kstart = 2 if offset == 0 else 1
kend = nloc - 1 if offset + nloc == Nx else nloc      # включительно
sl = slice(kstart, kend + 1)                           # считаемые узлы
sl_l = slice(kstart - 1, kend)                         # их левые соседи
sl_r = slice(kstart + 1, kend + 2)                     # их правые соседи
x = (offset + np.arange(kstart, kend + 1) - 1) * h     # глобальные координаты

comm.Barrier()
t0 = MPI.Wtime()
for j in range(1, Nt):
    t = j * tau
    comm.Sendrecv(sendbuf=uc[1:2], dest=left, sendtag=0,
                  recvbuf=uc[nloc + 1:nloc + 2], source=right, recvtag=0)
    comm.Sendrecv(sendbuf=uc[nloc:nloc + 1], dest=right, sendtag=1,
                  recvbuf=uc[0:1], source=left, recvtag=1)
    un[sl] = (2 * uc[sl] - up[sl]
              + s * (uc[sl_r] - 2 * uc[sl] + uc[sl_l])
              + tau2 * x * t)
    up, uc, un = uc, un, up
t1 = MPI.Wtime()
tmax = comm.reduce(t1 - t0, op=MPI.MAX, root=0)

if out:
    mine = np.ascontiguousarray(uc[1:nloc + 1])
    if rank == 0:
        counts = [base + (1 if q < rem else 0) for q in range(P)]
        displs = [q * base + min(q, rem) for q in range(P)]
        full = np.empty(Nx)
        comm.Gatherv(mine, [full, counts, displs, MPI.DOUBLE], root=0)
        full.tofile(out)
    else:
        comm.Gatherv(mine, None, root=0)

if rank == 0:
    print(f"procs={P}")
    print(f"time={tmax:.6f}")
