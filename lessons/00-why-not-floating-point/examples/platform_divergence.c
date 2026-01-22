/**
 * platform_divergence.c
 * 
 * Demonstrates how floating-point results can vary based on
 * compiler flags and platform. Compile with different settings
 * to see different results.
 * 
 * Try:
 *   gcc -std=c99 -O0 platform_divergence.c -o test_O0 && ./test_O0
 *   gcc -std=c99 -O2 platform_divergence.c -o test_O2 && ./test_O2
 *   gcc -std=c99 -O2 -ffast-math platform_divergence.c -o test_fast && ./test_fast
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  00 - Why Not Floating Point?
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Prevent compiler from optimising away the computation */
volatile double input_a = 1.0000000000000002;
volatile double input_b = 1.0000000000000004;
volatile double input_c = 1.0000000000000006;

/*
 * This function performs a simple computation that can give
 * different results depending on:
 * - Whether FMA (fused multiply-add) is used
 * - Optimisation level
 * - Fast-math flags
 * - x87 vs SSE floating-point
 */
double compute(double a, double b, double c) {
    /* Order of operations matters for floating-point */
    double t1 = a * b;
    double t2 = t1 + c;
    double t3 = t2 - c;
    double t4 = t3 / b;
    return t4;
}

/* Show the bits of a double */
void print_bits(double d) {
    uint64_t bits;
    memcpy(&bits, &d, sizeof(bits));
    printf("  Bits: 0x%016lx\n", (unsigned long)bits);
}

int main(void) {
    printf("Platform Divergence Demonstration\n");
    printf("==================================\n\n");
    
    printf("Compiler: ");
#if defined(__clang__)
    printf("Clang %d.%d.%d\n", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__GNUC__)
    printf("GCC %d.%d.%d\n", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#else
    printf("Unknown\n");
#endif

    printf("Optimisation: ");
#if defined(__OPTIMIZE__)
    printf("Enabled\n");
#else
    printf("Disabled (-O0)\n");
#endif

    printf("Fast-math: ");
#if defined(__FAST_MATH__)
    printf("Enabled\n");
#else
    printf("Disabled\n");
#endif

    printf("\n");
    
    /* Perform the computation */
    double a = input_a;
    double b = input_b;
    double c = input_c;
    
    printf("Inputs:\n");
    printf("  a = %.20f\n", a);
    printf("  b = %.20f\n", b);
    printf("  c = %.20f\n", c);
    printf("\n");
    
    double result = compute(a, b, c);
    
    printf("Result of compute(a, b, c):\n");
    printf("  Value: %.20f\n", result);
    print_bits(result);
    printf("\n");
    
    /* What we'd mathematically expect */
    printf("Mathematically, ((a*b + c) - c) / b should equal a.\n");
    printf("  Expected: %.20f\n", a);
    print_bits(a);
    printf("\n");
    
    if (result == a) {
        printf("Result: result == a (matched)\n");
    } else {
        printf("Result: result != a (DIVERGED)\n");
        printf("  Difference: %.20e\n", result - a);
    }
    
    printf("\n");
    printf("Try compiling with different flags to see different results:\n");
    printf("  gcc -O0 ...        (no optimisation)\n");
    printf("  gcc -O2 ...        (with optimisation)\n");
    printf("  gcc -O2 -ffast-math ...  (aggressive floating-point)\n");
    printf("  gcc -mfpmath=387 ...     (x87 FPU, if available)\n");
    
    return 0;
}
