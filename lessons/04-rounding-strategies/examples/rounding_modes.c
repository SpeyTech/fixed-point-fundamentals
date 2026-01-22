/**
 * rounding_modes.c
 * 
 * Demonstrates the three rounding modes: TRUNC, RHU, RNE.
 * Shows how each mode handles the same inputs differently.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  04 - Rounding Strategies
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>

typedef int32_t q16_16_t;
typedef int64_t q32_32_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)
#define Q16_16_ONE       (1 << Q16_16_FRAC_BITS)

/* Rounding modes */
typedef enum {
    FPF_ROUND_TRUNC = 0,  /* Truncate toward zero */
    FPF_ROUND_RHU   = 1,  /* Round half up */
    FPF_ROUND_RNE   = 2   /* Round half to even */
} fpf_round_mode_t;

/* Fault flags (from Lesson 03) */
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

/* Conversion helpers */
static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

/*
 * Truncating shift (C default behaviour)
 * Simply drops fractional bits.
 */
static inline int64_t trunc_shift(int64_t value, int k) {
    return value >> k;
}

/*
 * Round-half-up shift
 * Add 0.5 (half the divisor) before truncating.
 */
static inline int64_t rhu_shift(int64_t value, int k) {
    if (value >= 0) {
        return (value + (1LL << (k - 1))) >> k;
    } else {
        /* For negative: subtract half to round toward more negative */
        return (value - (1LL << (k - 1))) >> k;
    }
}

/*
 * Round-half-to-even shift (RNE / Banker's Rounding)
 * 
 * Portable C99 implementation:
 * - Work on magnitude to avoid negative modulo issues
 * - On exact halves, round to nearest even
 */
static inline int64_t rne_shift(int64_t value, int k) {
    if (value == 0 || k == 0) return value;
    
    /* Determine sign and work on magnitude */
    int negative = (value < 0);
    uint64_t mag;
    
    /* Handle INT64_MIN safely */
    if (value == INT64_MIN) {
        mag = (uint64_t)INT64_MAX + 1;
    } else {
        mag = (uint64_t)(negative ? -value : value);
    }
    
    /* Extract quotient and remainder */
    uint64_t q = mag >> k;
    uint64_t rem = mag & ((1ULL << k) - 1);
    uint64_t half = 1ULL << (k - 1);
    
    /* RNE decision */
    if (rem > half) {
        q++;  /* Round up (away from zero) */
    } else if (rem == half) {
        /* Exact half: round to even */
        if (q & 1) q++;
    }
    /* else rem < half: round down (toward zero), do nothing */
    
    /* Reapply sign */
    return negative ? -(int64_t)q : (int64_t)q;
}

/*
 * Generic shift with selectable rounding mode
 */
static inline int64_t rounded_shift(int64_t value, int k, fpf_round_mode_t mode) {
    switch (mode) {
        case FPF_ROUND_TRUNC: return trunc_shift(value, k);
        case FPF_ROUND_RHU:   return rhu_shift(value, k);
        case FPF_ROUND_RNE:   return rne_shift(value, k);
        default:              return trunc_shift(value, k);
    }
}

/*
 * Multiply with selectable rounding mode
 */
