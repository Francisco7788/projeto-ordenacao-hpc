#!/usr/bin/env bash
# experimentos_mpi.sh — bateria da versao hibrida MPI + OpenMP
# Uso: ./experimentos_mpi.sh <bin_hibrido> [saida.csv]
#   Ex.: ./experimentos_mpi.sh ./merge_sort_mpi resultados_mpi.csv
# Env opcionais (padroes abaixo):
#   REPS=3                 repeticoes por combinacao (grava TODAS; agregue
#                          com mediana/min no analisar_openmp.py, igual aos
#                          experimentos OpenMP)
#   P_LIST="1 2 4 8"       processos MPI
#   T_LIST="1 2 4"        threads OpenMP POR PROCESSO
#   N_LIST="1000000 10000000 100000000"
#   CENARIOS="aleatorio quase inverso"
# No NPAD: rodar DENTRO de um job SLURM (job_experimentos.sbatch), com a
# alocacao dimensionada para max(P)*max(T) nucleos (8x4 = 32 acima).
# Nao usamos --oversubscribe de proposito: se uma combinacao nao couber na
# alocacao, o mpirun falha alto — muito melhor que "funcionar" medindo
# tempo com troca de contexto. Rodar no no de login (service0) serve
# apenas como smoke test; numeros para o relatorio vem do job.
# A coluna threads do CSV ja traz P*T (total de trabalhadores).
set -euo pipefail
BIN_MPI="${1:?caminho do binario hibrido}"
OUT="${2:-resultados_mpi.csv}"
REPS="${REPS:-3}"
P_LIST="${P_LIST:-1 2 4 8}"
T_LIST="${T_LIST:-1 2 4}"
N_LIST="${N_LIST:-1000000 10000000 100000000}"
CENARIOS="${CENARIOS:-aleatorio quase inverso}"

export OMP_DYNAMIC=FALSE OMP_PROC_BIND=close OMP_PLACES=cores

{ date; hostname
  echo "SLURM_JOB_ID=${SLURM_JOB_ID:-fora do SLURM (no de login?)}"
  echo "nos=${SLURM_JOB_NODELIST:-?}  cpus_por_task=${SLURM_CPUS_PER_TASK:-?}"
  lscpu; echo; mpirun --version | head -n1; } > "${OUT%.csv}_ambiente.log" 2>&1

echo "versao,algoritmo,cenario,n,threads,tempo_segundos,correto" > "$OUT"
for cen in $CENARIOS; do
  for n in $N_LIST; do
    for p in $P_LIST; do
      for t in $T_LIST; do
        for r in $(seq 1 "$REPS"); do
          # --mca btl ^openib: silencia o aviso falso do openib no NPAD
          # (InfiniBand sem porta ativa no no de login); em job mono-no a
          # comunicacao e por memoria compartilhada de qualquer forma.
          OMP_NUM_THREADS=$t mpirun --mca btl "^openib" -np "$p" "$BIN_MPI" "$n" "$cen" \
            | tail -n +2 >> "$OUT"
        done
      done
    done
  done
done

if grep -q ',ERRO' "$OUT"; then
  echo "FALHA DE CORRETUDE detectada em $OUT" >&2; exit 2
fi
echo "Concluido: $OUT"
