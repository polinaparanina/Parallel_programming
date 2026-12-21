"""Набор тестов корректности.

  1) эталон (numpy) против аналитического решения: ошибка должна убывать при сгущении сетки;
  2) каждая реализация против эталона при разном числе потоков/процессов
     (включая нечётные и случаи, когда Nx не делится на p).

Запуск из корня проекта:  python3 tests/run_tests.py
Команда запуска MPI задаётся переменной MPIRUN (по умолчанию "mpirun --oversubscribe") использовать openmpi?.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "ref"))
import wave_ref  # noqa: E402

MPIRUN = os.environ.get("MPIRUN", "mpirun --openmpi").split()
TOL = 1e-10                                   # допуск "параллельное vs эталон"
CASES = [(8, 30), (37, 50), (50, 100), (101, 200), (200, 300)]   # (Nx, Nt)
PROCS = [1, 2, 3, 4, 7]


def exe(*parts):
    return os.path.join(ROOT, *parts)


def cmd_seq(Nx, Nt, p, out):
    return [exe("seq", "wave_seq"), str(Nx), str(Nt), out] if p == 1 else None


def cmd_omp(Nx, Nt, p, out):
    return [exe("omp", "wave_omp"), str(Nx), str(Nt), out]


def cmd_pth(Nx, Nt, p, out):
    return [exe("pthreads", "wave_pth"), str(Nx), str(Nt), str(p), out]


def cmd_mpi_c(Nx, Nt, p, out):
    if p > Nx:
        return None
    return MPIRUN + ["-n", str(p), exe("mpi_c", "wave_mpi"), str(Nx), str(Nt), out]


def cmd_mpi_py(Nx, Nt, p, out):
    if p > Nx:
        return None
    return MPIRUN + ["-n", str(p), sys.executable, exe("mpi_py", "wave_mpi.py"),
                     str(Nx), str(Nt), out]


IMPLS = {
    "seq":    (cmd_seq,    exe("seq", "wave_seq")),
    "omp":    (cmd_omp,    exe("omp", "wave_omp")),
    "pthr":   (cmd_pth,    exe("pthreads", "wave_pth")),
    "mpi_c":  (cmd_mpi_c,  exe("mpi_c", "wave_mpi")),
    "mpi_py": (cmd_mpi_py, exe("mpi_py", "wave_mpi.py")),
}


def available(name, path):
    if not os.path.exists(path):
        return f"нет файла {path}"
    if name.startswith("mpi") and shutil.which(MPIRUN[0]) is None:
        return f"нет {MPIRUN[0]}"
    if name == "mpi_py":
        try:
            import mpi4py  # noqa: F401
        except ImportError:
            return "нет mpi4py"
    return None


def test_reference_vs_analytic():
    print("=== Тест 1: сравнение эталона с аналитическим решением ===")
    errs = []
    for Nx in (26, 51, 101, 201, 401):
        h, tau = wave_ref.grid(Nx)
        Nt = int(round(1.0 / tau))
        x, u, T = wave_ref.solve(Nx, Nt)
        err = np.max(np.abs(u - wave_ref.analytic(x, T)))
        errs.append(err)
        print(f"  Nx={Nx:4d}  Nt={Nt:4d}  max|err|={err:.3e}")
    ok = all(b < a for a, b in zip(errs, errs[1:]))
    print("  PASS (ошибка убывает)" if ok else "  FAIL (ошибка не убывает)")
    return ok


def test_impls():
    print("=== Тест 2: сравнение реализаций с эталоном (допуск %.0e) ===" % TOL)
    all_ok = True
    tmp = tempfile.mkdtemp()
    refs = {c: wave_ref.solve(*c)[1] for c in CASES}
    for name, (mk, path) in IMPLS.items():
        why = available(name, path)
        if why:
            print(f"  [{name}] SKIP: {why}")
            continue
        n_run = n_bad = 0
        worst = 0.0
        for (Nx, Nt) in CASES:
            for p in PROCS:
                out = os.path.join(tmp, "out.bin")
                if os.path.exists(out):
                    os.remove(out)
                cmd = mk(Nx, Nt, p, out)
                if cmd is None:
                    continue
                env = dict(os.environ, OMP_NUM_THREADS=str(p))
                res = subprocess.run(cmd, capture_output=True, text=True, env=env)
                n_run += 1
                if res.returncode != 0 or not os.path.exists(out):
                    n_bad += 1
                    print(f"  [{name}] FAIL Nx={Nx} Nt={Nt} p={p}: код {res.returncode} {res.stderr.strip()[:200]}")
                    continue
                u = np.fromfile(out, dtype=np.float64)
                err = np.max(np.abs(u - refs[(Nx, Nt)])) if u.shape == refs[(Nx, Nt)].shape else np.inf
                worst = max(worst, err)
                if not err < TOL:
                    n_bad += 1
                    print(f"  [{name}] FAIL Nx={Nx} Nt={Nt} p={p}: max|diff|={err:.3e}")
        status = "PASS" if n_bad == 0 else "FAIL"
        print(f"  [{name}] {status}: {n_run - n_bad}/{n_run} запусков, худшее отклонение {worst:.2e}")
        all_ok &= (n_bad == 0)
    shutil.rmtree(tmp, ignore_errors=True)
    return all_ok


if __name__ == "__main__":
    ok1 = test_reference_vs_analytic()
    ok2 = test_impls()
    sys.exit(0 if (ok1 and ok2) else 1)
