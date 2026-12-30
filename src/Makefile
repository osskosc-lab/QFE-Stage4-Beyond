CC = gcc
CFLAGS = -O3 -fopenmp -std=c11 -Wall -Wextra -Werror
LDFLAGS = -lm -fopenmp

TARGETS = stage0_baseline_check stage4a_multi_dof stage4b_nongaussian stage4c_network

.PHONY: all compile run clean

all: run

compile: $(TARGETS)

stage0_baseline_check: stage0_baseline_check.c qfe_core.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

stage4a_multi_dof: stage4a_multi_dof.c qfe_core.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

stage4b_nongaussian: stage4b_nongaussian.c qfe_core.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

stage4c_network: stage4c_network.c qfe_core.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

run: $(TARGETS)
	./stage0_baseline_check
	./stage4a_multi_dof
	./stage4b_nongaussian
	./stage4c_network

clean:
	rm -f $(TARGETS)
