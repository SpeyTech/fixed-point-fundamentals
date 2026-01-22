# Makefile for Lesson 04: Rounding Strategies
#
# Part of: Fixed-Point Fundamentals
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O2
LDFLAGS = -lm

EXAMPLES = rounding_modes bias_accumulation

.PHONY: all clean run

all: $(EXAMPLES)

rounding_modes: examples/rounding_modes.c
	$(CC) $(CFLAGS) $< -o examples/$@

bias_accumulation: examples/bias_accumulation.c
	$(CC) $(CFLAGS) $< -o examples/$@ $(LDFLAGS)

run: all
	@echo "=== Rounding Modes ===" && examples/rounding_modes && echo ""
	@echo "=== Bias Accumulation ===" && examples/bias_accumulation

clean:
	rm -f examples/rounding_modes examples/bias_accumulation
