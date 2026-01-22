/**
 * bias_accumulation.c
 * 
 * The definitive test: accumulate 1 million multiplications and
 * compare the drift across rounding modes.
 * 
 * This is the "money shot" for Lesson 04 - shows why RNE matters.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  04 - Rounding Strategies
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>

typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)
#define Q16_16_ONE       (1 << Q16_16_FRAC_BITS)

/* Rounding modes */
typedef enum {
    FPF_ROUND_TRUNC = 0,
    FPF_ROUND_RHU   = 1,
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

/*
 * Truncating shift
 */
static inline int64_t trunc_shift(int64_t value, int k) {
    return value >> k;
}

/*
 * Round-half-up shift
 */
static inline int64_t rhu_shift(int64_t value, int k) {
    if (value >= 0) {
        return (value + (1LL << (k - 1))) >> k;
    } else {
        return (value - (1LL << (k - 1))) >> k;
    }
}

/*
 * Round-half-to-even shift (Banker's Rounding)
 */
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

/*
 * Multiply with TRUNC rounding
 */
q16_16_t q16_16_mul_trunc(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    int64_t shifted = trunc_shift(wide, Q16_16_FRAC_BITS);
    
    if (shifted > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (shifted < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    
    return (q16_16_t)shifted;
}

/*
 * Multiply with RHU rounding
 */
q16_16_t q16_16_mul_rhu(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    int64_t shifted = rhu_shift(wide, Q16_16_FRAC_BITS);
    
    if (shifted > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (shifted < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    
    return (q16_16_t)shifted;
}

/*
 * Multiply with RNE rounding
 */
q16_16_t q16_16_mul_rne(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    int64_t shifted = rne_shift(wide, Q16_16_FRAC_BITS);
    
    if (shifted > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (shifted < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    
    return (q16_16_t)shifted;
}

const char* mode_name(fpf_round_mode_t mode) {
    switch (mode) {
        case FPF_ROUND_TRUNC: return "TRUNC";
        case FPF_ROUND_RHU:   return "RHU";
        case FPF_ROUND_RNE:   return "RNE";
        default:              return "???";
    }
}

int main(void) {
    fpf_fault_flags_t flags_trunc, flags_rhu, flags_rne;
    
    printf("Bias Accumulation Test\n");
    printf("======================\n\n");
    
    /*
     * Test 1: Repeated multiplication by a value slightly > 1
     * 
     * Multiply 1.0001 by itself N times.
     * Expected result: 1.0001^N
     * 
     * For N=100000: 1.0001^100000 ≈ 22026.47 (close to e^10)
     * We use fewer iterations to stay in Q16.16 range.
     */
    printf("Test 1: Repeated Multiplication (1.0001^N)\n");
    printf("------------------------------------------\n\n");
    
    /* Use 1.0001 ≈ 65542.5536 in Q16.16, rounds to 65543 */
    q16_16_t multiplier = float_to_q16(1.0001f);
    printf("  Multiplier: 1.0001 (Q16.16 raw: %d, actual: %.6f)\n", 
           multiplier, q16_to_float(multiplier));
    
    int iterations = 10000;
    printf("  Iterations: %d\n\n", iterations);
    
    /* Expected result using double precision */
    double expected = pow(1.0001, iterations);
    printf("  Expected (double): %.6f\n\n", expected);
    
    /* Run with each rounding mode */
    q16_16_t acc_trunc = Q16_16_ONE;
    q16_16_t acc_rhu = Q16_16_ONE;
    q16_16_t acc_rne = Q16_16_ONE;
    
    fpf_fault_clear(&flags_trunc);
    fpf_fault_clear(&flags_rhu);
    fpf_fault_clear(&flags_rne);
    
    for (int i = 0; i < iterations; i++) {
        acc_trunc = q16_16_mul_trunc(acc_trunc, multiplier, &flags_trunc);
        acc_rhu = q16_16_mul_rhu(acc_rhu, multiplier, &flags_rhu);
        acc_rne = q16_16_mul_rne(acc_rne, multiplier, &flags_rne);
    }
    
    double result_trunc = q16_to_double(acc_trunc);
    double result_rhu = q16_to_double(acc_rhu);
    double result_rne = q16_to_double(acc_rne);
    
    printf("  Results:\n");
    printf("    TRUNC: %.6f  (error: %+.6f, %.4f%%)\n", 
           result_trunc, result_trunc - expected, 
           100.0 * (result_trunc - expected) / expected);
    printf("    RHU:   %.6f  (error: %+.6f, %.4f%%)\n", 
           result_rhu, result_rhu - expected,
           100.0 * (result_rhu - expected) / expected);
    printf("    RNE:   %.6f  (error: %+.6f, %.4f%%)\n", 
           result_rne, result_rne - expected,
           100.0 * (result_rne - expected) / expected);
    
    if (fpf_has_fault(&flags_trunc)) printf("    TRUNC: OVERFLOW\n");
    if (fpf_has_fault(&flags_rhu)) printf("    RHU: OVERFLOW\n");
    if (fpf_has_fault(&flags_rne)) printf("    RNE: OVERFLOW\n");
    
    /*
     * Test 2: Summation of many small values
     * 
     * Add 0.0001 to an accumulator 1,000,000 times.
     * Expected: 100.0
     */
    printf("\n\nTest 2: Repeated Addition of Small Value\n");
    printf("-----------------------------------------\n\n");
    
    q16_16_t small_value = float_to_q16(0.0001f);
    printf("  Adding: 0.0001 (Q16.16 raw: %d, actual: %.6f)\n",
           small_value, q16_to_float(small_value));
    
    int add_iterations = 1000000;
    printf("  Iterations: %d\n", add_iterations);
    printf("  Expected: %.4f\n\n", 0.0001 * add_iterations);
    
    /* For addition, rounding mode doesn't matter - no shift needed */
    /* But this shows the representation error compounding */
    q16_16_t sum = 0;
    fpf_fault_flags_t flags_sum;
    fpf_fault_clear(&flags_sum);
    
    for (int i = 0; i < add_iterations; i++) {
        int64_t wide = (int64_t)sum + (int64_t)small_value;
        if (wide > INT32_MAX) {
            flags_sum.overflow = 1;
            sum = INT32_MAX;
        } else {
            sum = (q16_16_t)wide;
        }
    }
    
    double sum_result = q16_to_double(sum);
    double sum_expected = 0.0001 * add_iterations;
    printf("  Result: %.6f  (error: %+.6f)\n", 
           sum_result, sum_result - sum_expected);
    printf("  Note: This error comes from representation, not rounding.\n");
    printf("        0.0001 in Q16.16 is actually %.10f\n", q16_to_double(small_value));
    
    /*
     * Test 3: The convincing demonstration - alternating multiplies
     * 
     * Multiply by 1.1, then by 0.909090909... (1/1.1)
     * Should return to 1.0 each cycle.
     * Bias accumulates over many cycles.
     */
    printf("\n\nTest 3: Round-Trip Multiplication (×1.1 then ×0.909...)\n");
    printf("-------------------------------------------------------\n\n");
    
    q16_16_t mul_up = float_to_q16(1.1f);
    q16_16_t mul_down = float_to_q16(1.0f / 1.1f);  /* 0.909090... */
    
    printf("  Multiply up:   1.1 (raw: %d, actual: %.6f)\n", 
           mul_up, q16_to_float(mul_up));
    printf("  Multiply down: 1/1.1 (raw: %d, actual: %.6f)\n",
           mul_down, q16_to_float(mul_down));
    printf("  Product: %.10f (should be 1.0)\n\n", 
           q16_to_double(mul_up) * q16_to_double(mul_down));
    
    int cycles = 100000;
    printf("  Cycles: %d (each cycle = ×1.1 then ×(1/1.1))\n", cycles);
    printf("  Expected final value: 1.0\n\n");
    
    acc_trunc = Q16_16_ONE;
    acc_rhu = Q16_16_ONE;
    acc_rne = Q16_16_ONE;
    
    fpf_fault_clear(&flags_trunc);
    fpf_fault_clear(&flags_rhu);
    fpf_fault_clear(&flags_rne);
    
    for (int i = 0; i < cycles; i++) {
        /* Multiply up */
        acc_trunc = q16_16_mul_trunc(acc_trunc, mul_up, &flags_trunc);
        acc_rhu = q16_16_mul_rhu(acc_rhu, mul_up, &flags_rhu);
        acc_rne = q16_16_mul_rne(acc_rne, mul_up, &flags_rne);
        
        /* Multiply down */
        acc_trunc = q16_16_mul_trunc(acc_trunc, mul_down, &flags_trunc);
        acc_rhu = q16_16_mul_rhu(acc_rhu, mul_down, &flags_rhu);
        acc_rne = q16_16_mul_rne(acc_rne, mul_down, &flags_rne);
    }
    
    result_trunc = q16_to_double(acc_trunc);
    result_rhu = q16_to_double(acc_rhu);
    result_rne = q16_to_double(acc_rne);
    
    printf("  Results after %d round-trips:\n", cycles);
    printf("    TRUNC: %.6f  (drift: %+.6f)\n", result_trunc, result_trunc - 1.0);
    printf("    RHU:   %.6f  (drift: %+.6f)\n", result_rhu, result_rhu - 1.0);
    printf("    RNE:   %.6f  (drift: %+.6f)\n", result_rne, result_rne - 1.0);
    
    /*
     * Test 4: Practical scenario - sensor sampling simulation
     * 
     * Simulate reading a sensor 100 times/second for 24 hours.
     * Apply a simple exponential moving average filter.
     * 
     * EMA: output = alpha * input + (1 - alpha) * output
     * With alpha = 0.1
     */
    printf("\n\nTest 4: 24-Hour Sensor Simulation (EMA Filter)\n");
    printf("----------------------------------------------\n\n");
    
    q16_16_t alpha = float_to_q16(0.1f);
    q16_16_t one_minus_alpha = float_to_q16(0.9f);
    q16_16_t sensor_value = float_to_q16(100.0f);  /* Constant input */
    
    printf("  Filter: EMA with alpha=0.1\n");
    printf("  Input: constant 100.0\n");
    printf("  Sample rate: 100 Hz\n");
    printf("  Duration: 24 hours = %d samples\n\n", 100 * 60 * 60 * 24);
    
    /* 24 hours at 100 Hz = 8,640,000 samples */
    /* That's a lot - let's do 1 hour for demo */
    int samples = 100 * 60 * 60;  /* 1 hour = 360,000 samples */
    printf("  (Running 1 hour = %d samples for demo)\n\n", samples);
    
    acc_trunc = 0;  /* Start at 0, will converge to input */
    acc_rhu = 0;
    acc_rne = 0;
    
    fpf_fault_clear(&flags_trunc);
    fpf_fault_clear(&flags_rhu);
    fpf_fault_clear(&flags_rne);
    
    for (int i = 0; i < samples; i++) {
        /* EMA: out = alpha * in + (1-alpha) * out */
        q16_16_t term1_trunc = q16_16_mul_trunc(alpha, sensor_value, &flags_trunc);
        q16_16_t term2_trunc = q16_16_mul_trunc(one_minus_alpha, acc_trunc, &flags_trunc);
        int64_t wide = (int64_t)term1_trunc + (int64_t)term2_trunc;
        acc_trunc = (wide > INT32_MAX) ? INT32_MAX : (wide < INT32_MIN) ? INT32_MIN : (q16_16_t)wide;
        
        q16_16_t term1_rhu = q16_16_mul_rhu(alpha, sensor_value, &flags_rhu);
        q16_16_t term2_rhu = q16_16_mul_rhu(one_minus_alpha, acc_rhu, &flags_rhu);
        wide = (int64_t)term1_rhu + (int64_t)term2_rhu;
        acc_rhu = (wide > INT32_MAX) ? INT32_MAX : (wide < INT32_MIN) ? INT32_MIN : (q16_16_t)wide;
        
        q16_16_t term1_rne = q16_16_mul_rne(alpha, sensor_value, &flags_rne);
        q16_16_t term2_rne = q16_16_mul_rne(one_minus_alpha, acc_rne, &flags_rne);
        wide = (int64_t)term1_rne + (int64_t)term2_rne;
        acc_rne = (wide > INT32_MAX) ? INT32_MAX : (wide < INT32_MIN) ? INT32_MIN : (q16_16_t)wide;
    }
    
    result_trunc = q16_to_double(acc_trunc);
    result_rhu = q16_to_double(acc_rhu);
    result_rne = q16_to_double(acc_rne);
    
    printf("  Expected converged value: 100.0\n\n");
    printf("  Results after 1 hour:\n");
    printf("    TRUNC: %.6f  (error: %+.6f)\n", result_trunc, result_trunc - 100.0);
    printf("    RHU:   %.6f  (error: %+.6f)\n", result_rhu, result_rhu - 100.0);
    printf("    RNE:   %.6f  (error: %+.6f)\n", result_rne, result_rne - 100.0);
    
    printf("\n\n");
    printf("=======================================================\n");
    printf("CONCLUSION\n");
    printf("=======================================================\n\n");
    printf("  Over millions of operations, truncation bias accumulates.\n");
    printf("  RNE (Round-Half-to-Even) provides statistically unbiased results.\n");
    printf("\n");
    printf("  For safety-critical systems running 24/7:\n");
    printf("    - Navigation: drift means position error\n");
    printf("    - Finance: drift means accounting discrepancies\n");
    printf("    - Control: drift means calibration error\n");
    printf("\n");
    printf("  RNE costs ~2x cycles per multiply. Worth it.\n");
    
    return 0;
}
