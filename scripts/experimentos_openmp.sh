#!/usr/bin/env bash
# Uso: ./experimentos_openmp.sh <bin_sequencial> <bin_openmp> [saida.csv]
# Env opcionais: REPS=3 THREADS_LIST="1 2 4 8 16"
#   N_STRONG_LIST="1000000 10000000 100000000" N0_WEAK=1000000
#   CENARIOS="aleatorio quase inverso"
# Forte: n fixo, threads variam. Fraca: n = N0_WEAK * threads.
# T1 da eficiencia fraca = baseline sequencial em N0_WEAK (deve estar em N_STRONG_LIST).
set -euo pipefail
BIN_SEQ="${1:?caminho do binario sequencial}"
BIN_OMP="${2:?caminho do binario openmp}"
OUT="${3:-resultados_openmp.csv}"
REPS="${REPS:-3}"
THREADS_LIST="${THREADS_LIST:-1 2 4 8 16}"
N_STRONG_LIST="${N_STRONG_LIST:-1000000 10000000 100000000}"
N0_WEAK="${N0_WEAK:-1000000}"
CENARIOS="${CENARIOS:-aleatorio quase inverso}"

export OMP_DYNAMIC=FALSE OMP_PROC_BIND=close OMP_PLACES=cores

{ date; lscpu; echo; gcc --version | head -n1; } > "${OUT%.csv}_ambiente.log" 2>&1

echo "versao,algoritmo,cenario,n,threads,tempo_segundos,correto" > "$OUT"
for cen in $CENARIOS; do
  for n in $N_STRONG_LIST; do
    for r in $(seq 1 "$REPS"); do
      "$BIN_SEQ" "$n" "$cen" | tail -n +2 >> "$OUT"
    done
    for t in $THREADS_LIST; do
      for r in $(seq 1 "$REPS"); do
        "$BIN_OMP" "$n" "$cen" "$t" | tail -n +2 >> "$OUT"
      done
    done
  done
  for t in $THREADS_LIST; do                 # grade fraca
    n=$((N0_WEAK * t))
    for r in $(seq 1 "$REPS"); do
      "$BIN_OMP" "$n" "$cen" "$t" | tail -n +2 >> "$OUT"
    done
  done
done

if grep -q ',ERRO' "$OUT"; then
  echo "FALHA DE CORRETUDE detectada em $OUT" >&2; exit 2
fi
echo "Concluido: $OUT"
