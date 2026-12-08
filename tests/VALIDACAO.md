# Validação realizada no ambiente local

- GCC 14.2.0: compilação da versão OpenMP (modo host-test) e do gerador: OK.
- Algoritmo compartilhado: comparação exata com std::sort em 1.025 tamanhos (1 a 1.025), com duplicatas e valores negativos: OK.
- OpenMP host-test: os três cenários em 100.003 e 1.000.000 elementos, seed 42, quatro threads CPU: saída válida em todos.
- Execução sem autorização de fallback, sem GPU disponível: rejeitada, como esperado.
- Gerador binário: permutação de 1.003 inteiros verificada.
- Análise Python: cálculo de speedup, transferência percentual, eficiência fraca e ausência de eficiência CPU para GPU verificados com dados artificiais temporários usados apenas para teste de software (não incluídos no pacote).
- Sintaxe Python e Bash: verificada.

Não foram realizados: compilação CUDA, compilação do backend OpenMP NVPTX/NVIDIA, execução em GPU real, coleta de desempenho no NPAD, execução dos códigos de CPU/MPI do grupo. Os tempos de host-test não são resultados de GPU e não foram incluídos.
