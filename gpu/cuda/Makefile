NVCC ?= nvcc
NVCCFLAGS ?= -O3 -std=c++17
ARCH ?=
.PHONY: all clean
all: ordenacao
ordenacao: main.cu ../common/merge.hpp ../common/benchmark.hpp
	$(NVCC) $(NVCCFLAGS) $(ARCH) $< -o $@
clean:
	rm -f ordenacao
