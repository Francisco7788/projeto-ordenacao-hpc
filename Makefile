CC = gcc
CFLAGS = -O2 -std=c11 -Wall -Wextra -Wpedantic
TARGET = ordenacao_sequencial

all: $(TARGET)

$(TARGET): ordenacao_sequencial.c
	$(CC) $(CFLAGS) $< -o $@

test: $(TARGET)
	bash ./testes.sh

bench: $(TARGET)
	bash ./experimentos.sh

clean:
	rm -f $(TARGET)

.PHONY: all test bench clean
