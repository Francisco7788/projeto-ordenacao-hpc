# Metodologia experimental e análise — versão inicial

## Objetivo

Comparar a execução de algoritmos de ordenação sequenciais, paralelos em CPU e acelerados por GPU. A contribuição GPU usa o mesmo algoritmo nas duas APIs (OpenMP target e CUDA), para reduzir a influência de diferenças algorítmicas nesta comparação. As versões sequenciais O(n²) e paralelas O(n log n) ou O(n log² n) não isolam o efeito do hardware: seu speedup mede algoritmos e implementações distintos, não exclusivamente paralelização.

## Protocolo

Usar os mesmos vetores para todas as versões, semente 42, três padrões de entrada e N = 10⁶, 10⁷, 10⁸. Realizar três repetições por combinação inicialmente, idealmente cinco caso haja tempo de fila, e calcular mediana, mínimo e máximo. A execução GPU usa uma GPU por vez, alterna a ordem das duas versões e reserva memória e inicializa o contexto antes de medir. O primeiro lançamento pode ainda conter custos de inicialização/carregamento específicos do runtime; registrar esse detalhe. Executar em nó alocado, registrar modelo de CPU e GPU, memória, compiladores, versões, flags, número de nós e recursos. Evitar medir com outras tarefas concorrentes. Não misturar medições de hardware distinto.

| Experimento | N | Recursos propostos |
|---|---|---|
| Sequencial | 10⁶, 10⁷, 10⁸ quando viável | 1 CPU |
| OpenMP CPU | mesmos tamanhos | 1, 2, 4, 8, 16, 32 threads, conforme alocação |
| MPI + OpenMP | mesmos tamanhos | p total = 1, 2, 4, 8, 16, 32, especificando ranks e threads |
| OpenMP-GPU e CUDA | mesmos tamanhos | 1 GPU |
| Escalabilidade forte CPU | fixar N, por exemplo 10⁷ | p variável |
| Escalabilidade fraca CPU | N = p × 10⁶ | p variável, N/p constante |

Todos os três cenários podem ser avaliados nas grades de escalabilidade; caso o tempo seja limitado, priorizar o aleatório e indicar a redução de escopo. Recursos e números de repetições são propostas, não configurações já confirmadas.

### Limite do baseline quadrático

Executar um piloto para estimar custo, estabelecer um limite de tempo acordado (por exemplo 30 minutos por execução) e registrar `timeout` ou não executado para tamanhos inviáveis, sem preencher o CSV com tempos fictícios. A razão de tempos para esses tamanhos permanece indisponível. Pode-se acrescentar tamanhos menores (10³, 10⁴, 10⁵) para comparação real entre todas as versões. Não tratar extrapolação como medição. O baseline quadrático em 10⁸ elementos pode exigir um número de operações impraticável; essa é uma limitação da especificação original.

## Definições das métricas

- T_total: tempo de parede de todo o processamento de ordenação, sem geração dos dados, I/O de arquivos, alocação inicial ou validação. No GPU, da transferência H2D à conclusão de D2H. Em CPU/MPI incluir distribuição e agregação, quando aplicáveis.
- T_ord: tempo da fase de ordenação; GPU inclui custo de lançamento e sincronização, não é soma de eventos individuais do dispositivo.
- T_H2D, T_D2H: tempo das transferências CPU→GPU e GPU→CPU, medidos por relógio de parede.
- Transferência (%) = 100 × (T_H2D + T_D2H)/T_total.
- T_mergeMPI: tempo da fase global de combinação (comunicação e computação); percentual = 100 × T_mergeMPI/T_total. Comunicação pura exige instrumentação adicional pelo integrante MPI, por exemplo medir operações MPI e relatar o caminho crítico separadamente.
- Speedup de referência = T_sequencial(N)/T_versão(N), mesma entrada. Definir o algoritmo baseline explicitamente; o script usa insertion por padrão.
- Eficiência relativa ao baseline CPU = speedup/p. Como algoritmos podem ser diferentes, não confundir com eficiência de paralelização. Pode superar 100%.
- Escalabilidade forte: mesmo algoritmo, N fixo, S_p = T_1(N)/T_p(N), E_p = S_p/p.
- Escalabilidade fraca: N/p fixo, E_fraca = T_1(N_0)/T_p(p × N_0).
- GPU: comparar tempos, speedup contra CPU quando existir, taxa de elementos/s (N/T_total) e percentual de transferência. Não interpretar p=1 GPU como uma CPU ou uma única thread; não calcular eficiência CPU para GPU.

Os scripts resumem medianas por fase; percentuais são razões entre medianas, não médias dos percentuais individuais. Com três amostras, mínimo/máximo evidenciam dispersão mas não sustentam inferência estatística forte. Para escala forte/fraca, manter o mesmo algoritmo, hardware e política de recursos, e registrar a configuração dos processos/threads.

## Análise técnica preliminar (hipóteses, não resultados)

Espera-se que a divisão do vetor e o merge paralelo explorem o paralelismo da GPU. A ordenação local possui maior trabalho nos blocos aleatórios/inversos do que em blocos quase ordenados. A fase global tem número de rodadas determinado por N, independentemente da ordem inicial, embora as buscas e acessos à memória possam variar. CUDA permite configurar explicitamente a grade; OpenMP depende do runtime para distribuir tarefas. A transferência de dados e os lançamentos de kernels podem reduzir os ganhos para tamanhos menores. Não se pode afirmar qual versão é mais rápida antes de executar os experimentos.

## Análise final a completar com medições

1. Comparar a mediana de T_total para cada algoritmo, N e cenário. Indicar diferenças entre algoritmo e tecnologia.
2. Comparar OpenMP-GPU e CUDA, incluindo T_ord, H2D, D2H e proporção de transferências. Explicar diferenças com base nas medidas, não apenas na API.
3. Calcular speedup e eficiência onde houver referência válida; apontar ausências/timeout.
4. Plotar T_total × N (preferencialmente log-log), speedup forte × p e eficiência forte/fraca × p para CPU. Comparar percentuais de transferência e de merge global.
5. Discutir o impacto do padrão de entrada e o custo de comunicação MPI. Reportar hardware, dispersão, configurações e limites.

Não há valores ou conclusão experimental nesta versão, pois ainda faltam execuções em GPU e os arquivos dos outros integrantes.
