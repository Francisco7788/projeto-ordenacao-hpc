/* --------------------------------------------------------------------
 merge_sort_mpi.c — Versao hibrida MPI + OpenMP (CPU)
 
 Hibrido MPI+OpenMP: MPI_Init_thread com MPI_THREAD_FUNNELED — apenas a
 thread principal de cada processo chama funcoes MPI; os pragma OpenMP
 ficam CONFINADOS na ordenacao local (nunca envolvendo chamadas MPI).
-------------------------------------------------------------------- */
#include <mpi.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>

/* ================================================================
 * 1. ORDENACAO LOCAL — reaproveitada de merge_sort_openmp.c (a versao OpenMP do projeto)
 * ================================================================ */

/* Blocos por thread na fase 1 (potencia de 2 arredondada para cima).
   Fator > 1 reduz granularidade, melhora localidade e balanceamento e
   permite que os niveis inferiores da arvore distribuam pares inteiros
   por thread (sem particionar cada merge). Tunable: -DFATOR_BLOCOS=8 */
#ifndef FATOR_BLOCOS
#define FATOR_BLOCOS 4
#endif

/* ---------- intercalacao sequencial com origem/destino distintos ---------- */
static void merge_seq(const int *src, int *dst, int l, int m, int r) {
    int i = l, j = m, k = l;
    while (i < m && j < r) {
        if (src[i] <= src[j]) dst[k++] = src[i++];
        else                  dst[k++] = src[j++];
    }
    while (i < m) dst[k++] = src[i++];
    while (j < r) dst[k++] = src[j++];
}

/* ---------- mergesort sequencial top-down (identico ao baseline) ---------- */
static void merge_sort_seq(int *v, int *aux, int l, int r) {
    if (r - l <= 1) return;
    int m = l + (r - l) / 2;
    merge_sort_seq(v, aux, l, m);
    merge_sort_seq(v, aux, m, r);
    merge_seq(v, aux, l, m, r);
    memcpy(&v[l], &aux[l], (size_t)(r - l) * sizeof(int));
}

/* ---------- merge path: particao por posto (binary search) ----------
   Devolve i = quantidade de elementos de A[0..na) entre os k primeiros
   elementos da saida ordenada de A+B (j = k - i vem de B).
   Invariante na fronteira: A[i-1] <= B[j] e B[j-1] < A[i]
   (empates vao para A, preservando a regra do merge sequencial). */
static int caminho_merge(const int *A, int na, const int *B, int nb, int k) {
    int lo = (k > nb) ? k - nb : 0;
    int hi = (k < na) ? k : na;
    while (lo < hi) {
        int i = lo + (hi - lo) / 2;
        if (A[i] <= B[k - i - 1]) lo = i + 1;
        else                      hi = i;
    }
    return lo;
}

/* ---------- ordenacao local paralela (a funcao merge_sort_openmp
              da versao OpenMP, sem mudancas) ---------- */
static void ordenar_local(int *v, int *aux, int n, int T, int *nt_real) {
    if (T <= 1 || n <= 1) {
        *nt_real = 1;
        merge_sort_seq(v, aux, 0, n);
        return;
    }
    int C = 1;
    while (C < FATOR_BLOCOS * T) C <<= 1;   /* potencia de 2 >= fator*T */
    #pragma omp parallel num_threads(T)
    {
        const int tid = omp_get_thread_num();
        const int nt  = omp_get_num_threads();

        #pragma omp single
        { *nt_real = nt; }                  /* barreira de saida alinha o inicio */

        /* --- Superpasso local 1: ordenacao de blocos disjuntos --- */
        #pragma omp for schedule(static)
        for (int c = 0; c < C; ++c) {
            int l = (int)((int64_t)n * c / C);
            int r = (int)((int64_t)n * (c + 1) / C);
            merge_sort_seq(v, aux, l, r);
        }
        /* barreira implicita do omp for = fim do superpasso local 1 */

        /* --- Superpassos locais 2..: arvore de merge com ping-pong --- */
        int *src = v, *dst = aux;
        for (int larg = 1; larg < C; larg <<= 1) {
            const int pares = C / (2 * larg);
            if (pares >= nt) {
                /* muitos merges: um par inteiro por tarefa (localidade) */
                #pragma omp for schedule(static)
                for (int p = 0; p < pares; ++p) {
                    int l = (int)((int64_t)n * (2*p    ) * larg / C);
                    int m = (int)((int64_t)n * (2*p + 1) * larg / C);
                    int r = (int)((int64_t)n * (2*p + 2) * larg / C);
                    merge_seq(src, dst, l, m, r);
                }
            } else {
                /* poucos merges: particiona CADA merge entre todas as
                   threads via merge path (elimina o gargalo serial dos
                   niveis superiores da arvore — lei de Amdahl) */
                for (int p = 0; p < pares; ++p) {
                    int l = (int)((int64_t)n * (2*p    ) * larg / C);
                    int m = (int)((int64_t)n * (2*p + 1) * larg / C);
                    int r = (int)((int64_t)n * (2*p + 2) * larg / C);
                    const int na = m - l, nb = r - m, tot = na + nb;
                    int k0 = (int)((int64_t)tot * tid / nt);
                    int k1 = (int)((int64_t)tot * (tid + 1) / nt);
                    int i0 = caminho_merge(src + l, na, src + m, nb, k0);
                    int i1 = caminho_merge(src + l, na, src + m, nb, k1);
                    int i = l + i0, ie = l + i1;
                    int j = m + (k0 - i0), je = m + (k1 - i1);
                    int k = l + k0;
                    while (i < ie && j < je) {
                        if (src[i] <= src[j]) dst[k++] = src[i++];
                        else                  dst[k++] = src[j++];
                    }
                    while (i < ie) dst[k++] = src[i++];
                    while (j < je) dst[k++] = src[j++];
                    #pragma omp barrier
                }
            }
            int *tmp = src; src = dst; dst = tmp;   /* ping-pong de buffers */
        }
        #pragma omp single
        {
            if (src != v) memcpy(v, src, (size_t)n * sizeof(int));
        }
    }
}

