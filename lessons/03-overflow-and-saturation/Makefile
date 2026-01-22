# Lesson 03: Overflow and Saturation
# Example programs demonstrating saturating arithmetic and fault flags
#
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O0

EXAMPLES = saturating_ops fault_pipeline

.PHONY: all clean run

all: $(EXAMPLES)

saturating_ops: examples/saturating_ops.c
	$(CC) $(CFLAGS) $< -o examples/$@

fault_pipeline: examples/fault_pipeline.c
	$(CC) $(CFLAGS) $< -o examples/$@

run: all
	@echo "=== Saturating Operations ===" && examples/saturating_ops && echo ""
	@echo "=== Fault Pipeline ===" && examples/fault_pipeline

clean:
	rm -f examples/saturating_ops examples/fault_pipeline
