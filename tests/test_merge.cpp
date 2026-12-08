#include "../gpu/common/merge.hpp"
#include <algorithm>
#include <cassert>
#include <random>
#include <vector>
#include <iostream>
int main() {
    std::mt19937 g(42);
    for(int n=1;n<=1025;++n) {
        std::vector<int> a(n),b(n); for(int& x:a)x=int(g()%37)-18;
        auto ref=a; std::sort(ref.begin(),ref.end());
        for(int i=0;i<(n+RUN-1)/RUN;++i) ordenar_bloco(a.data(),n,i);
        for(int w=RUN;w<n;w*=2) {
            for(int i=0;i<(n+TILE-1)/TILE;++i) mesclar_tile(a.data(),b.data(),n,w,i);
            a.swap(b);
        }
        assert(a==ref);
    }
    std::cout<<"OK: 1025 tamanhos com duplicatas e negativos\n";
}
