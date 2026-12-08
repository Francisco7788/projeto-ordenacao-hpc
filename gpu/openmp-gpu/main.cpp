#include <omp.h>
#include "../common/merge.hpp"
#include "../common/benchmark.hpp"
#include <cstring>
int main(int argc,char** argv) {
    try {
        const auto c=config(argc,argv); const auto n=static_cast<std::int64_t>(c.n);
        const int host=omp_get_initial_device();
        const bool teste=std::getenv("HPC_ALLOW_HOST") && std::strcmp(std::getenv("HPC_ALLOW_HOST"),"1")==0;
        if(!teste && omp_get_num_devices()==0) throw std::runtime_error("Nenhum dispositivo OpenMP target detectado");
        const int dev=teste?host:omp_get_default_device(); int inicial=1;
        #pragma omp target device(dev) map(from:inicial)
        { inicial=omp_is_initial_device(); }
        if(!teste && inicial) throw std::runtime_error("Offload caiu na CPU; execução GPU rejeitada");
        auto v=gerar(c); std::vector<int> aux(c.n);
        int* a=v.data(); int* b=aux.data();
        // Reserva persistente: nenhuma cópia implícita nas rodadas.
        #pragma omp target enter data device(dev) map(alloc:a[0:n],b[0:n])
        auto t0=Relogio::now();
        #pragma omp target update device(dev) to(a[0:n])
        auto t1=Relogio::now();
        const auto blocos=(n+RUN-1)/RUN;
        #pragma omp target teams distribute parallel for device(dev) map(alloc:a[0:n])
        for(std::int64_t i=0;i<blocos;++i) ordenar_bloco(a,n,i);
        const auto tiles=(n+TILE-1)/TILE;
        bool em_a=true;
        // Região target síncrona: uma barreira global entre rodadas BSP.
        for(std::int64_t w=RUN;w<n;w*=2) {
            #pragma omp target teams distribute parallel for device(dev) map(alloc:a[0:n],b[0:n])
            for(std::int64_t i=0;i<tiles;++i) {
                if(em_a) mesclar_tile(a,b,n,w,i);
                else mesclar_tile(b,a,n,w,i);
            }
            em_a=!em_a;
        }
        auto t2=Relogio::now();
        if(em_a) {
            #pragma omp target update device(dev) from(a[0:n])
        } else {
            #pragma omp target update device(dev) from(b[0:n])
        }
        auto t3=Relogio::now();
        #pragma omp target exit data device(dev) map(delete:a[0:n],b[0:n])
        bool ok=validar(em_a?v:aux);
        resultado(teste?"openmp-host-test":"openmp-gpu",c,segundos(t0,t1),segundos(t1,t2),segundos(t2,t3),segundos(t0,t3),ok);
        return ok?0:2;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
