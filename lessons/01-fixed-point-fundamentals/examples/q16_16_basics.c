/**
 * q16_16_basics.c
 * 
 * Demonstrates Q16.16 fixed-point representation and basic conversions.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  01 - Fixed-Point Fundamentals
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>

/*
 * Q16.16 Type Definition
 * 
 * Storage:  32 bits (int32_t)
 * Sign:     1 bit
 * Integer:  15 bits
 * Fraction: 16 bits
 * 
 * Range:     [-32768.0, +32767.99998...]
 * Precision: 1/65536 ≈ 0.0000153
 */
typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS  16
#define Q16_16_SCALE      (1 << Q16_16_FRAC_BITS)  /* 65536 */
#define Q16_16_ONE        Q16_16_SCALE             /* 1.0 */
#define Q16_16_HALF       (1 << 15)                /* 0.5 */

/*
 * Integer to Q16.16
 * 
 * Shift left by fractional bits.
 */
static inline q16_16_t int_to_q16_16(int16_t i) {
    return (q16_16_t)i << Q16_16_FRAC_BITS;
}

/*
 * Q16.16 to Integer (truncates)
 * 
 * Shift right by fractional bits.
 */
static inline int16_t q16_16_to_int(q16_16_t q) {
    return (int16_t)(q >> Q16_16_FRAC_BITS);
}

/*
 * Float to Q16.16 (BOUNDARY ONLY)
 * 
 * Warning: Use only at initialisation or test harnesses.
 * Never use in core computation logic.
 */
static inline q16_16_t float_to_q16_16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

/*
 * Q16.16 to Float (DEBUG ONLY)
 * 
 * Warning: Use only for display/debugging.
 * Never use in core computation logic.
 */
static inline float q16_16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

int main(void) {
    printf("Q16.16 Fixed-Point Basics\n");
    printf("=========================\n\n");
    
    /* Format properties */
    printf("Format Properties:\n");
    printf("  Storage:       32 bits (int32_t)\n");
    printf("  Fractional:    %d bits\n", Q16_16_FRAC_BITS);
    printf("  Scale factor:  %d\n", Q16_16_SCALE);
    printf("  Q16_16_ONE:    %d\n", Q16_16_ONE);
    printf("  Q16_16_HALF:   %d\n", Q16_16_HALF);
    printf("\n");
    
    /* Integer conversion */
    printf("Integer Conversion:\n");
    for (int i = -2; i <= 5; i++) {
        q16_16_t q = int_to_q16_16((int16_t)i);
        int16_t back = q16_16_to_int(q);
        printf("  %+d -> raw %+10d -> back to int: %+d\n", i, q, back);
    }
    printf("\n");
    
    /* Float conversion (boundary operation) */
    printf("Float Conversion (boundary only!):\n");
    float test_values[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 3.14159f, -2.5f};
    int num_tests = sizeof(test_values) / sizeof(test_values[0]);
    
    for (int i = 0; i < num_tests; i++) {
        float f = test_values[i];
        q16_16_t q = float_to_q16_16(f);
        float back = q16_16_to_float(q);
        printf("  %+8.5f -> raw %+10d -> back: %+8.5f (err: %+.7f)\n", 
               f, q, back, back - f);
    }
    printf("\n");
    
    /* Demonstrate that 1.0 + 0.5 = 1.5 (integer arithmetic) */
    printf("Simple Addition (pure integer arithmetic):\n");
    q16_16_t one = Q16_16_ONE;
    q16_16_t half = Q16_16_HALF;
    q16_16_t result = one + half;  /* Just integer addition! */
    
    printf("  Q16_16_ONE:  %d (%.4f)\n", one, q16_16_to_float(one));
    printf("  Q16_16_HALF: %d (%.4f)\n", half, q16_16_to_float(half));
    printf("  Sum:         %d (%.4f)\n", result, q16_16_to_float(result));
    printf("\n");
    
    /* Show the bit pattern */
    printf("Bit Pattern Analysis (Q16.16 = 3.75):\n");
    q16_16_t val = float_to_q16_16(3.75f);
    printf("  Raw value:    %d\n", val);
    printf("  Hex:          0x%08X\n", (unsigned int)val);
    printf("  Integer part: %d (bits 31-16)\n", val >> 16);
    printf("  Frac part:    %d (bits 15-0) = %d/65536 = %.6f\n", 
           val & 0xFFFF, val & 0xFFFF, (float)(val & 0xFFFF) / 65536.0f);
    printf("\n");
    
    /* Precision demonstration */
    printf("Precision Demonstration:\n");
    printf("  Smallest representable step: 1/65536 = %.10f\n", 1.0f / 65536.0f);
    q16_16_t tiny = 1;  /* Smallest positive Q16.16 value */
    printf("  Raw value 1 represents: %.10f\n", q16_16_to_float(tiny));
    printf("\n");
    
    /* Range demonstration */
    printf("Range Demonstration:\n");
    printf("  INT32_MAX as Q16.16: %.4f\n", (float)INT32_MAX / Q16_16_SCALE);
    printf("  INT32_MIN as Q16.16: %.4f\n", (float)INT32_MIN / Q16_16_SCALE);
    printf("\n");
    
    printf("Key Takeaway: The addition 'one + half' is just integer addition.\n");
    printf("No floating-point hardware. Bit-identical on every platform.\n");
    
    return 0;
}
