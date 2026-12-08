#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

struct Config { std::size_t n; std::string cenario; std::uint32_t seed; };
inline unsigned long long numero(const std::string& s) {
    if (s.empty() || s.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("Número inválido: " + s);
    return std::stoull(s);
}
inline Config config(int argc, char** argv) {
    if (argc != 4) throw std::runtime_error("Uso: programa N aleatorio|quase|inverso SEED");
    auto n=numero(argv[1]), seed=numero(argv[3]); std::string c=argv[2];
    if (!n || n > static_cast<unsigned long long>(std::numeric_limits<int>::max()) || seed > UINT32_MAX)
        throw std::runtime_error("N ou seed fora do intervalo");
    if (c!="aleatorio" && c!="quase" && c!="inverso") throw std::runtime_error("Cenário inválido");
    return {static_cast<std::size_t>(n),c,static_cast<std::uint32_t>(seed)};
}
// Amostragem sem viés, independente da implementação de std::shuffle.
inline std::uint32_t sorteio(std::mt19937& rng, std::uint32_t limite) {
    const std::uint64_t espaco = std::uint64_t{1} << 32;
    const auto max = espaco - espaco % limite;
    std::uint64_t x; do { x=rng(); } while (x>=max);
    return static_cast<std::uint32_t>(x%limite);
}
inline std::vector<int> gerar(const Config& c) {
    std::vector<int> v(c.n); std::iota(v.begin(),v.end(),0); std::mt19937 rng(c.seed);
    if (c.cenario=="aleatorio") {
        for (std::size_t i=c.n-1;i>0;--i) std::swap(v[i],v[sorteio(rng,static_cast<std::uint32_t>(i+1))]);
    } else if (c.cenario=="quase") {
        // Trocas de vizinhos (1% de N, com repetição) mantêm a entrada quase ordenada.
        for (std::size_t i=0;i<c.n/100 && c.n>1;++i) { auto j=sorteio(rng,static_cast<std::uint32_t>(c.n-1)); std::swap(v[j],v[j+1]); }
    } else std::reverse(v.begin(),v.end());
    return v;
}
inline bool validar(const std::vector<int>& v) {
    for (std::size_t i=0;i<v.size();++i) if (v[i]!=static_cast<int>(i)) return false;
    return true;
}
using Relogio=std::chrono::steady_clock;
inline double segundos(Relogio::time_point a,Relogio::time_point b) { return std::chrono::duration<double>(b-a).count(); }
inline void resultado(const char* versao,const Config& c,double h2d,double kernel,double d2h,double total,bool ok) {
    // Uma linha CSV, sem cabeçalho; stdout reservado para o resultado.
    std::cout<<versao<<','<<c.n<<','<<c.cenario<<','<<c.seed<<",1,"<<std::setprecision(12)
             <<total<<','<<kernel<<','<<h2d<<','<<d2h<<",,"<<(ok?1:0)<<'\n';
}
