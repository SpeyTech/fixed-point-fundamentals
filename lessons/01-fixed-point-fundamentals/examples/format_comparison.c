/**
 * format_comparison.c
 * 
 * Compares different Q formats: Q1.15, Q16.16, Q8.24
 * Shows the range vs precision trade-off.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  01 - Fixed-Point Fundamentals
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>

/* Type definitions */
typedef int16_t q1_15_t;    /* Q1.15: normalised signals */
typedef int32_t q16_16_t;   /* Q16.16: general purpose */
typedef int32_t q8_24_t;    /* Q8.24: high precision */

/* Q1.15 constants */
#define Q1_15_FRAC_BITS   15
#define Q1_15_SCALE       (1 << 15)  /* 32768 */

/* Q16.16 constants */
#define Q16_16_FRAC_BITS  16
#define Q16_16_SCALE      (1 << 16)  /* 65536 */

/* Q8.24 constants */
#define Q8_24_FRAC_BITS   24
#define Q8_24_SCALE       (1L << 24) /* 16777216 */

/* Conversion helpers */
static inline q1_15_t float_to_q1_15(float f) {
    return (q1_15_t)(f * Q1_15_SCALE);
}

static inline float q1_15_to_float(q1_15_t q) {
    return (float)q / Q1_15_SCALE;
}

static inline q16_16_t float_to_q16_16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

static inline q8_24_t float_to_q8_24(float f) {
    return (q8_24_t)(f * Q8_24_SCALE);
}

static inline float q8_24_to_float(q8_24_t q) {
    return (float)q / Q8_24_SCALE;
}

int main(void) {
    printf("Fixed-Point Format Comparison\n");
    printf("=============================\n\n");
    
    /* Format properties table */
    printf("Format Properties:\n");
    printf("  +---------+----------+--------+---------------+---------------+\n");
    printf("  | Format  | Storage  | Frac   | Range         | Precision     |\n");
    printf("  +---------+----------+--------+---------------+---------------+\n");
    printf("  | Q1.15   | 16 bits  | 15     | [-1, +1)      | %.2e   |\n", 
           1.0 / Q1_15_SCALE);
    printf("  | Q16.16  | 32 bits  | 16     | [-32768, +32K)| %.2e   |\n", 
           1.0 / Q16_16_SCALE);
    printf("  | Q8.24   | 32 bits  | 24     | [-128, +128)  | %.2e   |\n", 
           1.0 / Q8_24_SCALE);
    printf("  +---------+----------+--------+---------------+---------------+\n");
    printf("\n");
    
    /* Range demonstration */
    printf("Range Demonstration:\n");
    printf("\n");
    
    printf("  Q1.15 (16-bit, normalised):\n");
    printf("    Max: %+.6f (raw: %+6d)\n", q1_15_to_float(INT16_MAX), INT16_MAX);
    printf("    Min: %+.6f (raw: %+6d)\n", q1_15_to_float(INT16_MIN), INT16_MIN);
    printf("\n");
    
    printf("  Q16.16 (32-bit, general purpose):\n");
    printf("    Max: %+.6f (raw: %+11d)\n", q16_16_to_float(INT32_MAX), INT32_MAX);
    printf("    Min: %+.6f (raw: %+11d)\n", q16_16_to_float(INT32_MIN), INT32_MIN);
    printf("\n");
    
    printf("  Q8.24 (32-bit, high precision):\n");
    printf("    Max: %+.6f (raw: %+11d)\n", q8_24_to_float(INT32_MAX), INT32_MAX);
    printf("    Min: %+.6f (raw: %+11d)\n", q8_24_to_float(INT32_MIN), INT32_MIN);
    printf("\n");
    
    /* Precision demonstration */
    printf("Precision Demonstration:\n");
    printf("  Representing pi (3.14159265...):\n");
    printf("\n");
    
    float pi = 3.14159265358979f;
    
    /* Q1.15 can't represent pi (out of range!) */
    printf("  Q1.15:  Out of range! (max is ~1.0)\n");
    
    /* Q16.16 */
    q16_16_t pi_q16 = float_to_q16_16(pi);
    float pi_back_q16 = q16_16_to_float(pi_q16);
    printf("  Q16.16: raw=%d, value=%.10f, error=%.2e\n", 
           pi_q16, pi_back_q16, pi_back_q16 - pi);
    
    /* Q8.24 */
    q8_24_t pi_q8 = float_to_q8_24(pi);
    float pi_back_q8 = q8_24_to_float(pi_q8);
    printf("  Q8.24:  raw=%d, value=%.10f, error=%.2e\n", 
           pi_q8, pi_back_q8, pi_back_q8 - pi);
    
    printf("\n");
    
    /* Same storage, different trade-offs */
    printf("Same Storage (32-bit), Different Trade-offs:\n");
    printf("\n");
    
    float test_val = 100.0f;
    printf("  Representing %.1f:\n", test_val);
    
    q16_16_t v_q16 = float_to_q16_16(test_val);
    q8_24_t v_q8 = float_to_q8_24(test_val);
    
    printf("  Q16.16: raw=%d, OK (range is ±32768)\n", v_q16);
    printf("  Q8.24:  raw=%d, OVERFLOW! (range is ±128)\n", v_q8);
    printf("\n");
    
    test_val = 0.000001f;
    printf("  Representing %.6f:\n", test_val);
    
    v_q16 = float_to_q16_16(test_val);
    v_q8 = float_to_q8_24(test_val);
    
    float back_q16 = q16_16_to_float(v_q16);
    float back_q8 = q8_24_to_float(v_q8);
    
    printf("  Q16.16: raw=%d, back=%.10f (coarse)\n", v_q16, back_q16);
    printf("  Q8.24:  raw=%d, back=%.10f (finer)\n", v_q8, back_q8);
    printf("\n");
    
    /* Use case guidance */
    printf("Format Selection Guide:\n");
    printf("\n");
    printf("  Q1.15:  Audio samples, normalised sensor data, DSP filters\n");
    printf("          Values always in [-1, +1) range\n");
    printf("\n");
    printf("  Q16.16: General-purpose, coordinates, angles, most applications\n");
    printf("          Good balance of range and precision\n");
    printf("\n");
    printf("  Q8.24:  High-precision coefficients, filter taps\n");
    printf("          When you need more precision than range\n");
    printf("\n");
    printf("  Q32.32: Accumulators only (add/sub). Mul/div forbidden in C99.\n");
    printf("          For long-running sums where precision must accumulate.\n");
    
    return 0;
}
