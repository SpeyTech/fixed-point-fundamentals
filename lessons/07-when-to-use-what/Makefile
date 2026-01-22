# Makefile for Lesson 07: When to Use What
#
# Part of: Fixed-Point Fundamentals
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O2
LDFLAGS = -lm

EXAMPLES = format_selector

.PHONY: all clean run

all: $(EXAMPLES)

format_selector: examples/format_selector.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

run: all
	@echo ""
	@echo "=== Format Selector ==="
	@./format_selector

clean:
	rm -f $(EXAMPLES)
