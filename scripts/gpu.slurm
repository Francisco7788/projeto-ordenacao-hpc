#!/bin/bash
#SBATCH --job-name=ordenacao-gpu
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=4
#SBATCH --gres=gpu:1
#SBATCH --mem=8G
#SBATCH --time=02:00:00
#SBATCH --output=ordenacao-gpu-%j.out
# Informar a partição no sbatch. Execute da raiz do repositório.
set -euo pipefail
cd "${SLURM_SUBMIT_DIR:?}"
export OMP_TARGET_OFFLOAD=MANDATORY
unset HPC_ALLOW_HOST
mkdir -p resultados
{
  date -Is; hostname; nvidia-smi; lscpu; module list 2>&1 || true
  git rev-parse HEAD 2>/dev/null || true
  command -v nvcc >/dev/null && nvcc --version || true
  command -v nvc++ >/dev/null && nvc++ --version || true
  g++ --version || true
} > "resultados/ambiente-${SLURM_JOB_ID}.txt" 2>&1
# Argumentos opcionais: --n 1000000 --repeticoes 1, por exemplo.
python3 scripts/experimentos.py --saida "resultados/gpu-${SLURM_JOB_ID}.csv" "$@"
