#!/bin/bash
#SBATCH --job-name=ordenacao-complementar
#SBATCH --partition=amd-512
#SBATCH --nodes=1
#SBATCH --ntasks=8
#SBATCH --cpus-per-task=4
#SBATCH --hint=compute_bound
#SBATCH --mem=8G
#SBATCH --time=02:00:00
#SBATCH --output=ordenacao-complementar-%j.out
set -euo pipefail
cd "${SLURM_SUBMIT_DIR:?}"
module purge
module load compilers/gnu/14.2.0
module load libraries/openmpi/5.0.10-gnu14-ucxmt
export OMP_DYNAMIC=FALSE OMP_PROC_BIND=close OMP_PLACES=cores
export OMPI_MCA_btl='^openib'
mkdir -p resultados
out="$PWD/resultados/complementar-${SLURM_JOB_ID}"
mkdir "$out"
work=$(mktemp -d "$PWD/.complementar.XXXXXX")
trap 'rm -rf "$work"' EXIT
{ date -Is; hostname; lscpu; module list; gcc --version; mpirun --version; } > "$out/ambiente.txt" 2>&1
# Copies, not edits, of the original C implementations. Use the GPU benchmark generator.
python3 - "$work" <<'PY'
from pathlib import Path
import sys
w=Path(sys.argv[1])
def replace(s, a, b):
    if s.count(a)!=1: raise RuntimeError('Trecho inesperado: '+a[:100])
    return s.replace(a,b,1)
for name, src in [('omp', 'merge_sort_openmp.c'), ('mpi','merge_sort_mpi.c')]:
    p=Path(src)
    if not p.exists(): p=Path('openmp' if name=='omp' else 'mpi')/src
    s=p.read_text()
    start=s.index('static void gerar_dados(')
    end=s.index('\n}',start)+2
    s=s[:start]+'''extern void gerar_entrada_gpu(int *, int, const char *);
static void gerar_dados(int *a, int n, const char *cenario) {
    gerar_entrada_gpu(a, n, cenario);
}'''+s[end:]
    if name=='mpi':
        s=replace(s,'    MPI_Scatterv(entrada, counts, displs, MPI_INT,','    double inicio_scatter = MPI_Wtime();\n    MPI_Scatterv(entrada, counts, displs, MPI_INT,')
        s=replace(s,'    /* --- Superpasso 2: ordenacao local','    double scatter_s = MPI_Wtime() - inicio_scatter;\n    /* --- Superpasso 2: ordenacao local')
        s=replace(s,'    MPI_Gatherv(local, local_n, MPI_INT,','    double inicio_gather = MPI_Wtime();\n    MPI_Gatherv(local, local_n, MPI_INT,')
        s=replace(s,'    /* --- Superpassos finais: arvore de merges','    double gather_s = MPI_Wtime() - inicio_gather;\n    double inicio_merge = MPI_Wtime();\n    /* --- Superpassos finais: arvore de merges')
        s=replace(s,'    double meu_tempo = MPI_Wtime() - t0;','    double merge_s = MPI_Wtime() - inicio_merge;\n    double meu_tempo = MPI_Wtime() - t0;')
        s=replace(s,'printf("versao,algoritmo,cenario,n,threads,tempo_segundos,correto\\n");','printf("versao,algoritmo,cenario,n,threads,tempo_segundos,correto,processos,threads_por_processo,scatter_s,gather_s,merge_s\\n");')
        s=replace(s,'printf("mpi-openmp,mergesort,%s,%d,%d,%.9f,%s\\n",\n               argv[2], n, P * nt_real, makespan, ok ? "OK" : "ERRO");','printf("mpi-openmp,mergesort,%s,%d,%d,%.9f,%s,%d,%d,%.9f,%.9f,%.9f\\n",\n               argv[2], n, P * nt_real, makespan, ok ? "OK" : "ERRO", P, nt_real, scatter_s, gather_s, merge_s);')
    (w/(name+'.c')).write_text(s)
