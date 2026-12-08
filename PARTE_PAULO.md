# Parte de Paulo — GPU e experimentos

IMD1116 — Computação de Alto Desempenho, 3ª unidade — IMD/UFRN
Paulo Cesar da Rocha Ferreira Bezerra

## 1. Conteúdo e situação

- `gpu/openmp-gpu/`: implementação C++17 com OpenMP target, Makefile.
- `gpu/cuda/`: implementação C++17 com kernels CUDA, Makefile.
- `gpu/common/`: algoritmo e gerador compartilhados pelas duas implementações.
- `dados/`: gerador independente, para compartilhar exatamente as mesmas entradas com CPU/MPI.
- `scripts/`: coleta de tempos, análise CSV e submissão Slurm.
- `tests/`: teste do algoritmo compartilhado, inclusive com duplicatas.
- `METODOLOGIA.md`: metodologia e estrutura para a análise final.

O README principal do grupo não é substituído. Não há implementações dos outros integrantes nem medições inventadas. O algoritmo e o modo de teste OpenMP em CPU foram validados localmente; as duas versões em GPU ainda precisam ser compiladas/executadas no NPAD, onde o ambiente de offload deve ser confirmado.

## 2. Algoritmo

As duas versões usam o mesmo merge sort paralelo em rodadas. O vetor é dividido em blocos independentes de 32 elementos, ordenados localmente com insertion sort. Cada rodada combina pares de segmentos ordenados, duplicando a largura. O merge é dividido em tarefas de até 8 saídas: uma busca binária (co-rank) calcula onde a tarefa começa nos dois segmentos. Assim cada tarefa escreve em posições exclusivas, sem condição de corrida. Dois buffers alternam a função de origem/destino. Não há retorno intermediário dos dados à CPU. O último trecho pode ser incompleto; N não precisa ser potência de dois.

No modelo BSP, o cálculo local ocorre em paralelo e cada rodada global só começa após a anterior terminar: regiões target síncronas no OpenMP e ordem de kernels no mesmo stream no CUDA. Uma sincronização CUDA explícita encerra a medição. A busca binária por tarefa tem custo O(log w) para segmentos de largura w; somando as rodadas, o limite de trabalho é O(n log² n), e o espaço auxiliar é O(n). Esta implementação didática não é uma afirmação de desempenho ótimo frente a bibliotecas GPU especializadas.

## 3. Preparar no NPAD

Na raiz do repositório (depois de adicionar os arquivos), consulte o ambiente:

```bash
sinfo -o '%P %G %l %a'
module avail 2>&1 | grep -Ei 'cuda|gnu|nvhpc|hpc.sdk|nvidia|clang'
```

Uma referência pública do laboratório LAPPS/UFRN informa os módulos abaixo para CUDA no NPAD. Confirme a disponibilidade na sua conta/cluster antes de usar:

```bash
module load compilers/gnu/11.2
module load libraries/cuda/12.6
nvcc --version
make -C gpu/cuda
make -C dados
```

Para OpenMP-GPU, escolha UMA opção de compilação (não é suficiente ter apenas `-fopenmp`):

**GCC com backend NVPTX instalado:**

```bash
make -C gpu/openmp-gpu clean
make -C gpu/openmp-gpu
```

**NVIDIA HPC SDK**, caso disponível: carregue o módulo identificado em `module avail` (não há nome presumido neste arquivo), verifique `nvc++ --version` e use:

```bash
make -C gpu/openmp-gpu clean
make -C gpu/openmp-gpu CXX=nvc++ OMP_FLAGS='-mp=gpu' OFFLOAD_FLAGS='' CXXFLAGS='-O3 -std=c++17'
```

Para uma GPU específica pode-se passar `ARCH=-arch=sm_70` (V100) ao Makefile CUDA, ou `ARCH=-arch=sm_80` (A100); confirme o hardware. Evite misturar bibliotecas de runtimes OpenMP incompatíveis. Se falhar, guarde a mensagem completa de compilação.

