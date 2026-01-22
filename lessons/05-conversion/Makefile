# Lesson 05: Conversion
# Example programs demonstrating fixed-point conversions
#
# Copyright (c) 2026 William Murray. MIT License.

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O2

EXAMPLES = conversions precision_loss

.PHONY: all clean run

all: $(EXAMPLES)

conversions: examples/conversions.c
	$(CC) $(CFLAGS) $< -o examples/$@

precision_loss: examples/precision_loss.c
	$(CC) $(CFLAGS) $< -o examples/$@

run: all
	@echo "=== Conversions ===" && examples/conversions && echo ""
	@echo "=== Precision Loss ===" && examples/precision_loss

clean:
	rm -f examples/conversions examples/precision_loss
