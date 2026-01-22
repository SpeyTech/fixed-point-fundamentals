# Lesson 01: Fixed-Point Fundamentals
# Example programs demonstrating Q notation and basic conversions
#
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O0

EXAMPLES = q16_16_basics format_comparison

.PHONY: all clean run

all: $(EXAMPLES)

q16_16_basics: examples/q16_16_basics.c
	$(CC) $(CFLAGS) $< -o examples/$@

format_comparison: examples/format_comparison.c
	$(CC) $(CFLAGS) $< -o examples/$@

run: all
	@echo "=== Q16.16 Basics ===" && examples/q16_16_basics && echo ""
	@echo "=== Format Comparison ===" && examples/format_comparison

clean:
	rm -f examples/q16_16_basics examples/format_comparison