q16_16_t q16_16_mul(q16_16_t a, q16_16_t b, 
                    fpf_round_mode_t mode, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    int64_t shifted = rounded_shift(wide, Q16_16_FRAC_BITS, mode);
    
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

const char* mode_name(fpf_round_mode_t mode) {
    switch (mode) {
        case FPF_ROUND_TRUNC: return "TRUNC";
        case FPF_ROUND_RHU:   return "RHU  ";
        case FPF_ROUND_RNE:   return "RNE  ";
        default:              return "?????";
    }
}

void print_shift_comparison(int64_t value, int k) {
    printf("  Value: %lld >> %d\n", (long long)value, k);
    printf("    TRUNC: %lld\n", (long long)trunc_shift(value, k));
    printf("    RHU:   %lld\n", (long long)rhu_shift(value, k));
    printf("    RNE:   %lld\n", (long long)rne_shift(value, k));
}

int main(void) {
    fpf_fault_flags_t flags;
    
    printf("Rounding Modes Demonstration\n");
    printf("============================\n\n");
    
    /* Part 1: Raw shift comparisons */
    printf("Part 1: Shift Comparisons (>> 1, i.e., divide by 2)\n");
    printf("---------------------------------------------------\n\n");
    
    /* These values, when shifted right by 1, have remainder 0.5 */
    int64_t test_values[] = {1, 3, 5, 7, 9, 11, -1, -3, -5, -7};
    int n_tests = sizeof(test_values) / sizeof(test_values[0]);
    
    printf("  %-8s %-8s %-8s %-8s %-8s\n", 
           "Value", "÷2", "TRUNC", "RHU", "RNE");
    printf("  %-8s %-8s %-8s %-8s %-8s\n",
           "-----", "------", "-----", "-----", "-----");
    
    for (int i = 0; i < n_tests; i++) {
        int64_t v = test_values[i];
        double exact = v / 2.0;
        printf("  %-8lld %-8.1f %-8lld %-8lld %-8lld\n",
               (long long)v,
               exact,
               (long long)trunc_shift(v, 1),
               (long long)rhu_shift(v, 1),
               (long long)rne_shift(v, 1));
    }
    
    printf("\n  Key observations:\n");
    printf("    - TRUNC always moves toward zero\n");
    printf("    - RHU always rounds 0.5 away from zero\n");
    printf("    - RNE rounds 0.5 to the EVEN number (1→0, 3→2, 5→4, etc.)\n");
    
    /* Part 2: Q16.16 multiplication examples */
    printf("\n\nPart 2: Q16.16 Multiplication\n");
    printf("-----------------------------\n\n");
    
    /* Values chosen to create different rounding scenarios */
    struct {
        float a;
        float b;
        const char *note;
    } mul_tests[] = {
        {1.5f,     1.0f,      "1.5 × 1.0 = 1.5 (exact half)"},
        {2.5f,     1.0f,      "2.5 × 1.0 = 2.5 (exact half)"},
        {1.25f,    2.0f,      "1.25 × 2.0 = 2.5 (exact half)"},
        {1.75f,    2.0f,      "1.75 × 2.0 = 3.5 (exact half)"},
        {1.1f,     1.1f,      "1.1 × 1.1 = 1.21 (not half)"},
        {1.9f,     1.0f,      "1.9 × 1.0 = 1.9 (not half)"},
        {-1.5f,    1.0f,      "-1.5 × 1.0 = -1.5 (negative half)"},
        {-2.5f,    1.0f,      "-2.5 × 1.0 = -2.5 (negative half)"},
    };
    int n_mul = sizeof(mul_tests) / sizeof(mul_tests[0]);
    
    for (int i = 0; i < n_mul; i++) {
        float a = mul_tests[i].a;
        float b = mul_tests[i].b;
        double exact = (double)a * (double)b;
        
        printf("  %s\n", mul_tests[i].note);
        printf("    Exact: %.6f\n", exact);
        
        q16_16_t qa = float_to_q16(a);
        q16_16_t qb = float_to_q16(b);
        
        for (fpf_round_mode_t mode = FPF_ROUND_TRUNC; mode <= FPF_ROUND_RNE; mode++) {
            fpf_fault_clear(&flags);
            q16_16_t result = q16_16_mul(qa, qb, mode, &flags);
            float fresult = q16_to_float(result);
            double error = fresult - exact;
            printf("    %s:  %.6f  (error: %+.6f)\n", 
                   mode_name(mode), fresult, error);
        }
        printf("\n");
    }
    
    /* Part 3: The tie-to-even pattern - demonstrated via shift */
    printf("\nPart 3: RNE Tie-to-Even Pattern (Shift by 1)\n");
    printf("--------------------------------------------\n\n");
    
    printf("  Dividing by 2 (>> 1) shows how ties are handled:\n\n");
    printf("  %-10s %-10s %-10s %-10s %-10s\n", 
           "Value", "÷2 Exact", "TRUNC", "RHU", "RNE");
    printf("  %-10s %-10s %-10s %-10s %-10s\n", 
           "-----", "--------", "-----", "---", "---");
    
    /* Test values: integers that give exact 0.5 when divided by 2 */
    int64_t shift_tests[] = {1, 3, 5, 7, 9, 11, 13, 15};
    int n_shift = sizeof(shift_tests) / sizeof(shift_tests[0]);
    
    int64_t sum_trunc = 0, sum_rhu = 0, sum_rne = 0;
    double sum_exact = 0.0;
    
    for (int i = 0; i < n_shift; i++) {
        int64_t v = shift_tests[i];
        double exact = v / 2.0;
        int64_t r_trunc = trunc_shift(v, 1);
        int64_t r_rhu = rhu_shift(v, 1);
        int64_t r_rne = rne_shift(v, 1);
        
        sum_exact += exact;
        sum_trunc += r_trunc;
        sum_rhu += r_rhu;
        sum_rne += r_rne;
        
        printf("  %-10lld %-10.1f %-10lld %-10lld %-10lld\n",
               (long long)v, exact, 
               (long long)r_trunc, (long long)r_rhu, (long long)r_rne);
    }
    
    printf("  %-10s %-10s %-10s %-10s %-10s\n", 
           "----------", "--------", "-----", "---", "---");
    printf("  %-10s %-10.1f %-10lld %-10lld %-10lld\n",
           "SUM", sum_exact,
           (long long)sum_trunc, (long long)sum_rhu, (long long)sum_rne);
    printf("  %-10s %-10s %-10.1f %-10.1f %-10.1f\n",
           "ERROR", "",
           (double)sum_trunc - sum_exact,
           (double)sum_rhu - sum_exact,
           (double)sum_rne - sum_exact);
    
    printf("\n  Notice: RNE rounds 1,5,9,13→0,2,4,6 (down) and 3,7,11,15→2,4,6,8 (up)\n");
    printf("  Half round up, half round down → errors cancel!\n");
    
    /* Part 4: Accumulated sum comparison using the shift tests */
    printf("\n\nPart 4: Why This Matters for Accumulators\n");
    printf("-----------------------------------------\n\n");
    
    printf("  If you're accumulating results of many divisions/shifts,\n");
    printf("  the rounding errors compound. From Part 3:\n\n");
    printf("    True sum of (1+3+5+7+9+11+13+15)/2 = %.1f\n", sum_exact);
    printf("    TRUNC accumulated: %lld (error: %+.1f)\n", 
           (long long)sum_trunc, (double)sum_trunc - sum_exact);
    printf("    RHU accumulated:   %lld (error: %+.1f)\n",
           (long long)sum_rhu, (double)sum_rhu - sum_exact);
    printf("    RNE accumulated:   %lld (error: %+.1f)\n",
           (long long)sum_rne, (double)sum_rne - sum_exact);
    
    printf("\n  Over millions of operations, these small errors compound.\n");
    printf("  RNE's balanced rounding keeps the total error minimal.\n");
    
    printf("\n\nKey Takeaways\n");
    printf("-------------\n");
    printf("  - TRUNC: Fast, but biased toward zero\n");
    printf("  - RHU:   Better, but biased away from zero on halves\n");
    printf("  - RNE:   Unbiased over many operations (banker's rounding)\n");
    printf("  - For long-running systems, RNE prevents drift accumulation\n");
    
    return 0;
}
