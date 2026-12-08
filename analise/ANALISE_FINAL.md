# Análise experimental de algoritmos de ordenação

**IMD1116 — Computação de Alto Desempenho | IMD/UFRN**  
**Responsável pela análise e implementações GPU:** Paulo Cesar da Rocha Ferreira Bezerra

## 1. Objetivo e desenho experimental

Comparar o desempenho das versões de ordenação do projeto, considerando tempo de execução, aceleração, eficiência, escalabilidade forte/fraca e custos de comunicação. As implementações paralelas empregam Merge Sort e organizam ordenação local, sincronização e intercalação global em superpassos BSP. Nas GPUs, blocos iniciais são ordenados independentemente e as rodadas de merge são sincronizadas entre regiões target (OpenMP) ou lançamentos de kernels (CUDA). Na CPU, OpenMP usa memória compartilhada; MPI + OpenMP distribui dados, ordena partições locais e reúne os resultados no processo raiz, que realiza o merge global.

As versões paralelas foram avaliadas com 1, 10 e 100 milhões de inteiros, nos cenários aleatório (permutação), quase ordenado (1% de trocas de elementos vizinhos) e inverso. O gerador comum usa MT19937 com semente 42. As versões de CPU receberam o gerador compartilhado e instrumentação MPI em cópias temporárias dos fontes originais, pelo script `scripts/complementar_cpu_mpi.slurm`. Não houve alteração dos códigos originais dos colegas. A metodologia permite comparar a mesma distribuição e semente; não foram registrados hashes dos vetores em cada execução.

| Versão | Configurações | Execuções |
|---|---|---:|
| OpenMP-CPU | 1, 2, 4, 8, 16 threads | 180 |
| MPI + OpenMP | 1, 2, 4, 8 processos; 1, 2, 4 threads/processo | 360 |
| OpenMP-GPU | Uma GPU, offload obrigatório | 27 |
| CUDA | Uma GPU | 27 |
| Sequencial original | Bubble, Selection e Insertion Sort; 1, 5 e 10 mil elementos | 81 |

As 594 medições paralelas (incluindo 81 medições de escalabilidade fraca na CPU) e as 81 sequenciais apresentaram indicação de resultado correto. Cada grupo tem três repetições; os seis testes piloto de GPU não integram a análise final. Total analisado: 675 medições. A mediana é a medida central em todo o relatório; os CSVs consolidados também incluem mínimo e máximo. A opção pela mediana reduz a influência de valores extremos, mas três repetições não são suficientes para inferência estatística robusta.

### Ambiente

- GPU: NPAD, job 2320133, partição `gpu-4-a100`, NVIDIA A100-SXM4 de 80 GB, CUDA 12.6, NVIDIA HPC SDK 24.11. O modelo foi confirmado no arquivo `resultados/ambiente-2320133.txt`. O job utilizou uma GPU e um nó.
- CPU: NPAD, job 2322031, partição `amd-512`, um nó (`r2n05`), GCC 14.2.0 e OpenMPI 5.0.10 conforme script de submissão. O arquivo `ambiente.txt` gerado pelo job complementar não foi enviado junto aos CSVs analisados; o modelo exato do processador deve ser conferido nele antes de atribuir resultados a um modelo específico.
- Escalabilidade MPI: medidas dentro de um único nó. Não se avaliou comunicação entre nós por rede.
- O tempo de GPU inclui H2D, ordenação e D2H, excluindo geração, validação e alocação inicial. O tempo de OpenMP-CPU mede a ordenação, e o MPI mede o makespan da região paralela (distribuição, ordenação local, coleta e agregação). Os limites dos cronômetros e as arquiteturas diferem; não são tempos completos de aplicação, nem medidas de energia.

## 2. Comparação dos tempos

Tempos medianos em milissegundos. Para cada versão CPU, selecionou-se a menor mediana entre as configurações testadas, não uma configuração previamente fixada. As configurações estão registradas em `comparacao_geral.csv`.

| N | Cenário | OpenMP-CPU | MPI + OpenMP | OpenMP-GPU | CUDA |
|---:|---|---:|---:|---:|---:|
| 1.000.000 | Aleatório | 7,273 | 19,210 | 1,475 | 1,643 |
| 1.000.000 | Quase ordenado | 2,702 | 6,089 | 1,181 | 1,299 |
| 1.000.000 | Inverso | 2,669 | 6,636 | 1,709 | 1,924 |
| 10.000.000 | Aleatório | 73,450 | 187,087 | 13,816 | 13,605 |
| 10.000.000 | Quase ordenado | 24,698 | 63,595 | 11,312 | 11,083 |
| 10.000.000 | Inverso | 25,811 | 67,764 | 16,560 | 17,091 |
| 100.000.000 | Aleatório | 841,008 | 1.998,672 | 140,228 | 139,475 |
| 100.000.000 | Quase ordenado | 276,669 | 671,177 | 111,374 | 108,258 |
| 100.000.000 | Inverso | 295,853 | 489,740 | 167,727 | 167,563 |

