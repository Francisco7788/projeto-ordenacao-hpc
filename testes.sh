#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
make
for n in 1 2 3 10 100 1000; do
  for cenario in aleatorio quase inverso; do
    saida="$(./ordenacao_sequencial "$n" "$cenario")"
    linhas="$(printf '%s\n' "$saida" | tail -n +2 | wc -l)"
    if [[ "$linhas" -ne 3 ]] || printf '%s\n' "$saida" | tail -n +2 | grep -v ',OK$' >/dev/null; then
      echo "FALHA: n=$n cenario=$cenario"
      exit 1
    fi
  done
done
if ./ordenacao_sequencial 0 aleatorio >/dev/null 2>&1; then echo 'FALHA: entrada zero aceita'; exit 1; fi
if ./ordenacao_sequencial 10 inexistente >/dev/null 2>&1; then echo 'FALHA: cenario invalido aceito'; exit 1; fi
echo 'OK: 54 ordenacoes corretas e 2 entradas invalidas rejeitadas.'