Fontes para configuração: [LAPPS/UFRN — Supercomputers](https://lappsufrn.gitlab.io/mamute/dev/dev/supercomputers/) e [NVIDIA HPC Compilers User Guide 24.11](https://docs.nvidia.com/hpc-sdk/archive/24.11/compilers/hpc-compilers-user-guide/).

## 4. Submissão e coleta

O script Slurm pede 1 GPU, 4 CPUs, 8 GiB RAM e até 2 horas (valores iniciais ajustáveis). A partição é informada no comando, não é fixada. Substitua PARTICAO_GPU pelo nome encontrado no `sinfo`. Os módulos de compilação/runtime devem estar carregados antes do `sbatch` (ou carregados no próprio script, conforme o cluster). Execute da raiz do repositório:

```bash
# Primeiro, teste curto em GPU real
sbatch -p PARTICAO_GPU scripts/gpu.slurm --n 1000000 --repeticoes 1
squeue -u "$USER"
# Após concluir e confirmar os seis resultados válidos, rode a matriz completa
sbatch -p PARTICAO_GPU scripts/gpu.slurm
```

O teste curto produz seis linhas (duas versões × três cenários). A matriz padrão produz 54 linhas válidas: duas versões × três tamanhos × três cenários × três repetições. Resultados ficam em `resultados/gpu-JOBID.csv`, erros em `.falhas.log`, ambiente em `ambiente-JOBID.txt` e log de submissão em `ordenacao-gpu-JOBID.out`. Se a fila encerrar o job, as linhas já gravadas permanecem. Para executar só uma versão, acrescente `--versoes cuda` ou `--versoes openmp-gpu`. Não use fallback CPU para obter tempos de GPU. O código verifica `omp_is_initial_device()` e o script exige offload obrigatório.

Também é possível, dentro de uma alocação GPU, executar cada binário diretamente:

```bash
OMP_TARGET_OFFLOAD=MANDATORY ./gpu/openmp-gpu/ordenacao 1000000 aleatorio 42
./gpu/cuda/ordenacao 1000000 aleatorio 42
```

## 5. Integração com os demais integrantes

O gerador cria permutações de 0 a N-1. Aleatório: Fisher-Yates com MT19937; quase ordenado: N/100 trocas de vizinhos; inverso: N-1 até 0. A semente padrão é 42; a validação exata compara cada elemento final com seu índice. O formato e o critério de quase ordenação são escolhas propostas para o grupo, que deve confirmá-las.

Para compartilhar entradas, o grupo pode incluir `gpu/common/benchmark.hpp` em C++ e chamar `gerar(Config{n,cenario,seed})`, ou gerar arquivos para programas em C:

```bash
./dados/gerar 1000000 aleatorio 42 entrada.bin
```

`entrada.bin` contém N inteiros de 32 bits little-endian, sem cabeçalho. No tempo de ordenação não se inclui geração/leitura nem validação. Na MPI, o total deve incluir distribuição, cálculo local e merge global; medir o tempo de parede do início ao fim no processo coordenador com sincronização ou o máximo dos tempos entre processos. `p` é o total de threads CPU efetivamente usadas (MPI: processos × threads/processo); para GPU é número de dispositivos, aqui sempre 1. Guardar também quantidade de nós, processos e threads em metadados externos.

Contrato de CSV (uma linha por repetição):

```text
versao,n,cenario,seed,p,total_s,ordenacao_s,h2d_s,d2h_s,merge_mpi_s,valido,repeticao
```

Nomes sugeridos: `bubble`, `selection`, `insertion`, `openmp`, `mpi-openmp`, `openmp-gpu`, `cuda`. Em `valido`, usar 1 se a saída foi validada, 0 se falhou. Deixar campos não aplicáveis vazios, não zero; segundos em todas as medidas. `ordenacao_s` é cálculo de ordenação; no GPU inclui lançamentos e sincronizações, no MPI deve ser definido como a fase de ordenação local (não somar entre processos). `merge_mpi_s` mede a fase global de agregação, incluindo comunicação e trabalho de merge (não é comunicação pura). Se medirem comunicação isolada, guardar separadamente. A linha GPU é emitida sem cabeçalho nem repetição pelo executável; o script já adiciona ambos. Não juntar hardware/configurações diferentes sem registrar e separar os experimentos. Cada combinação tem repetições 1 a R.

Analisar GPU isoladamente (substitua JOBID):

```bash
python3 scripts/analisar.py resultados/gpu-JOBID.csv --saida resultados/resumo-gpu.csv
```

Depois integrar arquivos reais dos colegas:

```bash
python3 scripts/analisar.py resultados/gpu-JOBID.csv resultados/cpu.csv resultados/mpi.csv --baseline insertion --saida resultados/resumo-completo.csv
```

O script agrega por versão, N, cenário, semente e p: mediana, mínimo, máximo, tempos por fase, percentuais, speedup e eficiência onde há referência válida. O padrão é Insertion Sort; pode ser alterado para bubble ou selection, com justificativa. Métricas sem referência ficam vazias. Testes de CPU fallback são descartados. Não há medição de eficiência de GPU por número de núcleos CUDA nem escalabilidade de múltiplas GPUs (não implementadas).

## 6. Testes locais (não são benchmarks)

```bash
make -C gpu/openmp-gpu host-test
OMP_NUM_THREADS=4 HPC_ALLOW_HOST=1 ./gpu/openmp-gpu/ordenacao-host 100003 aleatorio 42
g++ -O2 -fopenmp tests/test_merge.cpp -o /tmp/test_merge
/tmp/test_merge
```

O modo host-test imprime a versão `openmp-host-test`; não deve ir para resultados GPU. Não há `nvcc` nem GPU no ambiente em que o pacote foi produzido. Confirme a compilação CUDA, o offload e os tempos no NPAD antes de tratar a entrega como finalizada.