![Tempos de execução](graficos/01_tempos.png)

As duas versões GPU superaram as duas CPU em todas as combinações observadas. Para 100 milhões de elementos aleatórios, CUDA obteve 139,475 ms contra 841,008 ms do melhor OpenMP-CPU (16 threads), uma razão de aproximadamente 6,03. Frente ao melhor MPI + OpenMP (4 processos × 4 threads), a razão foi de 14,33. O ganho observado é combinado: algoritmo, implementação, arquitetura e configuração de hardware. Não é uma medida isolada de qualidade de compilador.

OpenMP-GPU teve a menor mediana em quatro combinações, CUDA em cinco. No maior tamanho, CUDA apresentou a menor mediana nos três cenários, porém a diferença relativa ao menor tempo foi inferior a 3%. Isso não demonstra superioridade estatística geral. A análise preliminar anterior utilizava média aritmética (com resultado de cinco vitórias para OpenMP-GPU); a diferença no cenário inverso de 100 milhões decorre da escolha da medida central, não de novas execuções.

## 3. Speedup e eficiência (escalabilidade forte)

Para cada versão CPU, com tamanho e cenário fixos:

- Speedup: S(p) = T(1)/T(p).
- Eficiência forte: E(p) = S(p)/p, expressa em porcentagem.
- Em OpenMP, p é o número de threads; em MPI + OpenMP, p é o produto de processos por threads por processo. O MPI usa sua própria referência 1 × 1, que inclui distribuição e coleta, enquanto OpenMP usa a ordenação com uma thread.

Para comparar as quatro versões paralelas entre si, adotamos adicionalmente a mesma referência de Merge Sort OpenMP-CPU com uma thread: A = T_CPU(1)/T_versão. Para GPU, essa razão é aceleração entre plataformas, não eficiência por núcleo; não se divide o ganho pelo número de GPUs ou por um número arbitrário de CUDA cores. A referência não substitui uma comparação medida contra os algoritmos quadráticos originais.

### Melhor configuração CPU para 100 milhões

| Cenário | OpenMP threads | Speedup OpenMP | Eficiência | MPI processos × threads | Speedup MPI | Eficiência |
|---|---:|---:|---:|---|---:|---:|
| Aleatório | 16 | 15,68 | 98,00% | 4 × 4 | 6,59 | 41,19% |
| Quase ordenado | 16 | 8,73 | 54,56% | 8 × 4 | 4,02 | 12,58% |
| Inverso | 16 | 9,35 | 58,44% | 8 × 4 | 6,26 | 19,56% |

![Speedup forte](graficos/02_speedup_forte.png)

![Eficiência forte](graficos/03_eficiencia_forte.png)

A versão OpenMP apresentou seu melhor tempo com 16 threads nas nove combinações. Para 100 milhões de elementos aleatórios, alcançou speedup de 15,68 e eficiência de 98,00%; para quase ordenados, 8,73 e 54,56%. Isso sugere maior benefício relativo do paralelismo quando a ordenação local exige mais trabalho. O MPI teve ganhos menores e dependentes da configuração. Para o cenário aleatório de 100 milhões, 4 × 4 trabalhadores foi mais rápido que 8 × 4, mesmo com metade dos trabalhadores. A agregação no processo raiz limita o aproveitamento de processos adicionais.

### Aceleração das GPUs frente à CPU com uma thread

| N | Cenário | OpenMP-GPU | CUDA |
|---:|---|---:|---:|
| 1.000.000 | Aleatório | 66,95× | 60,08× |
| 1.000.000 | Quase ordenado | 16,11× | 14,64× |
| 1.000.000 | Inverso | 12,69× | 11,27× |
| 10.000.000 | Aleatório | 83,47× | 84,77× |
| 10.000.000 | Quase ordenado | 18,74× | 19,13× |
| 10.000.000 | Inverso | 14,65× | 14,20× |
| 100.000.000 | Aleatório | 94,04× | 94,55× |
| 100.000.000 | Quase ordenado | 21,69× | 22,31× |
| 100.000.000 | Inverso | 16,49× | 16,51× |

