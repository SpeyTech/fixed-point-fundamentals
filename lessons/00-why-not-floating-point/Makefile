# Lesson 00: Why Not Floating Point?
# Example programs demonstrating floating-point problems

CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Wpedantic -O0
LDFLAGS = -lm

EXAMPLES = rounding_surprise accumulation_drift platform_divergence

.PHONY: all clean run

all: $(EXAMPLES)

rounding_surprise: examples/rounding_surprise.c
	$(CC) $(CFLAGS) $< -o examples/$@

accumulation_drift: examples/accumulation_drift.c
	$(CC) $(CFLAGS) $< -o examples/$@ $(LDFLAGS)

platform_divergence: examples/platform_divergence.c
	$(CC) $(CFLAGS) $< -o examples/$@

run: all
	@echo "=== Rounding Surprise ===" && examples/rounding_surprise && echo ""
	@echo "=== Accumulation Drift ===" && examples/accumulation_drift && echo ""
	@echo "=== Platform Divergence ===" && examples/platform_divergence

clean:
	rm -f examples/rounding_surprise examples/accumulation_drift examples/platform_divergence
