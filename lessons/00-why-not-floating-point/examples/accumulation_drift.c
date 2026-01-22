/**
 * accumulation_drift.c
 * 
 * Demonstrates how floating-point errors accumulate over iterations.
 * Adding 0.1 one million times should give 100,000. It doesn't.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  00 - Why Not Floating Point?
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <math.h>

int main(void) {
    printf("Floating-Point Accumulation Drift\n");
    printf("==================================\n\n");
    
    /* Test with float (32-bit) */
    {
        float sum = 0.0f;
        int iterations = 1000000;
        
        for (int i = 0; i < iterations; i++) {
            sum += 0.1f;
        }
        
        float expected = 100000.0f;
        float error = sum - expected;
        float error_pct = (error / expected) * 100.0f;
        
        printf("float (32-bit):\n");
        printf("  Iterations: %d\n", iterations);
        printf("  Expected:   %.1f\n", expected);
        printf("  Actual:     %.1f\n", sum);
        printf("  Error:      %.1f (%.2f%%)\n\n", error, error_pct);
    }
    
    /* Test with double (64-bit) - still drifts, just slower */
    {
        double sum = 0.0;
        int iterations = 1000000;
        
        for (int i = 0; i < iterations; i++) {
            sum += 0.1;
        }
        
        double expected = 100000.0;
        double error = sum - expected;
        double error_pct = (error / expected) * 100.0;
        
        printf("double (64-bit):\n");
        printf("  Iterations: %d\n", iterations);
        printf("  Expected:   %.1f\n", expected);
        printf("  Actual:     %.10f\n", sum);
        printf("  Error:      %.10f (%.6f%%)\n\n", error, error_pct);
    }
    
    /* Show what happens over time (simulated hours of operation) */
    printf("Simulated long-running system:\n");
    printf("  100 Hz control loop, running for hours\n\n");
    
    printf("  Hours |  Iterations  | float error | double error\n");
    printf("  ------|--------------|-------------|-------------\n");
    
    float  f_sum = 0.0f;
    double d_sum = 0.0;
    
    for (int hours = 1; hours <= 24; hours++) {
        /* 100 Hz for 1 hour = 360,000 iterations per hour */
        for (int i = 0; i < 360000; i++) {
            f_sum += 0.01f;  /* 10ms tick */
            d_sum += 0.01;
        }
        
        float  f_expected = (float)(hours * 3600);
        double d_expected = (double)(hours * 3600);
        
        printf("  %5d | %12d | %+10.3f | %+12.6f\n", 
               hours, 
               hours * 360000,
               f_sum - f_expected,
               d_sum - d_expected);
    }
    
    printf("\nConclusion: Even double accumulates error over time.\n");
    printf("For safety-critical systems, this is unacceptable.\n");
    
    return 0;
}
