# Makefile for Lesson 06: Practical Patterns
#
# Part of: Fixed-Point Fundamentals
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O2
LDFLAGS = -lm

EXAMPLES = accumulator sine_lut mixed_pid

.PHONY: all clean run

all: $(EXAMPLES)

accumulator: examples/accumulator.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

sine_lut: examples/sine_lut.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

mixed_pid: examples/mixed_pid.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

run: all
	@echo ""
	@echo "=== Accumulator Pattern ==="
	@./accumulator
	@echo ""
	@echo "=== Sine Lookup Table ==="
	@./sine_lut
	@echo ""
	@echo "=== Mixed-Precision PID ==="
	@./mixed_pid

clean:
	rm -f $(EXAMPLES)
