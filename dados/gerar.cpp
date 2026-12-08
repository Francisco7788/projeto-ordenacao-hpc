#include "../gpu/common/benchmark.hpp"
#include <fstream>
int main(int argc,char** argv) {
    try {
        if(argc!=5) throw std::runtime_error("Uso: gerar N aleatorio|quase|inverso SEED arquivo.bin");
        auto c=config(4,argv); auto v=gerar(c); static_assert(sizeof(int)==4,"int deve ter 32 bits");
        // Formato: inteiros de 32 bits little-endian, sem cabeçalho.
        const std::uint32_t one=1;
        if(*reinterpret_cast<const unsigned char*>(&one)!=1) throw std::runtime_error("Host deve ser little-endian");
        std::ofstream out(argv[4],std::ios::binary); out.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(int)); out.close();
        if(!out) throw std::runtime_error("Erro de gravação");
        return 0;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
