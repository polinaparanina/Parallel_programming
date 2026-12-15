CC      = gcc
MPICC   = mpicc
CFLAGS  = -O2 -std=gnu11 -Wall -Wextra

all: seq/wave_seq omp/wave_omp pthreads/wave_pth mpi_c/wave_mpi

seq/wave_seq: seq/wave_seq.c
	$(CC) $(CFLAGS) -o $@ $<

omp/wave_omp: omp/wave_omp.c
	$(CC) $(CFLAGS) -fopenmp -o $@ $<

pthreads/wave_pth: pthreads/wave_pth.c
	$(CC) $(CFLAGS) -pthread -o $@ $<

mpi_c/wave_mpi: mpi_c/wave_mpi.c
	$(MPICC) $(CFLAGS) -o $@ $<

clean:
	rm -f seq/wave_seq omp/wave_omp pthreads/wave_pth mpi_c/wave_mpi

.PHONY: all clean
