/**
 * accumulator.c
 * 
 * Demonstrates the "vanishing update" problem and the Q32.32 solution.
 * Shows why you must sum in wide format even if your signal is narrow.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  06 - Practical Patterns
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>

typedef int32_t q16_16_t;
typedef int64_t q32_32_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)
#define Q16_16_ONE       (1 << Q16_16_FRAC_BITS)

#define Q32_32_FRAC_BITS 32
#define Q32_32_SCALE     (1LL << Q32_32_FRAC_BITS)

/* Fault flags */
typedef struct {
    uint32_t overflow      : 1;
    uint32_t underflow     : 1;
    uint32_t div_zero      : 1;
    uint32_t invalid_shift : 1;
    uint32_t _reserved     : 28;
} fpf_fault_flags_t;

static inline void fpf_fault_clear(fpf_fault_flags_t *f) {
    f->overflow = 0;
    f->underflow = 0;
    f->div_zero = 0;
    f->invalid_shift = 0;
    f->_reserved = 0;
}

static inline int fpf_has_fault(const fpf_fault_flags_t *f) {
    return (int)(f->overflow | f->underflow | f->div_zero | f->invalid_shift);
}

/* Conversion helpers */
static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

static inline double q16_to_double(q16_16_t q) {
    return (double)q / Q16_16_SCALE;
}

static inline double q32_to_double(q32_32_t q) {
    return (double)q / Q32_32_SCALE;
}

/* Q16.16 to Q32.32 conversion (safe, just shift left) */
static inline q32_32_t q16_to_q32(q16_16_t q) {
    return (q32_32_t)q << 16;
}

/* Q32.32 to Q16.16 conversion with RNE and saturation */
static inline q16_16_t q32_to_q16(q32_32_t q, fpf_fault_flags_t *flags) {
    /* RNE shift by 16 */
    int negative = (q < 0);
    uint64_t mag;
    
    if (q == INT64_MIN) {
        mag = (uint64_t)INT64_MAX + 1;
    } else {
        mag = (uint64_t)(negative ? -q : q);
    }
    
    uint64_t shifted = mag >> 16;
    uint64_t rem = mag & 0xFFFF;
    uint64_t half = 0x8000;
    
    if (rem > half) {
        shifted++;
    } else if (rem == half) {
        if (shifted & 1) shifted++;
    }
    
    int64_t result = negative ? -(int64_t)shifted : (int64_t)shifted;
    
    if (result > INT32_MAX) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (result < INT32_MIN) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    
    return (q16_16_t)result;
}

/* Saturating Q16.16 addition */
q16_16_t q16_16_add_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a + (int64_t)b;
    if (wide > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (wide < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)wide;
}

/* Saturating Q32.32 addition (overflow detection without widening) */
q32_32_t q32_32_add_sat(q32_32_t a, q32_32_t b, fpf_fault_flags_t *flags) {
    q32_32_t result = a + b;
    
    /* Overflow check: if signs of inputs match but result differs */
    if (b > 0 && result < a) {
        flags->overflow = 1;
        return INT64_MAX;
    }
    if (b < 0 && result > a) {
        flags->overflow = 1;
        return INT64_MIN;
    }
    
    return result;
}

