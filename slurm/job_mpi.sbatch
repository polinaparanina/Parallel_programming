#!/bin/bash
#SBATCH --job-name=wave_mpi
#SBATCH --partition=tornado-k40
#SBATCH --nodes=4
#SBATCH --cpus-per-task=2
#SBATCH --ntasks-per-node=28
#SBATCH --exclusive
#SBATCH --time=03:00:00
#SBATCH --output=results/mpi_%j.log
#SBATCH --error=results/mpi_%j.err

module load compiler/gcc/11.2.0 mpi/openmpi/4.1.6/gcc/11 python/3.11
set -e
cd "$SLURM_SUBMIT_DIR"
mkdir -p results/$SLURM_JOB_ID
{ date; hostname; echo "JOB=$SLURM_JOB_ID NODES=$SLURM_JOB_NODELIST"; lscpu; module list 2>&1; gcc --version | head -1; mpicc --version 2>&1 | head -1; python3 --version; } > results/$SLURM_JOB_ID/env.txt 2>&1
make -B mpi_c/wave_mpi CFLAGS="-O2 -std=gnu11"
NX=${NX:-20000000}; NT=${NT:-1000}; REPS=${REPS:-3}
PYNX=${PYNX:-2000000}; PYNT=${PYNT:-500}
P_LIST=${P_LIST:-"1 2 4 8 14 21 28 42 56 70 84 96 112"}
LAUNCHER=${LAUNCHER:-"mpirun -np {p}"}
CHK=$(${LAUNCHER//\{p\}/4} ./mpi_c/wave_mpi 100000 10)
echo "$CHK"
if [ "$(echo "$CHK" | grep -c '^time=')" != 1 ] || ! echo "$CHK" | grep -qx 'procs=4'; then
  echo "ОШИБКА: MPI запущен неверно (нужен srun --mpi=pmix/pmi2 или mpirun)"; exit 1
fi
python3 scripts/bench.py mpi --nx $NX --nt $NT --py-nx $PYNX --py-nt $PYNT --reps $REPS \
        --p $P_LIST --launcher "$LAUNCHER" \
        --out results/$SLURM_JOB_ID/results.csv
python3 scripts/plot.py results/$SLURM_JOB_ID/results.csv