/* ================================================================
 * 2. MERGE GLOBAL — o mesmo merge da versao sequencial (escreve de
 *    volta no proprio vetor), usado na arvore final do rank 0
 * ================================================================ */
static void merge_global(int *vetor, int *aux, int l, int m, int r) {
    int i = l, j = m, k = l;
    while (i < m && j < r) {
        if (vetor[i] <= vetor[j]) aux[k++] = vetor[i++];
        else                      aux[k++] = vetor[j++];
    }
    while (i < m)  aux[k++] = vetor[i++];
    while (j < r)  aux[k++] = vetor[j++];
    memcpy(&vetor[l], &aux[l], (size_t)(r - l) * sizeof(int));
}

/* ================================================================
 * 3. DADOS SINTETICOS + VERIFICACAO (identicos as outras versoes)
 * ================================================================ */
static uint32_t estado = 123456789u;
static uint32_t aleatorio(void) {
    estado ^= estado << 13; estado ^= estado >> 17; estado ^= estado << 5;
    return estado;
}
static void gerar_dados(int *a, int n, const char *cenario) {
    if (strcmp(cenario, "aleatorio") == 0) {
        for (int i = 0; i < n; ++i) a[i] = (int)(aleatorio() % 1000000u);
    } else if (strcmp(cenario, "quase") == 0) {
        for (int i = 0; i < n; ++i) a[i] = i;
        for (int k = 0; k < n / 100; ++k) {
            int x = (int)(aleatorio() % (uint32_t)n);
            int y = (int)(aleatorio() % (uint32_t)n);
            int t = a[x]; a[x] = a[y]; a[y] = t;
        }
    } else { /* inverso */
        for (int i = 0; i < n; ++i) a[i] = n - i;
    }
}
static int esta_ordenado(const int *a, int n) {
    for (int i = 1; i < n; ++i) if (a[i-1] > a[i]) return 0;
    return 1;
}
/* soma e XOR do multiconjunto: invariantes de permutacao */
static void checksum(const int *a, int n, uint64_t *soma, uint64_t *xr) {
    uint64_t s = 0, x = 0;
    for (int i = 0; i < n; ++i) { uint32_t u = (uint32_t)a[i]; s += u; x ^= u; }
    *soma = s; *xr = x;
}

/* ================================================================
 * 4. PROGRAMA HIBRIDO
 * ================================================================ */