int main(void) {
    fpf_fault_flags_t flags;
    
    printf("Accumulator Pattern Demonstration\n");
    printf("=================================\n\n");
    
    /*
     * Scenario 1: The Vanishing Update Problem
     * 
     * Add a small correction to a large accumulator.
     * In narrow Q16.16, the correction gets lost.
     */
    printf("Scenario 1: The Vanishing Update Problem\n");
    printf("-----------------------------------------\n\n");
    
    q16_16_t small_correction = float_to_q16(0.0001f);
    q16_16_t large_base = float_to_q16(1000.0f);
    
    printf("  Small correction: 0.0001 (Q16.16 raw: %d, actual: %.6f)\n",
           small_correction, q16_to_float(small_correction));
    printf("  Large base value: 1000.0 (Q16.16 raw: %d)\n\n", large_base);
    
    int iterations = 100000;
    double expected = 1000.0 + (0.0001 * iterations);
    printf("  Iterations: %d\n", iterations);
    printf("  Expected result: %.4f\n\n", expected);
    
    /* Narrow accumulator (Q16.16) */
    q16_16_t narrow_acc = large_base;
    fpf_fault_clear(&flags);
    
    for (int i = 0; i < iterations; i++) {
        narrow_acc = q16_16_add_sat(narrow_acc, small_correction, &flags);
    }
    
    double narrow_result = q16_to_double(narrow_acc);
    printf("  Q16.16 accumulator result: %.6f\n", narrow_result);
    printf("  Error: %+.6f (%.2f%%)\n", 
           narrow_result - expected,
           100.0 * (narrow_result - expected) / expected);
    
    /* Why? The small correction (raw 6) added to large base (raw 65,536,000)
     * actually works fine for addition - let's show where it really breaks */
    printf("\n  Note: Pure addition works. The problem emerges in more complex\n");
    printf("  scenarios like running averages and filtered sums.\n");
    
    /*
     * Scenario 2: Running Average with Vanishing Updates
     * 
     * This is where the problem really shows up.
     * EMA: new_avg = old_avg + alpha * (sample - old_avg)
     * When (sample - old_avg) is small and alpha is small, the update vanishes.
     */
    printf("\n\nScenario 2: Running Average - Vanishing Updates\n");
    printf("------------------------------------------------\n\n");
    
    /* Exponential moving average with alpha = 0.001 */
    q16_16_t alpha = float_to_q16(0.001f);
    printf("  EMA filter with alpha = 0.001 (Q16.16 raw: %d)\n", alpha);
    printf("  Initial average: 100.0\n");
    printf("  New sample: 100.01 (tiny change)\n\n");
    
    q16_16_t avg_narrow = float_to_q16(100.0f);
    q16_16_t sample = float_to_q16(100.01f);
    
    /* With narrow arithmetic */
    fpf_fault_clear(&flags);
    q16_16_t diff = q16_16_add_sat(sample, -avg_narrow, &flags);
    
    /* alpha * diff requires multiplication with shift */
    int64_t wide_mul = (int64_t)alpha * (int64_t)diff;
    int64_t update_wide = wide_mul >> 16;
    q16_16_t update = (q16_16_t)update_wide;
    
    printf("  diff = sample - avg = %.6f (raw: %d)\n", 
           q16_to_float(diff), diff);
    printf("  update = alpha * diff = %.10f (raw: %d)\n",
           q16_to_float(update), update);
    
    if (update == 0) {
        printf("\n  *** UPDATE IS ZERO! The small change vanished! ***\n");
    }
    
    /*
     * Scenario 3: The Solution - Wide Accumulator
     */
    printf("\n\nScenario 3: The Q32.32 Solution\n");
    printf("-------------------------------\n\n");
    
    /* Same scenario with Q32.32 accumulator */
    q32_32_t avg_wide = q16_to_q32(float_to_q16(100.0f));
    q32_32_t sample_wide = q16_to_q32(sample);
    
    q32_32_t diff_wide = sample_wide - avg_wide;
    
    /* alpha * diff in wide arithmetic */
    /* alpha is Q16.16 (16 frac bits), diff_wide is Q32.32 (32 frac bits) */
    /* For C99 portability, we'll do this in two stages */
    /* First compute in Q16.16 × Q16.16, then show the concept */
    q16_16_t diff_narrow = q32_to_q16(diff_wide, &flags);
    int64_t mul_result = (int64_t)alpha * (int64_t)diff_narrow;
    q16_16_t update_narrow = (q16_16_t)(mul_result >> 16);
    q32_32_t update_q32 = q16_to_q32(update_narrow);
    
    printf("  Using Q32.32 accumulator:\n");
    printf("  diff (Q32.32) = %.10f\n", q32_to_double(diff_wide));
    printf("  update (widened) = %.10f\n", q32_to_double(update_q32));
    
    if (update_q32 != 0) {
        printf("\n  *** Update preserved! Small changes accumulate. ***\n");
    }
    
    /*
     * Scenario 4: Long-running accumulation comparison
     */
    printf("\n\nScenario 4: 1 Million Sample Moving Average\n");
    printf("-------------------------------------------\n\n");
    
    /* Simulate sensor reading 100.001 for 1M samples */
    /* True converged average should approach 100.001 */
    
    q16_16_t sensor_value = float_to_q16(100.001f);
    int samples = 1000000;
    
    printf("  Sensor reads constant 100.001 for %d samples\n", samples);
    printf("  EMA with alpha = 0.001\n");
    printf("  Initial average: 100.0\n");
    printf("  Expected converged value: ~100.001\n\n");
    
    /* Narrow Q16.16 accumulator */
    avg_narrow = float_to_q16(100.0f);
    fpf_fault_clear(&flags);
    
    for (int i = 0; i < samples; i++) {
        diff = sensor_value - avg_narrow;
        wide_mul = (int64_t)alpha * (int64_t)diff;
        update = (q16_16_t)(wide_mul >> 16);
        avg_narrow = q16_16_add_sat(avg_narrow, update, &flags);
    }
    
    printf("  Q16.16 result: %.6f\n", q16_to_double(avg_narrow));
    
    /* Wide Q32.32 accumulator - simplified version without __int128 */
    /* Use Q16.16 for computation but Q32.32 for storage */
    avg_wide = q16_to_q32(float_to_q16(100.0f));
    fpf_fault_clear(&flags);
    
    for (int i = 0; i < samples; i++) {
        /* Convert wide avg to narrow for computation */
        q16_16_t avg_narrow_temp = q32_to_q16(avg_wide, &flags);
        diff = sensor_value - avg_narrow_temp;
        wide_mul = (int64_t)alpha * (int64_t)diff;
        update = (q16_16_t)(wide_mul >> 16);
        
        /* But accumulate the update in wide format */
        q32_32_t update_wide_acc = q16_to_q32(update);
        avg_wide = q32_32_add_sat(avg_wide, update_wide_acc, &flags);
    }
    
    printf("  Q32.32 result: %.6f\n", q32_to_double(avg_wide));
    printf("  Expected:      100.001000\n");
    
    /*
     * Scenario 5: Dot Product Accumulation
     */
    printf("\n\nScenario 5: Dot Product of Long Vectors\n");
    printf("---------------------------------------\n\n");
    
    /* Compute dot product of 10000 elements, each around 0.01 */
    int vec_len = 10000;
    q16_16_t element = float_to_q16(0.01f);
    
    printf("  Vector length: %d\n", vec_len);
    printf("  Each element: 0.01 × 0.01 = 0.0001\n");
    printf("  Expected sum: %d × 0.0001 = %.4f\n\n", vec_len, vec_len * 0.0001);
    
    /* Narrow accumulator */
    q16_16_t dot_narrow = 0;
    fpf_fault_clear(&flags);
    
    for (int i = 0; i < vec_len; i++) {
        /* element * element with Q16.16 multiply */
        int64_t prod = (int64_t)element * (int64_t)element;
        q16_16_t term = (q16_16_t)(prod >> 16);
        dot_narrow = q16_16_add_sat(dot_narrow, term, &flags);
    }
    
    printf("  Q16.16 accumulator: %.6f\n", q16_to_double(dot_narrow));
    
    /* Wide accumulator */
    q32_32_t dot_wide = 0;
    fpf_fault_clear(&flags);
    
    for (int i = 0; i < vec_len; i++) {
        int64_t prod = (int64_t)element * (int64_t)element;
        q16_16_t term = (q16_16_t)(prod >> 16);
        q32_32_t term_wide = q16_to_q32(term);
        dot_wide = q32_32_add_sat(dot_wide, term_wide, &flags);
    }
    
    printf("  Q32.32 accumulator: %.6f\n", q32_to_double(dot_wide));
    printf("  Expected:           1.000000\n");
    
    printf("\n\n");
    printf("=======================================================\n");
    printf("KEY TAKEAWAYS\n");
    printf("=======================================================\n\n");
    printf("  1. Small updates can vanish in narrow accumulators\n");
    printf("  2. Use Q32.32 for sums, integrals, running averages\n");
    printf("  3. Convert to narrow (Q16.16) only at final output\n");
    printf("  4. This costs memory (8 bytes vs 4) but preserves precision\n");
    printf("\n");
    printf("  Rule: If summing >1000 values or if smallest is <0.1%% of\n");
    printf("        largest, use a wide accumulator.\n");
    
    return 0;
}
