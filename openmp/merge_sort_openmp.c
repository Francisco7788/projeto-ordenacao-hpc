/* ----------------------------------------------------------------
 merge_sort_openmp.c — Versao paralela OpenMP (CPU, memoria compartilhada)
 IMD1116 — Analise de Desempenho de Ordenacao sob o modelo BSP.

 Estrutura BSP:
   Superpasso 1 ....: C blocos disjuntos ordenados sequencialmente em
                      paralelo (processamento local independente).
   Superpassos 2..L.: arvore de intercalacao; cada nivel e um superpasso
                      de agregacao, separado por barreiras OpenMP
                      (sincronizacao do estado global).
   Resultado........: vetor globalmente ordenado (agregacao global).

 Gerador de dados IDENTICO ao merge_sort_sequencial.c (xorshift32,
 seed 123456789; cenarios aleatorio/quase/inverso) e CSV no mesmo
 formato: versao,algoritmo,cenario,n,threads,tempo_segundos,correto

 Compilacao: gcc -O3 -march=native -std=c11 -fopenmp -o merge_sort_openmp merge_sort_openmp.c
 Uso: ./merge_sort_openmp <quantidade> <aleatorio|quase|inverso> [threads]
      (threads omitido => omp_get_max_threads(); OMP_NUM_THREADS)
 Saida de diagnostico de fases: compilar com -DVERBOSE_PHASES (stderr).
---------------------------------------------------------------- */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <omp.h>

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

/* ---------- ordenacao paralela BSP ---------- */
static void merge_sort_openmp(int *v, int *aux, int n, int T, int *nt_real) {
    if (T <= 1 || n <= 1) {
        *nt_real = 1;
        merge_sort_seq(v, aux, 0, n);
        return;
    }
    int C = 1;
    while (C < FATOR_BLOCOS * T) C <<= 1;   /* potencia de 2 >= fator*T */
#ifdef VERBOSE_PHASES
    double tF = omp_get_wtime();
#endif
    #pragma omp parallel num_threads(T)
    {
        const int tid = omp_get_thread_num();
        const int nt  = omp_get_num_threads();

        #pragma omp single
        { *nt_real = nt; }                  /* barreira de saida alinha o inicio */

        /* --- Superpasso 1: ordenacao local de blocos disjuntos --- */
        #pragma omp for schedule(static)
        for (int c = 0; c < C; ++c) {
            int l = (int)((int64_t)n * c / C);
            int r = (int)((int64_t)n * (c + 1) / C);
            merge_sort_seq(v, aux, l, r);
        }
        /* barreira implicita do omp for = fim do superpasso 1 */
#ifdef VERBOSE_PHASES
        #pragma omp single
        { fprintf(stderr, "[fases] ordenacao_local=%.9f\n", omp_get_wtime() - tF); tF = omp_get_wtime(); }
#endif

        /* --- Superpassos 2..1+log2(C): arvore de merge com ping-pong --- */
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
#ifdef VERBOSE_PHASES
        #pragma omp single
        { fprintf(stderr, "[fases] arvore_merge=%.9f\n", omp_get_wtime() - tF); tF = omp_get_wtime(); }
#endif
        #pragma omp single
        {
            if (src != v) memcpy(v, src, (size_t)n * sizeof(int));
#ifdef VERBOSE_PHASES
            fprintf(stderr, "[fases] copia_final=%.9f\n", omp_get_wtime() - tF);
#endif
        }
    }
}

/* ---------- gerador IDENTICO ao baseline ---------- */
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
static double instante(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) { perror("clock_gettime"); exit(EXIT_FAILURE); }
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}
static int esta_ordenado(const int *a, int n) {
    for (int i = 1; i < n; ++i) if (a[i-1] > a[i]) return 0;
    return 1;
}
/* Verificacao reforçada: ordem + preservacao do multiconjunto
   (soma e XOR sao invariantes de permutacao; o baseline checa so ordem). */
static void checksum(const int *a, int n, uint64_t *soma, uint64_t *xr) {
    uint64_t s = 0, x = 0;
    for (int i = 0; i < n; ++i) { uint32_t u = (uint32_t)a[i]; s += u; x ^= u; }
    *soma = s; *xr = x;
}

int main(int argc, char **argv) {
    if (argc < 3 || argc > 4 ||
        (strcmp(argv[2], "aleatorio") && strcmp(argv[2], "quase") && strcmp(argv[2], "inverso"))) {
        fprintf(stderr, "Uso: %s <quantidade> <aleatorio|quase|inverso> [threads]\n", argv[0]);
        return 1;
    }
    char *fim = NULL; errno = 0;
    unsigned long long valor = strtoull(argv[1], &fim, 10);
    if (errno || !fim || *fim || !valor || valor > (unsigned long long)INT_MAX) {
        fprintf(stderr, "Quantidade invalida.\n"); return 1;
    }
    int n = (int)valor;
    int T = omp_get_max_threads();
    if (argc == 4) {
        fim = NULL; errno = 0;
        unsigned long long th = strtoull(argv[3], &fim, 10);
        if (errno || !fim || *fim || !th || th > 65536ull) {
            fprintf(stderr, "Numero de threads invalido.\n"); return 1;
        }
        T = (int)th;
    }
    omp_set_dynamic(0);   /* garante nt == T salvo OMP_THREAD_LIMIT */

    int *entrada = malloc((size_t)n * sizeof(int));
    int *copia   = malloc((size_t)n * sizeof(int));
    int *aux     = malloc((size_t)n * sizeof(int));
    if (!entrada || !copia || !aux) { fprintf(stderr, "Memoria insuficiente.\n"); return 1; }

    estado = 123456789u;
    gerar_dados(entrada, n, argv[2]);
    memcpy(copia, entrada, (size_t)n * sizeof(int));
    uint64_t s_ref, x_ref, s_out, x_out;
    checksum(entrada, n, &s_ref, &x_ref);

    printf("versao,algoritmo,cenario,n,threads,tempo_segundos,correto\n");
    int nt_real = 1;
    double t0 = instante();
    merge_sort_openmp(copia, aux, n, T, &nt_real);
    double t = instante() - t0;

    checksum(copia, n, &s_out, &x_out);
    int ok = esta_ordenado(copia, n) && s_out == s_ref && x_out == x_ref;
    printf("openmp,mergesort,%s,%d,%d,%.9f,%s\n",
           argv[2], n, nt_real, t, ok ? "OK" : "ERRO");
    free(entrada); free(copia); free(aux);
    return ok ? 0 : 2;
}
