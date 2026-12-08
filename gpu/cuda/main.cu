#include <cuda_runtime.h>
#include "../common/merge.hpp"
#include "../common/benchmark.hpp"
#include <memory>
inline void check(cudaError_t e) { if(e!=cudaSuccess) throw std::runtime_error(cudaGetErrorString(e)); }
struct FreeCuda { void operator()(int* p) const { if(p) cudaFree(p); } };
std::unique_ptr<int,FreeCuda> reservar(std::size_t bytes) { int* p=nullptr; check(cudaMalloc(reinterpret_cast<void**>(&p),bytes)); return std::unique_ptr<int,FreeCuda>(p); }
__global__ void local_sort(int* v,std::int64_t n,std::int64_t tarefas) {
    for(std::int64_t i=std::int64_t(blockIdx.x)*blockDim.x+threadIdx.x;i<tarefas;i+=std::int64_t(gridDim.x)*blockDim.x) ordenar_bloco(v,n,i);
}
__global__ void global_merge(const int* a,int* b,std::int64_t n,std::int64_t w,std::int64_t tarefas) {
    for(std::int64_t i=std::int64_t(blockIdx.x)*blockDim.x+threadIdx.x;i<tarefas;i+=std::int64_t(gridDim.x)*blockDim.x) mesclar_tile(a,b,n,w,i);
}
int main(int argc,char** argv) {
    try {
        const auto c=config(argc,argv); auto v=gerar(c); const auto n=static_cast<std::int64_t>(c.n); const auto bytes=c.n*sizeof(int);
        int devices=0; check(cudaGetDeviceCount(&devices)); if(!devices) throw std::runtime_error("Nenhuma GPU CUDA detectada");
        check(cudaFree(nullptr)); // inicialização antes da medição
        auto pa=reservar(bytes),pb=reservar(bytes); int* a=pa.get(); int* b=pb.get();
        constexpr int threads=256;
        auto grid=[](std::int64_t tarefas){ return static_cast<int>(std::min<std::int64_t>((tarefas+255)/256,65535)); };
        auto t0=Relogio::now(); check(cudaMemcpy(a,v.data(),bytes,cudaMemcpyHostToDevice)); auto t1=Relogio::now();
        auto blocos=(n+RUN-1)/RUN; local_sort<<<grid(blocos),threads>>>(a,n,blocos); check(cudaGetLastError());
        auto tiles=(n+TILE-1)/TILE;
        // Kernels no mesmo stream: cada rodada termina antes da próxima (BSP).
        for(std::int64_t w=RUN;w<n;w*=2) {
            global_merge<<<grid(tiles),threads>>>(a,b,n,w,tiles); check(cudaGetLastError()); std::swap(a,b);
        }
        check(cudaDeviceSynchronize()); auto t2=Relogio::now();
        check(cudaMemcpy(v.data(),a,bytes,cudaMemcpyDeviceToHost)); auto t3=Relogio::now(); bool ok=validar(v);
        resultado("cuda",c,segundos(t0,t1),segundos(t1,t2),segundos(t2,t3),segundos(t0,t3),ok); return ok?0:2;
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