(w/'gerador.cpp').write_text('''#include "benchmark.hpp"
extern "C" void gerar_entrada_gpu(int *a, int n, const char *cenario) {
    auto v = gerar(Config{static_cast<std::size_t>(n), cenario, 42});
    std::copy(v.begin(), v.end(), a);
}
''')
PY
g++ -O3 -std=c++17 -I"$PWD/gpu/common" -c "$work/gerador.cpp" -o "$work/gerador.o"
gcc -O3 -std=c11 -fopenmp -c "$work/omp.c" -o "$work/omp.o"
g++ -fopenmp "$work/omp.o" "$work/gerador.o" -o "$work/omp"
mpicc -O3 -std=c11 -fopenmp -c "$work/mpi.c" -o "$work/mpi.o"
mpicc -fopenmp "$work/mpi.o" "$work/gerador.o" -lstdc++ -o "$work/mpi"
# Preserve instrumented sources and exact generator bridge for reproducibility.
cp "$work/omp.c" "$work/mpi.c" "$work/gerador.cpp" "$out/"
# Run CPU OpenMP in a Slurm step with enough physical cores for the largest team.
echo 'versao,algoritmo,cenario,n,threads,tempo_segundos,correto,grade,repeticao' > "$out/openmp.csv"
echo 'versao,algoritmo,cenario,n,threads,tempo_segundos,correto,processos,threads_por_processo,scatter_s,gather_s,merge_s,grade,repeticao' > "$out/mpi.csv"
run_omp() {
  local n=$1 c=$2 t=$3 grade=$4 r=$5 line
  line=$(srun --exact --ntasks=1 --cpus-per-task=16 --cpu-bind=cores "$work/omp" "$n" "$c" "$t" | tail -n1)
  [[ "$line" == openmp,mergesort,"$c","$n","$t",*,OK ]] || { echo "Saida OpenMP invalida: $line" >&2; exit 2; }
  printf '%s,%s,%s\n' "$line" "$grade" "$r" >> "$out/openmp.csv"
}
run_mpi() {
  local n=$1 c=$2 p=$3 t=$4 grade=$5 r=$6 line
  line=$(OMP_NUM_THREADS="$t" mpirun --map-by slot:PE="$t" --bind-to core -np "$p" "$work/mpi" "$n" "$c" | tail -n1)
  [[ "$line" == mpi-openmp,mergesort,"$c","$n","$((p*t))",*,OK,"$p","$t",* ]] || { echo "Saida MPI invalida: $line" >&2; exit 2; }
  printf '%s,%s,%s\n' "$line" "$grade" "$r" >> "$out/mpi.csv"
}
# Three repetitions; one worker baseline is a sequential Merge Sort, not the quadratic algorithms.
for c in aleatorio quase inverso; do
  for n in 1000000 10000000 100000000; do
    for t in 1 2 4 8 16; do
      for r in 1 2 3; do run_omp "$n" "$c" "$t" forte "$r"; done
    done
    for p in 1 2 4 8; do
      for t in 1 2 4; do
        for r in 1 2 3; do run_mpi "$n" "$c" "$p" "$t" forte "$r"; done
      done
    done
  done
  for t in 1 2 4 8 16; do
    for r in 1 2 3; do run_omp "$((1000000*t))" "$c" "$t" fraca "$r"; done
  done
  for p in 1 2 4 8; do
    for r in 1 2 3; do run_mpi "$((1000000*p))" "$c" "$p" 1 fraca "$r"; done
  done
done
python3 - "$out" <<'PY'
import csv, sys, statistics as st
from pathlib import Path
from collections import defaultdict
out=Path(sys.argv[1]); groups=defaultdict(list)
for file in ['openmp.csv','mpi.csv']:
    with (out/file).open() as f:
        rows=list(csv.DictReader(f)); expected=180 if file=='openmp.csv' else 360
        assert len(rows)==expected,(file,len(rows),expected)
        for x in rows:
            assert x['correto']=='OK'
            key=(x['versao'],x['grade'],x['cenario'],int(x['n']),int(x.get('processos',1)),int(x.get('threads_por_processo',x['threads'])))
            groups[key].append(x)
med={k:st.median(float(x['tempo_segundos']) for x in v) for k,v in groups.items()}
with (out/'resumo.csv').open('w',newline='') as f:
    wr=csv.writer(f); wr.writerow(['versao','grade','cenario','n','processos','threads_por_processo','trabalhadores','mediana_s','speedup_forte','eficiencia','scatter_mediana_s','gather_mediana_s','merge_mediana_s','merge_pct_mediana'])
    for k,v in sorted(groups.items()):
        assert len(v)==3 and {x['repeticao'] for x in v}=={'1','2','3'}
        ver,grade,c,n,p,t=k; m=med[k]; base=med[(ver,grade,c,n if grade=='forte' else 1000000,1,1)]; speed=base/m
        phases=[st.median(float(x[col]) for x in v) if ver=='mpi-openmp' else '' for col in ('scatter_s','gather_s','merge_s')]
        frac=st.median(100*float(x['merge_s'])/float(x['tempo_segundos']) for x in v) if ver=='mpi-openmp' else ''
        wr.writerow([*k,p*t,m,speed if grade=='forte' else '',speed/(p*t) if grade=='forte' else speed,*phases,frac])
print('540 medicoes validas; resumo em',out/'resumo.csv')
PY
