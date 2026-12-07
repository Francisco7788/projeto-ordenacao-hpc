#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>

/* Algoritmos sequenciais de referencia: Gustavo Quezado. */
static void bubble_sort(int *a, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        int trocou = 0;
        for (size_t j = 1; j < n - i; ++j) {
            if (a[j - 1] > a[j]) {
                int temp = a[j - 1]; a[j - 1] = a[j]; a[j] = temp;
                trocou = 1;
            }
        }
        if (!trocou) break;
    }
}

static void selection_sort(int *a, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        size_t menor = i;
        for (size_t j = i + 1; j < n; ++j)
            if (a[j] < a[menor]) menor = j;
        if (menor != i) {
            int temp = a[i]; a[i] = a[menor]; a[menor] = temp;
        }
    }
}

static void insertion_sort(int *a, size_t n) {
    for (size_t i = 1; i < n; ++i) {
        int chave = a[i];
        size_t j = i;
        while (j > 0 && a[j - 1] > chave) {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = chave;
    }
}

static uint32_t estado = 123456789u;
static uint32_t aleatorio(void) {
    estado ^= estado << 13; estado ^= estado >> 17; estado ^= estado << 5;
    return estado;
}

static void gerar_dados(int *a, size_t n, const char *cenario) {
    if (strcmp(cenario, "aleatorio") == 0) {
        for (size_t i = 0; i < n; ++i) a[i] = (int)(aleatorio() % 1000000u);
    } else if (strcmp(cenario, "quase") == 0) {
        for (size_t i = 0; i < n; ++i) a[i] = (int)i;
        /* 1% de trocas, indices reprodutiveis. */
        for (size_t k = 0; k < n / 100; ++k) {
            size_t x = aleatorio() % n, y = aleatorio() % n;
            int temp = a[x]; a[x] = a[y]; a[y] = temp;
        }
    } else if (strcmp(cenario, "inverso") == 0) {
        for (size_t i = 0; i < n; ++i) a[i] = (int)(n - i);
    }
}

static double instante(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime"); exit(EXIT_FAILURE);
    }
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static int cmp_int(const void *x, const void *y) {
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

static int executar(size_t n, const char *cenario) {
    if (n > SIZE_MAX / sizeof(int) || n > INT_MAX) {
        fprintf(stderr, "Tamanho invalido para esta implementacao.\n"); return 1;
    }
    int *entrada = malloc(n * sizeof(int));
    int *copia = malloc(n * sizeof(int));
    int *referencia = malloc(n * sizeof(int));
    if (!entrada || !copia || !referencia) {
        fprintf(stderr, "Memoria insuficiente.\n");
        free(entrada); free(copia); free(referencia); return 1;
    }
    estado = 123456789u; /* Semente fixa para reproduzir experimentos. */
    gerar_dados(entrada, n, cenario);
    memcpy(referencia, entrada, n * sizeof(int));
    qsort(referencia, n, sizeof(int), cmp_int); /* Apenas verificacao: fora do cronometro. */
    struct algoritmo { const char *nome; void (*fn)(int *, size_t); } algs[] = {
        {"bubble", bubble_sort}, {"selection", selection_sort}, {"insertion", insertion_sort}
    };
    for (size_t k = 0; k < sizeof(algs) / sizeof(algs[0]); ++k) {
        memcpy(copia, entrada, n * sizeof(int)); /* Fora do cronometro. */
        double inicio = instante();
        algs[k].fn(copia, n);
        double segundos = instante() - inicio;
        int correto = memcmp(copia, referencia, n * sizeof(int)) == 0;
        printf("%s,%s,%zu,%.9f,%s\n", algs[k].nome, cenario, n,
               segundos, correto ? "OK" : "ERRO");
        if (!correto) {
            fprintf(stderr, "Falha de ordenacao em %s.\n", algs[k].nome);
            free(entrada); free(copia); free(referencia); return 2;
        }
    }
    free(entrada); free(copia); free(referencia);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[2], "aleatorio") &&
                      strcmp(argv[2], "quase") && strcmp(argv[2], "inverso"))) {
        fprintf(stderr, "Uso: %s <quantidade> <aleatorio|quase|inverso>\n", argv[0]);
        return 1;
    }
    char *fim = NULL;
    errno = 0;
    unsigned long long valor = strtoull(argv[1], &fim, 10);
    if (errno || !fim || *fim || !valor || valor > (unsigned long long)SIZE_MAX) {
        fprintf(stderr, "Quantidade deve ser um inteiro positivo valido.\n"); return 1;
    }
    puts("algoritmo,cenario,n,tempo_segundos,correto");
    return executar((size_t)valor, argv[2]);
}
