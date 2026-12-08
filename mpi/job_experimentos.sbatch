#!/bin/bash
#SBATCH --job-name=ordenacao_mpi  # nome que aparece na fila (squeue)
#SBATCH --partition=amd-512        # particao de CPU (confira com: sinfo)
#SBATCH --nodes=1                  # 1 no so: job mono-no, comunicacao por shm
#SBATCH --ntasks=8                  # maximo de processos MPI da bateria (P max)
#SBATCH --cpus-per-task=4          # maximo de threads por processo (T max)
#SBATCH --hint=compute_bound        # 1 cpu por nucleo FISICO (sem hyperthread)
#SBATCH --mem=8G                    # rank 0 usa ~1,2 GB com n = 10^8
#SBATCH --time=0-1:00              # formato dias-horas:minutos
#SBATCH --output=slurm-%x-%j.out   # vira slurm-ordenacao_mpi-<ID>.out
# Dica: para medir sem vizinhos no no, descomente a linha abaixo
# #SBATCH --exclusive

set -euo pipefail
cd "$SLURM_SUBMIT_DIR"   # diretorio de onde o sbatch foi dado

echo "== job $SLURM_JOB_ID no(s) $SLURM_JOB_NODELIST =="

# ---- compilacao (2 s; garante binario compilado no ambiente do no) ------
mpicc -O2 -Wall -Wextra -fopenmp -o merge_sort_mpi merge_sort_mpi.c

# ---- bateria: 4 P x 3 T x 3 n x 3 cenarios x 3 repeticoes = 324 execucoes
# Alocacao: 8 tasks x 4 cpus = 32 nucleos; toda combinacao P*T cabe neles.
export REPS=3
export P_LIST="1 2 4 8"
export T_LIST="1 2 4"
export N_LIST="1000000 10000000 100000000"
export CENARIOS="aleatorio quase inverso"

bash experimentos_mpi.sh ./merge_sort_mpi resultados_mpi_npad.csv

echo "== concluido; primeiras linhas do CSV =="
head -n 5 resultados_mpi_npad.csv