int main(int argc, char **argv) {
    int provided = 0;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    if (provided < MPI_THREAD_FUNNELED)
        fprintf(stderr, "aviso: MPI forneceu nivel %d (< FUNNELED)\n", provided);

    int rank = 0, P = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &P);

    /* mpirun entrega o MESMO argv a todos: a validacao e identica
       em todos os processos, ninguem fica preso numa coletiva */
    if (argc != 3 ||
        (strcmp(argv[2], "aleatorio") && strcmp(argv[2], "quase") &&
         strcmp(argv[2], "inverso"))) {
        if (rank == 0)
            fprintf(stderr, "Uso: mpirun -np P %s <quantidade> <aleatorio|quase|inverso>\n", argv[0]);
        MPI_Finalize();
        return 1;
    }
    char *fim = NULL; errno = 0;
    unsigned long long valor = strtoull(argv[1], &fim, 10);
    if (errno || !fim || *fim || !valor || valor > (unsigned long long)INT_MAX) {
        if (rank == 0) fprintf(stderr, "Quantidade invalida.\n");
        MPI_Finalize();
        return 1;
    }
    const int n = (int)valor;

    omp_set_dynamic(0);                 /* nt deterministico por processo */
    const int T = omp_get_max_threads();

    /* particionamento: todos calculam (iguais), ninguem precisa
       comunicar so para saber o tamanho do proprio bloco.
       Os primeiros (n % P) processos ganham 1 elemento a mais.
       ATENCAO: counts/displs do MPI sao em ELEMENTOS (unidade do
       datatype), nao em bytes */
    int *counts = malloc((size_t)P * sizeof(int));
    int *displs = malloc((size_t)P * sizeof(int));
    if (!counts || !displs) { fprintf(stderr, "Memoria insuficiente.\n"); MPI_Finalize(); return 1; }
    for (int i = 0; i < P; ++i) {
        counts[i] = n / P + (i < n % P ? 1 : 0);
        displs[i] = (i == 0) ? 0 : displs[i-1] + counts[i-1];
    }
    const int local_n = counts[rank];
    int *local     = malloc((size_t)(local_n > 0 ? local_n : 1) * sizeof(int));
    int *local_aux = malloc((size_t)(local_n > 0 ? local_n : 1) * sizeof(int));
    if (!local || !local_aux) { fprintf(stderr, "Memoria insuficiente.\n"); MPI_Finalize(); return 1; }

    /* rank 0: entrada inteira + buffers do merge global */
    int *entrada = NULL, *resultado = NULL, *aux = NULL;
    uint64_t s_ref = 0, x_ref = 0, s_out = 0, x_out = 0;
    if (rank == 0) {
        entrada   = malloc((size_t)n * sizeof(int));
        resultado = malloc((size_t)n * sizeof(int));
        aux       = malloc((size_t)n * sizeof(int));
        if (!entrada || !resultado || !aux) {
            fprintf(stderr, "Memoria insuficiente (n=%d exige ~%.1f GB no rank 0).\n",
                    n, 3.0 * n * sizeof(int) / 1e9);
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        estado = 123456789u;                 /* mesma seed = mesma entrada */
        gerar_dados(entrada, n, argv[2]);
        checksum(entrada, n, &s_ref, &x_ref);
    }

    MPI_Barrier(MPI_COMM_WORLD);             /* alinhando o cronometro */
    double t0 = MPI_Wtime();

    /* --- Superpasso 1: distribuicao (comunicacao) --- */
    MPI_Scatterv(entrada, counts, displs, MPI_INT,
                 local, local_n, MPI_INT, 0, MPI_COMM_WORLD);

    /* --- Superpasso 2: ordenacao local (OpenMP dentro do processo) --- */
    int nt_real = 1;
    ordenar_local(local, local_aux, local_n, T, &nt_real);

    /* --- Superpasso 3: agregacao (comunicacao) --- */
    MPI_Gatherv(local, local_n, MPI_INT,
                resultado, counts, displs, MPI_INT, 0, MPI_COMM_WORLD);

    /* --- Superpassos finais: arvore de merges entre os P blocos
           (a evolucao distribuida trocaria estes niveis por
            MPI_Send/MPI_Recv pareados entre processos) --- */
    if (rank == 0) {
        for (int larg = 1; larg < P; larg *= 2) {
            for (int l = 0; l < P; l += 2 * larg) {
                int m = l + larg;      if (m >= P) continue;
                int r = l + 2 * larg;
                /* fim do par: displs tem apenas P entradas — quando o
                 * par passa da borda, o fim correto e o proprio n */
                int fim = (r < P) ? displs[r] : n;
                merge_global(resultado, aux, displs[l], displs[m], fim);
            }
        }
    }
    double meu_tempo = MPI_Wtime() - t0;

    /* tempo do programa distribuido = makespan (maximo entre ranks) */
    double makespan = 0.0;
    MPI_Reduce(&meu_tempo, &makespan, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    int rc = 0;
    if (rank == 0) {
        checksum(resultado, n, &s_out, &x_out);
        const int ok = esta_ordenado(resultado, n) && s_out == s_ref && x_out == x_ref;
        printf("versao,algoritmo,cenario,n,threads,tempo_segundos,correto\n");
        printf("mpi-openmp,mergesort,%s,%d,%d,%.9f,%s\n",
               argv[2], n, P * nt_real, makespan, ok ? "OK" : "ERRO");
        fprintf(stderr, "# P=%d processos MPI x T=%d threads OpenMP = %d trabalhadores\n",
                P, nt_real, P * nt_real);
        rc = ok ? 0 : 2;
    }

    free(local); free(local_aux); free(counts); free(displs);
    if (rank == 0) { free(entrada); free(resultado); free(aux); }
    MPI_Finalize();
    return rc;
}
