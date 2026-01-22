/**
 * conversions.c
 * 
 * Demonstrates all conversion functions between:
 * - Integer ↔ Fixed-point
 * - Float ↔ Fixed-point (boundary only)
 * - Fixed-point ↔ Fixed-point (rescaling)
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  05 - Conversion
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>

/* Type definitions */
typedef int16_t q1_15_t;
typedef int32_t q16_16_t;
typedef int32_t q8_24_t;
typedef int64_t q32_32_t;

/* Scale factors */
#define Q1_15_FRAC_BITS   15
#define Q16_16_FRAC_BITS  16
#define Q8_24_FRAC_BITS   24
#define Q32_32_FRAC_BITS  32

#define Q1_15_SCALE   (1 << 15)
#define Q16_16_SCALE  (1 << 16)
#define Q8_24_SCALE   (1L << 24)
#define Q32_32_SCALE  (1LL << 32)

/* Rounding modes */
typedef enum {
    FPF_ROUND_TRUNC = 0,
    FPF_ROUND_RNE   = 2
} fpf_round_mode_t;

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

/* RNE shift (from Lesson 04) */
static inline int64_t rne_shift(int64_t value, int k) {
    if (value == 0 || k == 0) return value;
    
    int negative = (value < 0);
    uint64_t mag;
    
    if (value == INT64_MIN) {
        mag = (uint64_t)INT64_MAX + 1;
    } else {
        mag = (uint64_t)(negative ? -value : value);
    }
    
    uint64_t q = mag >> k;
    uint64_t rem = mag & ((1ULL << k) - 1);
    uint64_t half = 1ULL << (k - 1);
    
    if (rem > half) {
        q++;
    } else if (rem == half) {
        if (q & 1) q++;
    }
    
    return negative ? -(int64_t)q : (int64_t)q;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Integer ↔ Fixed-Point Conversions
 * ═══════════════════════════════════════════════════════════════════════════ */

q16_16_t int_to_q16_16(int32_t i, fpf_fault_flags_t *flags) {
    /* Safe range for Q16.16: [-32768, 32767] */
    if (i > 32767) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (i < -32768) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    return (q16_16_t)(i << 16);
}

int32_t q16_16_to_int_trunc(q16_16_t q) {
    return q >> 16;
}

int32_t q16_16_to_int_rne(q16_16_t q) {
    return (int32_t)rne_shift((int64_t)q, 16);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Float ↔ Fixed-Point Conversions (BOUNDARY ONLY)
 * ═══════════════════════════════════════════════════════════════════════════ */

q16_16_t float_to_q16_16(float f, fpf_fault_flags_t *flags) {
    if (f >= 32768.0f) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (f < -32768.0f) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    return (q16_16_t)(f * Q16_16_SCALE);
}

float q16_16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

q8_24_t float_to_q8_24(float f, fpf_fault_flags_t *flags) {
    if (f >= 128.0f) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (f < -128.0f) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    return (q8_24_t)(f * Q8_24_SCALE);
}

float q8_24_to_float(q8_24_t q) {
    return (float)q / Q8_24_SCALE;
}

double q32_32_to_double(q32_32_t q) {
    return (double)q / Q32_32_SCALE;
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Fixed-Point ↔ Fixed-Point Conversions (Rescaling)
 * ═══════════════════════════════════════════════════════════════════════════ */

/* Q16.16 → Q8.24: Gaining precision (shift left 8), losing range */
q8_24_t q16_16_to_q8_24(q16_16_t q, fpf_fault_flags_t *flags) {
    /* Q8.24 range is [-128, 128), Q16.16 range is [-32768, 32768)
     * 128.0 in Q16.16 = 128 * 65536 = 8388608 */
    if (q >= 8388608) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (q < -8388608) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    return (q8_24_t)(q << 8);
}

/* Q8.24 → Q16.16: Losing precision (shift right 8), gaining range */
q16_16_t q8_24_to_q16_16(q8_24_t q) {
    /* Range always fits, apply RNE for precision loss */
    return (q16_16_t)rne_shift((int64_t)q, 8);
}

/* Q16.16 → Q32.32: Both expand (always safe) */
q32_32_t q16_16_to_q32_32(q16_16_t q) {
    return (q32_32_t)q << 16;
}

/* Q32.32 → Q16.16: Both contract (dangerous) */
q16_16_t q32_32_to_q16_16(q32_32_t q, fpf_fault_flags_t *flags) {
    /* Shift right 16 with RNE, then saturate */
    int64_t shifted = rne_shift(q, 16);
    
    if (shifted > INT32_MAX) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (shifted < INT32_MIN) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    return (q16_16_t)shifted;
}

/* Q1.15 → Q16.16: Gaining both (safe) */
q16_16_t q1_15_to_q16_16(q1_15_t q) {
    /* Shift left by 16 - 15 = 1 */
    return (q16_16_t)q << 1;
}

/* Q16.16 → Q1.15: Losing range, keeping precision-ish */
q1_15_t q16_16_to_q1_15(q16_16_t q, fpf_fault_flags_t *flags) {
    /* Q1.15 range is [-1, 1), which is [-32768, 32768) in raw
     * Q16.16 value of 1.0 = 65536, Q1.15 max is ~32767/32768 ≈ 0.99997
     * So any Q16.16 >= 1.0 or < -1.0 must saturate */
    
    /* Shift right by 1, then check range */
    int32_t shifted = (int32_t)rne_shift((int64_t)q, 1);
    
    if (shifted > INT16_MAX) {
        flags->overflow = 1;
        return INT16_MAX;
    }
    if (shifted < INT16_MIN) {
        flags->overflow = 1;
        return INT16_MIN;
    }
    return (q1_15_t)shifted;
}

void print_flags(const fpf_fault_flags_t *f) {
    if (fpf_has_fault(f)) {
        printf(" [%s%s]",
               f->overflow ? "OVF" : "",
               f->div_zero ? "DIV0" : "");
    } else {
        printf(" [OK]");
    }
}

int main(void) {
    fpf_fault_flags_t flags;
    
    printf("Fixed-Point Conversion Demonstration\n");
    printf("====================================\n\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 1: Integer ↔ Q16.16\n");
    printf("------------------------\n\n");
    
    int32_t test_ints[] = {0, 1, -1, 100, -100, 32767, -32768, 50000, -50000};
    int n_ints = sizeof(test_ints) / sizeof(test_ints[0]);
    
    printf("  %-10s %-12s %-12s %-10s\n", "Integer", "Q16.16 raw", "Back(TRUNC)", "Back(RNE)");
    printf("  %-10s %-12s %-12s %-10s\n", "-------", "----------", "-----------", "---------");
    
    for (int i = 0; i < n_ints; i++) {
        fpf_fault_clear(&flags);
        int32_t val = test_ints[i];
        q16_16_t q = int_to_q16_16(val, &flags);
        int32_t back_trunc = q16_16_to_int_trunc(q);
        int32_t back_rne = q16_16_to_int_rne(q);
        
        printf("  %-10d %-12d %-12d %-10d", val, q, back_trunc, back_rne);
        print_flags(&flags);
        printf("\n");
    }
    printf("\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 2: Float ↔ Q16.16 (Boundary Only!)\n");
    printf("---------------------------------------\n\n");
    
    float test_floats[] = {0.0f, 0.5f, 1.0f, -1.0f, 3.14159f, 100.25f, 
                           -100.25f, 32767.5f, -32768.0f, 40000.0f};
    int n_floats = sizeof(test_floats) / sizeof(test_floats[0]);
    
    printf("  %-12s %-12s %-12s %-12s\n", "Float", "Q16.16 raw", "Back", "Error");
    printf("  %-12s %-12s %-12s %-12s\n", "-----", "----------", "----", "-----");
    
    for (int i = 0; i < n_floats; i++) {
        fpf_fault_clear(&flags);
        float f = test_floats[i];
        q16_16_t q = float_to_q16_16(f, &flags);
        float back = q16_16_to_float(q);
        
        printf("  %-12.4f %-12d %-12.6f %-12.6f", f, q, back, back - f);
        print_flags(&flags);
        printf("\n");
    }
    printf("\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 3: Q16.16 ↔ Q8.24 (Precision vs Range Trade-off)\n");
    printf("-----------------------------------------------------\n\n");
    
    printf("Q16.16 → Q8.24: Gaining precision, losing range\n");
    printf("  (Values >= 128.0 must saturate)\n\n");
    
    float q16_tests[] = {0.5f, 1.0f, 50.0f, 127.999f, 128.0f, 200.0f, -100.0f, -128.0f};
    int n_q16 = sizeof(q16_tests) / sizeof(q16_tests[0]);
    
    printf("  %-10s %-12s %-12s %-12s\n", "Value", "Q16.16", "Q8.24", "Back to float");
    printf("  %-10s %-12s %-12s %-12s\n", "-----", "------", "-----", "-------------");
    
    for (int i = 0; i < n_q16; i++) {
        fpf_fault_clear(&flags);
        float f = q16_tests[i];
        q16_16_t q16 = float_to_q16_16(f, &flags);
        
        fpf_fault_flags_t conv_flags;
        fpf_fault_clear(&conv_flags);
        q8_24_t q8 = q16_16_to_q8_24(q16, &conv_flags);
        float back = q8_24_to_float(q8);
        
        printf("  %-10.3f %-12d %-12d %-12.6f", f, q16, q8, back);
        print_flags(&conv_flags);
        printf("\n");
    }
    printf("\n");
    
    printf("Q8.24 → Q16.16: Losing precision (8 bits), gaining range\n\n");
    
    /* Create some Q8.24 values with interesting fractional parts */
    printf("  %-14s %-12s %-12s %-14s\n", "Q8.24 (float)", "Q8.24 raw", "Q16.16", "Back (float)");
    printf("  %-14s %-12s %-12s %-14s\n", "-------------", "---------", "------", "------------");
    
    float q8_tests[] = {0.123456789f, 1.000001f, 50.999999f, -0.5f};
    for (int i = 0; i < 4; i++) {
        fpf_fault_clear(&flags);
        float f = q8_tests[i];
        q8_24_t q8 = float_to_q8_24(f, &flags);
        q16_16_t q16 = q8_24_to_q16_16(q8);
        float back = q16_16_to_float(q16);
        
        printf("  %-14.9f %-12d %-12d %-14.6f\n", f, q8, q16, back);
    }
    printf("\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 4: Q16.16 ↔ Q32.32 (Accumulator Pattern)\n");
    printf("---------------------------------------------\n\n");
    
    printf("Q16.16 → Q32.32: Always safe (both expand)\n\n");
    
    q16_16_t q16_val = float_to_q16_16(12345.6789f, &flags);
    q32_32_t q32_val = q16_16_to_q32_32(q16_val);
    
    printf("  Q16.16: %d (%.6f)\n", q16_val, q16_16_to_float(q16_val));
    printf("  Q32.32: %lld (%.10f)\n", (long long)q32_val, q32_32_to_double(q32_val));
    printf("\n");
    
    printf("Q32.32 → Q16.16: Dangerous (both contract)\n\n");
    
    /* Test with values that overflow Q16.16 */
    q32_32_t large_q32 = (q32_32_t)50000 << 32;  /* 50000.0 in Q32.32 */
    fpf_fault_clear(&flags);
    q16_16_t back_q16 = q32_32_to_q16_16(large_q32, &flags);
    
    printf("  Q32.32: %lld (%.1f)\n", (long long)large_q32, q32_32_to_double(large_q32));
    printf("  Q16.16: %d (%.1f)", back_q16, q16_16_to_float(back_q16));
    print_flags(&flags);
    printf("\n\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 5: Q1.15 ↔ Q16.16 (Audio/DSP Pattern)\n");
    printf("------------------------------------------\n\n");
    
    printf("Q1.15 range: [-1.0, +0.99997]\n");
    printf("Q16.16 range: [-32768.0, +32767.99...]\n\n");
    
    q1_15_t q1_15_val = (q1_15_t)(0.707f * Q1_15_SCALE);  /* ~sqrt(2)/2 */
    q16_16_t expanded = q1_15_to_q16_16(q1_15_val);
    
    printf("  Q1.15:  %d (%.6f)\n", q1_15_val, (float)q1_15_val / Q1_15_SCALE);
    printf("  Q16.16: %d (%.6f)\n", expanded, q16_16_to_float(expanded));
    printf("\n");
    
    /* Try to convert a large Q16.16 back to Q1.15 */
    q16_16_t too_big = float_to_q16_16(2.0f, &flags);
    fpf_fault_clear(&flags);
    q1_15_t compressed = q16_16_to_q1_15(too_big, &flags);
    
    printf("  Q16.16 (2.0): %d\n", too_big);
    printf("  → Q1.15: %d (%.6f)", compressed, (float)compressed / Q1_15_SCALE);
    print_flags(&flags);
    printf("  (saturated!)\n");
    
    printf("\n\nKey Takeaways\n");
    printf("-------------\n");
    printf("  - Float conversion: BOUNDARY ONLY (init, debug)\n");
    printf("  - Gaining precision: shift left, check range\n");
    printf("  - Losing precision: shift right with RNE\n");
    printf("  - Losing range: must saturate\n");
    printf("  - Always track faults through the pipeline\n");
    
    return 0;
}
