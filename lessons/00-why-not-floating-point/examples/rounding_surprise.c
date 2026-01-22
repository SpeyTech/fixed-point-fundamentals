/**
 * rounding_surprise.c
 * 
 * Demonstrates that 0.1 + 0.2 != 0.3 in floating-point.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  00 - Why Not Floating Point?
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>

int main(void) {
    /* These values cannot be represented exactly in binary */
    float a = 0.1f;
    float b = 0.2f;
    float c = a + b;
    
    printf("Floating-Point Rounding Surprise\n");
    printf("=================================\n\n");
    
    printf("float a = 0.1f\n");
    printf("float b = 0.2f\n");
    printf("float c = a + b\n\n");
    
    printf("Expected: c == 0.3\n");
    printf("Actual:   c == %.20f\n\n", c);
    
    if (c == 0.3f) {
        printf("Result: c == 0.3f is TRUE\n");
    } else {
        printf("Result: c == 0.3f is FALSE\n");
    }
    
    printf("\nWhy? Because 0.1, 0.2, and 0.3 cannot be represented\n");
    printf("exactly in binary floating-point. Each introduces error.\n");
    
    /* Show the actual bit patterns */
    printf("\nActual stored values:\n");
    printf("  a (0.1f): %.20f\n", a);
    printf("  b (0.2f): %.20f\n", b);
    printf("  c (a+b):  %.20f\n", c);
    printf("  0.3f:     %.20f\n", 0.3f);
    
    return 0;
}
