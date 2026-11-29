# Análise de Desempenho de Ordenação

Projeto da 3ª unidade da disciplina **IMD1116 — Computação de Alto Desempenho** (IMD/UFRN), ministrada pela professora Carla Santana.

Análise de desempenho de algoritmos de ordenação em versões sequenciais e paralelas, estruturada no modelo BSP (Bulk Synchronous Parallel): particionamento do vetor entre processos, ordenação local independente em cada iteração de trabalho e agregação (merge) global com sincronização.

## Integrantes e divisão de tarefas

| Integrante | Responsabilidade |
| --- | --- |
| Gustavo Quezado Gurgel Magalhães | Implementação dos algoritmos de ordenação sequenciais (Bubble Sort, Selection Sort e Insertion Sort), utilizados como referência para comparação de desempenho |
| Francisco Warlen Sarmento Silva | Implementação e avaliação das versões paralelas utilizando OpenMP |
| Kaio Cesar de Sousa Pinheiro | Implementação da versão híbrida MPI + OpenMP, incluindo a distribuição dos dados entre processos, ordenação local e combinação dos resultados |
| Paulo Cesar da Rocha Ferreira Bezerra | Implementações voltadas para GPU (OpenMP-GPU e CUDA), além da organização dos experimentos e da análise comparativa dos resultados |

## Versões

1. **Sequencial (baseline)** — bubble sort, selection sort e insertion sort, de custo O(n²), servem de referência de comparação
2. **OpenMP (CPU)** — ordenação local paralela com threads (merge sort/quicksort)
3. **Híbrida MPI + OpenMP (CPU)** — particionamento do vetor entre processos MPI, ordenação local com threads OpenMP e merge global via MPI
4. **OpenMP-GPU** — offload da ordenação para a GPU com OpenMP target
5. **CUDA** — kernels de ordenação executados na GPU

## Conjuntos de dados

Os experimentos utilizam conjuntos gerados sinteticamente em três cenários, com tamanhos de 10⁶ a 10⁸ elementos:

- **Aleatório** — elementos em ordem uniformemente aleatória
- **Quase ordenado** — entrada já quase em ordem crescente
- **Ordenado inversamente** — entrada em ordem decrescente

## Métricas avaliadas

- Tempo de execução
- Speedup e eficiência
- Escalabilidade forte e fraca
- Overhead de comunicação do merge global via MPI
- Custo da transferência de dados entre CPU e GPU

## Estrutura do repositório

```text
projeto-ordenacao-hpc/
├── sequencial/      # Versões sequenciais de referência (Bubble, Selection, Insertion)
├── openmp/          # Versão paralela com OpenMP (CPU)
├── mpi-openmp/      # Versão híbrida MPI + OpenMP
├── gpu/             # Versões para GPU
│   ├── openmp-gpu/  # Offload com OpenMP target
│   └── cuda/        # Kernels CUDA
├── dados/           # Gerador dos conjuntos de dados (três cenários)
└── scripts/         # Execução dos experimentos e coleta de métricas
```

## Requisitos

- GCC com suporte a OpenMP (`-fopenmp`)
- OpenMPI (`mpicc` / `mpirun`)
- NVIDIA CUDA Toolkit (`nvcc`) e uma GPU com suporte a CUDA, para as versões de GPU

## Compilação e execução

O repositório está em estrutura inicial: cada versão terá seu próprio `Makefile` na pasta indicada, e as instruções de compilação e execução serão incluídas junto com o código de cada implementação.
