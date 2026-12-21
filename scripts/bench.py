#!/usr/bin/env python3
"""Замеры масштабируемости. results/results.csv (impl,p,Nx,Nt,rep,time).

Потоки (один узел):  python3 scripts/bench.py threads --nx 20000000 --nt 1000
MPI (C и Python):    python3 scripts/bench.py mpi --nx 20000000 --nt 1000 --py-nx 2000000 --py-nt 500

Запуск MPI задаётся шаблоном --launcher (по умолчанию "mpirun -n {p}"),
под SLURM:  --launcher "srun -n {p} --cpu-bind=cores"
"""
import argparse, csv, os, re, shlex, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = lambda *p: os.path.join(ROOT, *p)


def run(cmd, env=None, expect_p=None):
    r = subprocess.run(cmd, capture_output=True, text=True, env=env)
    times = re.findall(r"^time=([0-9.eE+-]+)\s*$", r.stdout, re.M)
    if r.returncode != 0 or not times:
        sys.exit(f"FAILED: {' '.join(cmd)}\nrc={r.returncode}\n{r.stdout}\n{r.stderr}")
    if len(times) != 1:
        sys.exit(f"INVALID: {len(times)} строк, запущены независимые "
                 f"копии, не один MPI-job: {' '.join(cmd)}\n{r.stdout}")
    if expect_p is not None:
        m = re.search(r"^procs=(\d+)\s*$", r.stdout, re.M)
        if not m or int(m.group(1)) != expect_p:
            sys.exit(f"INVALID: ожидалось procs={expect_p}, получено "
                     f"{m.group(1) if m else 'нет строки procs='}: {' '.join(cmd)}\n{r.stdout}")
    return float(times[0])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("kind", choices=["threads", "mpi"])
    ap.add_argument("--nx", type=int, required=True)
    ap.add_argument("--nt", type=int, required=True)
    ap.add_argument("--py-nx", type=int, help="Nx для Python+MPI (по умолчанию = --nx)")
    ap.add_argument("--py-nt", type=int, help="Nt для Python+MPI (по умолчанию = --nt)")
    ap.add_argument("--p", type=int, nargs="+")
    ap.add_argument("--reps", type=int, default=5)
    ap.add_argument("--launcher", default="mpirun -n {p}")
    ap.add_argument("--no-python", action="store_true")
    ap.add_argument("--out", default=exe("results", "results.csv"))
    a = ap.parse_args()

    if a.p is None:
        a.p = ([1, 2, 4, 8, 12, 16, 24, 32, 40, 48] if a.kind == "threads"
               else [1, 2, 4, 8, 16, 32, 48, 56, 64, 80, 96, 112])
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    new = not os.path.exists(a.out)
    f = open(a.out, "a", newline="")
    w = csv.writer(f)
    if new:
        w.writerow(["impl", "p", "Nx", "Nt", "rep", "time"])

    def rec(impl, p, Nx, Nt, cmd, env=None, expect_p=None):
        for rep in range(a.reps):
            t = run(cmd, env, expect_p)
            w.writerow([impl, p, Nx, Nt, rep, f"{t:.6f}"]); f.flush()
            print(f"{impl:7s} p={p:3d} Nx={Nx} Nt={Nt} rep={rep} time={t:.4f}", flush=True)

    Nx, Nt = str(a.nx), str(a.nt)
    if a.kind == "threads":
        rec("seq", 1, a.nx, a.nt, [exe("seq", "wave_seq"), Nx, Nt])
        for p in a.p:
            env = dict(os.environ, OMP_NUM_THREADS=str(p), OMP_PROC_BIND="close", OMP_PLACES="cores")
            rec("omp", p, a.nx, a.nt, [exe("omp", "wave_omp"), Nx, Nt], env)
            rec("pthr", p, a.nx, a.nt, [exe("pthreads", "wave_pth"), Nx, Nt, str(p)])
    else:
        launch = lambda p: shlex.split(a.launcher.format(p=p))
        for p in a.p:
            rec("mpi_c", p, a.nx, a.nt, launch(p) + [exe("mpi_c", "wave_mpi"), Nx, Nt], expect_p=p)
        if not a.no_python:
            pnx, pnt = a.py_nx or a.nx, a.py_nt or a.nt
            for p in a.p:
                rec("mpi_py", p, pnx, pnt,
                    launch(p) + [sys.executable, exe("mpi_py", "wave_mpi.py"), str(pnx), str(pnt)], expect_p=p)


if __name__ == "__main__":
    main()