## 4. Escalabilidade fraca

Na CPU, aumentou-se o vetor proporcionalmente aos trabalhadores, mantendo um milhão de elementos por trabalhador. A eficiência fraca é E_f(p) = T(1, N₀)/T(p, p·N₀). MPI foi avaliado com uma thread por processo nessa grade. O custo de Merge Sort também cresce com o logaritmo do tamanho total; eficiência de 100% é uma referência ideal, não uma obrigação teórica para esse problema.

| Cenário | OpenMP 8 threads | OpenMP 16 threads | MPI 8 processos × 1 thread |
|---|---:|---:|---:|
| Aleatório | 84,97% | 81,05% | 42,94% |
| Quase ordenado | 61,90% | 42,49% | 32,69% |
| Inverso | 66,03% | 46,23% | 38,31% |

![Escalabilidade fraca](graficos/04_escala_fraca.png)

OpenMP manteve melhor eficiência fraca que MPI nas configurações comparáveis de oito trabalhadores. A queda de eficiência com o crescimento da carga é mais pronunciada nas entradas quase ordenada e inversa, em que a comunicação, sincronização e a agregação ganham peso relativo. Para GPU, só houve uma A100 disponível por execução. A curva tempo × tamanho descreve crescimento da carga em um dispositivo, não escalabilidade forte/fraca em função do número de GPUs. Não houve teste multi-GPU.

## 5. Transferência CPU–GPU

O custo é medido pela soma dos tempos host→device e device→host. Para cada execução calculamos 100 × (H2D + D2H)/T_total e depois a mediana dessas parcelas. As medianas individuais das fases não necessariamente somam a mediana do total.

| Cenário (100 milhões) | Versão | H2D (ms) | D2H (ms) | Ordenação (ms) | Transferência (%) |
|---|---|---:|---:|---:|---:|
| Aleatório | OpenMP-GPU | 30,51 | 34,81 | 74,97 | 46,58% |
| Aleatório | CUDA | 30,06 | 34,87 | 74,58 | 46,53% |
| Quase ordenado | OpenMP-GPU | 30,29 | 35,57 | 44,47 | 58,97% |
| Quase ordenado | CUDA | 29,99 | 34,58 | 43,41 | 59,91% |
| Inverso | OpenMP-GPU | 30,30 | 36,61 | 100,32 | 39,88% |
| Inverso | CUDA | 29,98 | 35,09 | 102,56 | 38,83% |

![Transferências](graficos/05_transferencias_gpu.png)

As transferências representam aproximadamente 39% a 60% do tempo total no maior vetor. No cenário quase ordenado, a ordenação é mais rápida, mas as cópias permanecem necessárias, tornando-se a maior parcela do tempo. Reutilizar os dados residentes na GPU em aplicações com múltiplas etapas poderia reduzir esse custo; isso não foi medido neste trabalho.

## 6. Comunicação e merge global MPI

A instrumentação mede a duração de `MPI_Scatterv`, `MPI_Gatherv` e merge global no processo raiz. As porcentagens são medianas das razões por execução. Scatter e gather incluem eventuais esperas/sincronização, não apenas transporte de dados. O merge global é custo de agregação computacional no root, não deve ser confundido com comunicação de rede. O makespan é o maior tempo entre processos, por isso as parcelas do root são indicativas e não uma decomposição exata do tempo de todos os ranks.

| Cenário aleatório, 100 milhões | Mediana total (s) | Comunicação scatter+gather (%) | Merge global (%) |
|---|---:|---:|---:|
| 1 × 4 | 3,356 | 2,61% | 0,00% |
| 2 × 4 | 2,360 | 9,80% | 22,39% |
| 4 × 4 | 1,999 | 12,19% | 49,26% |
| 8 × 4 | 2,048 | 11,35% | 70,93% |

![Overhead MPI](graficos/06_overhead_mpi.png)

O merge global cresce de aproximadamente 0% com um processo para 70,93% do tempo com oito processos e quatro threads por processo na entrada aleatória de 100 milhões. Isso ajuda a explicar por que 32 trabalhadores não superaram 16 nessa configuração. Para os cenários quase ordenado e inverso, com 8 × 4, o merge ocupou respectivamente 49,88% e 55,27%. Um merge distribuído em árvore entre ranks, em vez da agregação concentrada no root, é uma possibilidade de trabalho futuro, sem ganho presumido ou medido aqui.

## 7. Algoritmos sequenciais originais

