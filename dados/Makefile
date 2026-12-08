CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17
.PHONY: all clean
all: gerar
gerar: gerar.cpp ../gpu/common/benchmark.hpp
	$(CXX) $(CXXFLAGS) $< -o $@
clean:
	rm -f gerar
