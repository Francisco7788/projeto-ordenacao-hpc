CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17
OMP_FLAGS ?= -fopenmp
OFFLOAD_FLAGS ?= -foffload=nvptx-none
.PHONY: all clean host-test
all: ordenacao
ordenacao: main.cpp ../common/merge.hpp ../common/benchmark.hpp
	$(CXX) $(CXXFLAGS) $(OMP_FLAGS) $(OFFLOAD_FLAGS) $< -o $@
host-test: ordenacao-host
ordenacao-host: main.cpp ../common/merge.hpp ../common/benchmark.hpp
	$(CXX) $(CXXFLAGS) -fopenmp $< -o $@
clean:
	rm -f ordenacao ordenacao-host
