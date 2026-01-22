# Lesson 02: Arithmetic Operations
# Example programs demonstrating fixed-point arithmetic
#
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O0

EXAMPLES = arithmetic_demo multiply_overflow

.PHONY: all clean run

all: $(EXAMPLES)

arithmetic_demo: examples/arithmetic_demo.c
	$(CC) $(CFLAGS) $< -o examples/$@

multiply_overflow: examples/multiply_overflow.c
	$(CC) $(CFLAGS) $< -o examples/$@

run: all
	@echo "=== Arithmetic Demo ===" && examples/arithmetic_demo && echo ""
	@echo "=== Multiply Overflow ===" && examples/multiply_overflow

clean:
	rm -f examples/arithmetic_demo examples/multiply_overflow
