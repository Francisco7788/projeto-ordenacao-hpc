#pragma once
#include <cstdint>

// Mesma ordenação nas duas versões. Blocos locais de 32 elementos;
// nas rodadas globais, cada tarefa escreve até 8 posições exclusivas.
constexpr std::int64_t RUN = 32;
constexpr std::int64_t TILE = 8;
#ifdef __CUDACC__
#define HD __host__ __device__
#else
#define HD
#pragma omp declare target
#endif
HD inline std::int64_t menor(std::int64_t a, std::int64_t b) { return a < b ? a : b; }
HD inline void ordenar_bloco(int* v, std::int64_t n, std::int64_t tarefa) {
    const auto inicio = tarefa * RUN;
    const auto fim = menor(inicio + RUN, n);
    for (auto i = inicio + 1; i < fim; ++i) {
        int x = v[i]; auto j = i;
        while (j > inicio && v[j-1] > x) { v[j] = v[j-1]; --j; }
        v[j] = x;
    }
}
// Co-rank: encontra a partição de A e B que antecede a posição k.
// A vem antes de B em caso de empate (merge estável).
HD inline std::int64_t corank(std::int64_t k, const int* a, std::int64_t m,
                              const int* b, std::int64_t n) {
    auto lo = k > n ? k - n : 0;
    auto hi = menor(k, m);
    while (lo <= hi) {
        auto i = lo + (hi-lo)/2; auto j = k-i;
        if (i > 0 && j < n && a[i-1] > b[j]) hi = i-1;
        else if (j > 0 && i < m && b[j-1] >= a[i]) lo = i+1;
        else return i;
    }
    return lo;
}
HD inline void mesclar_tile(const int* src, int* dst, std::int64_t n,
                             std::int64_t largura, std::int64_t tarefa) {
    const auto out = tarefa * TILE;
    const auto base = (out/(2*largura))*(2*largura);
    const auto meio = menor(base+largura,n);
    const auto fim = menor(base+2*largura,n);
    const auto m = meio-base, r = fim-meio;
    const int* a = src+base; const int* b = src+meio;
    auto i = corank(out-base,a,m,b,r); auto j = out-base-i;
    for (auto p = out; p < menor(out+TILE,fim); ++p) {
        if (i < m && (j >= r || a[i] <= b[j])) dst[p] = a[i++];
        else dst[p] = b[j++];
    }
}
#ifndef __CUDACC__
#pragma omp end declare target
#endif
#undef HD
