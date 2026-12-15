#!/bin/bash
#SBATCH --job-name=wave_mpi
#SBATCH --partition=tornado-k40
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=28
#SBATCH --exclusive
#SBATCH --time=03:00:00
#SBATCH --output=results/mpi_%j.log

# module load gcc openmpi python   # имена модулей: `module avail`
# mpi4py: `pip install --user mpi4py` после загрузки модуля MPI, либо готовый модуль
set -e
cd "$SLURM_SUBMIT_DIR"
mkdir -p results/$SLURM_JOB_ID
make -B mpi_c/wave_mpi CFLAGS="-O2 -std=gnu11"
NX=${NX:-20000000}; NT=${NT:-1000}; REPS=${REPS:-3}
PYNX=${PYNX:-2000000}; PYNT=${PYNT:-500}
P_LIST=${P_LIST:-"1 2 4 8 14 21 28 42 56 70 84 98 112"}
# если srun не поднимает MPI-задачи: заменить на "mpirun -n {p}"
python3 scripts/bench.py mpi --nx $NX --nt $NT --py-nx $PYNX --py-nt $PYNT --reps $REPS \
        --p $P_LIST --launcher "srun -n {p} --cpu-bind=cores" \
        --out results/$SLURM_JOB_ID/results.csv
python3 scripts/plot.py results/$SLURM_JOB_ID/results.csv
