#!/bin/bash
#SBATCH --job-name=wave_threads
#SBATCH --partition=tornado-k40
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=48
#SBATCH --exclusive
#SBATCH --time=02:00:00
#SBATCH --output=results/threads_%j.log

# module load gcc               # если gcc с OpenMP не в PATH: `module avail`
set -e
cd "$SLURM_SUBMIT_DIR"
mkdir -p results/$SLURM_JOB_ID
make -B seq/wave_seq omp/wave_omp pthreads/wave_pth CFLAGS="-O2 -std=gnu11"
NX=${NX:-20000000}; NT=${NT:-1000}; REPS=${REPS:-5}
P_LIST=${P_LIST:-"1 2 4 8 12 16 20 24 28 32 36 40 44 48"}
python3 scripts/bench.py threads --nx $NX --nt $NT --reps $REPS --p $P_LIST \
        --out results/$SLURM_JOB_ID/results.csv
python3 scripts/plot.py results/$SLURM_JOB_ID/results.csv
