#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
make
mkdir -p resultados
ARQUIVO="resultados/tempos_$(date +%Y%m%d_%H%M%S).csv"
echo 'algoritmo,cenario,n,tempo_segundos,correto,rodada' > "$ARQUIVO"
for n in 1000 5000 10000; do
  for cenario in aleatorio quase inverso; do
    for rodada in 1 2 3; do
      ./ordenacao_sequencial "$n" "$cenario" | tail -n +2 | awk -F, -v r="$rodada" 'BEGIN{OFS=","} {print $1,$2,$3,$4,$5,r}' >> "$ARQUIVO"
    done
  done
done
echo "Resultados gravados em: $ARQUIVO"