O CSV `tempos_20261207_204524.csv` contém 81 medições de Bubble, Selection e Insertion Sort em 1.000, 5.000 e 10.000 elementos. O gerador original usa outra semente e outras regras de construção das entradas. Portanto, seus resultados são apresentados separadamente: não se divide o tempo de 10.000 elementos pelo tempo de 1 milhão para obter speedup. Os três algoritmos têm custo quadrático no pior caso; Selection Sort mantém custo quadrático mesmo em entradas quase ordenadas, enquanto Bubble com parada antecipada e Insertion Sort podem aproveitar entradas quase ordenadas. Merge Sort tem custo O(n log n). O uso de Merge Sort com uma thread como referência complementar evita misturar diferenças de complexidade com ganhos de paralelismo.

Medianas em milissegundos para 10.000 elementos:

| Cenário | Bubble | Selection | Insertion |
|---|---:|---:|---:|
| Aleatório | 273,268 | 131,597 | 28,917 |
| Quase ordenado | 43,711 | 131,065 | 0,683 |
| Inverso | 342,121 | 132,663 | 56,585 |

![Sequencial](graficos/07_sequencial.png)

A análise sequencial confirma a vantagem de Insertion Sort nesses três cenários e tamanhos, especialmente no quase ordenado. Não extrapolamos seus tempos para 10⁶–10⁸ elementos nem alegamos speedup direto frente aos algoritmos quadráticos. Se for exigida comparação direta com a referência original, será necessária uma grade adicional de tamanhos comuns e entradas idênticas, ou autorização para a referência Merge Sort de uma thread.

## 8. Conclusão

Nas condições do experimento, as duas soluções para GPU apresentaram os menores tempos para todos os tamanhos e cenários quando comparadas às melhores configurações de CPU disponíveis. OpenMP-GPU e CUDA alcançaram desempenho semelhante, especialmente no maior vetor, não havendo base estatística suficiente para uma superioridade geral de uma tecnologia. OpenMP-CPU apresentou boa escalabilidade forte para entradas aleatórias. MPI + OpenMP foi limitado pelo merge global no processo raiz e pelo custo de distribuição e coleta. A análise fraca reforça a influência desses custos conforme aumenta a quantidade de trabalhadores. A transferência CPU–GPU pode consumir cerca de 60% do tempo total, indicando uma oportunidade importante de otimização.

As conclusões são limitadas ao ambiente e às configurações testadas, três repetições, uma semente, um nó por job e uma GPU. Não foi medida eficiência interna da GPU, escalabilidade multi-GPU ou comunicação entre nós. Não há extrapolação dos resultados sequenciais para tamanhos não medidos. As tabelas e os sete gráficos são reproduzíveis a partir dos CSVs originais.

## 9. Reprodução e rastreabilidade

Na raiz do repositório, com Python 3, pandas e matplotlib instalados:

```bash
python scripts/consolidar_final.py
```

Entradas: `resultados/complementar-2322031/{openmp,mpi,resumo}.csv`, `resultados/gpu-2320133.csv` e `tempos_20261207_204524.csv`. O script recalcula as medianas, confronta os 180 grupos CPU com o resumo original, valida as contagens e gera quatro CSVs consolidados e sete PNGs. Para gerar as medições complementares novamente no NPAD, o script utilizado foi `scripts/complementar_cpu_mpi.slurm`, submetido com `sbatch`. As cópias instrumentadas e o ambiente CPU foram produzidos pelo job original na mesma pasta de resultados; não estão incluídos neste pacote porque apenas três CSVs foram fornecidos. Os fontes originais e os registros de GPU estão no repositório. A análise de GPU e sequencial foi construída a partir dos registros consultados no GitHub (os valores foram transcritos para a execução local do gerador, que lê diretamente os arquivos originais quando executado no repositório).

Fontes primárias: [README do projeto](https://github.com/Francisco7788/projeto-ordenacao-hpc/blob/main/README.md), [resultados GPU](https://github.com/Francisco7788/projeto-ordenacao-hpc/blob/main/resultados/gpu-2320133.csv), [ambiente GPU](https://github.com/Francisco7788/projeto-ordenacao-hpc/blob/main/resultados/ambiente-2320133.txt), [resultados sequenciais](https://github.com/Francisco7788/projeto-ordenacao-hpc/blob/main/tempos_20261207_204524.csv), [fonte OpenMP](https://github.com/Francisco7788/projeto-ordenacao-hpc/blob/main/openmp/merge_sort_openmp.c), [fonte MPI](https://github.com/Francisco7788/projeto-ordenacao-hpc/blob/main/mpi/merge_sort_mpi.c), e CSVs do job 2322031 anexados à análise.
