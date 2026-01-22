/**
 * arithmetic_demo.c
 * 
 * Demonstrates all four Q16.16 arithmetic operations:
 * addition, subtraction, multiplication, and division.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  02 - Arithmetic Operations
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>

typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)

/* Conversion helpers (boundary only) */
static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

/*
 * Addition
 * 
 * Scale preserved: (a × 2^F) + (b × 2^F) = (a + b) × 2^F
 * Just integer addition.
 */
static inline q16_16_t q16_16_add(q16_16_t a, q16_16_t b) {
    return a + b;
}

/*
 * Subtraction
 * 
 * Scale preserved: (a × 2^F) - (b × 2^F) = (a - b) × 2^F
 * Just integer subtraction.
 */
static inline q16_16_t q16_16_sub(q16_16_t a, q16_16_t b) {
    return a - b;
}

/*
 * Multiplication
 * 
 * Scale doubles: (a × 2^F) × (b × 2^F) = (a × b) × 2^(2F)
 * Must shift right by F to restore correct scale.
 * 
 * CRITICAL: Widen to 64-bit BEFORE multiplying to avoid overflow.
 */
static inline q16_16_t q16_16_mul(q16_16_t a, q16_16_t b) {
    int64_t wide = (int64_t)a * (int64_t)b;  /* Widen first! */
    return (q16_16_t)(wide >> Q16_16_FRAC_BITS);
}

/*
 * Division
 * 
 * Scale cancels: (a × 2^F) ÷ (b × 2^F) = a ÷ b (no scale!)
 * Must shift numerator left by F BEFORE dividing.
 * 
 * WARNING: No division-by-zero check here. See Lesson 03.
 */
static inline q16_16_t q16_16_div(q16_16_t a, q16_16_t b) {
    int64_t num = (int64_t)a << Q16_16_FRAC_BITS;  /* Scale first! */
    return (q16_16_t)(num / b);
}

int main(void) {
    printf("Q16.16 Arithmetic Operations\n");
    printf("============================\n\n");
    
    /* Test values */
    float test_a = 7.5f;
    float test_b = 2.5f;
    
    q16_16_t a = float_to_q16(test_a);
    q16_16_t b = float_to_q16(test_b);
    
    printf("Test values:\n");
    printf("  a = %.4f (raw: %d)\n", test_a, a);
    printf("  b = %.4f (raw: %d)\n", test_b, b);
    printf("\n");
    
    /* Addition */
    q16_16_t sum = q16_16_add(a, b);
    printf("Addition: a + b\n");
    printf("  Expected: %.4f\n", test_a + test_b);
    printf("  Result:   %.4f (raw: %d)\n", q16_to_float(sum), sum);
    printf("  Method:   Just integer add (scale preserved)\n");
    printf("\n");
    
    /* Subtraction */
    q16_16_t diff = q16_16_sub(a, b);
    printf("Subtraction: a - b\n");
    printf("  Expected: %.4f\n", test_a - test_b);
    printf("  Result:   %.4f (raw: %d)\n", q16_to_float(diff), diff);
    printf("  Method:   Just integer sub (scale preserved)\n");
    printf("\n");
    
    /* Multiplication */
    q16_16_t prod = q16_16_mul(a, b);
    printf("Multiplication: a * b\n");
    printf("  Expected: %.4f\n", test_a * test_b);
    printf("  Result:   %.4f (raw: %d)\n", q16_to_float(prod), prod);
    printf("  Method:   Widen to 64-bit, multiply, shift right by 16\n");
    printf("\n");
    
    /* Show the intermediate value for multiply */
    int64_t wide_prod = (int64_t)a * (int64_t)b;
    printf("  Multiply detail:\n");
    printf("    64-bit product: %lld\n", (long long)wide_prod);
    printf("    After >> 16:    %lld\n", (long long)(wide_prod >> 16));
    printf("\n");
    
    /* Division */
    q16_16_t quot = q16_16_div(a, b);
    printf("Division: a / b\n");
    printf("  Expected: %.4f\n", test_a / test_b);
    printf("  Result:   %.4f (raw: %d)\n", q16_to_float(quot), quot);
    printf("  Method:   Shift numerator left by 16, then divide\n");
    printf("\n");
    
    /* Show the intermediate value for divide */
    int64_t scaled_num = (int64_t)a << 16;
    printf("  Division detail:\n");
    printf("    Scaled numerator: %lld\n", (long long)scaled_num);
    printf("    After / b:        %lld\n", (long long)(scaled_num / b));
    printf("\n");
    
    /* Chained operations */
    printf("Chained operations: (a + b) * (a - b)\n");
    q16_16_t chain = q16_16_mul(q16_16_add(a, b), q16_16_sub(a, b));
    float expected_chain = (test_a + test_b) * (test_a - test_b);
    printf("  Expected: %.4f\n", expected_chain);
    printf("  Result:   %.4f\n", q16_to_float(chain));
    printf("\n");
    
    /* Identity checks */
    printf("Identity checks:\n");
    
    q16_16_t one = float_to_q16(1.0f);
    q16_16_t mul_identity = q16_16_mul(a, one);
    printf("  a * 1 = %.4f (should be %.4f)\n", q16_to_float(mul_identity), test_a);
    
    q16_16_t div_identity = q16_16_div(a, one);
    printf("  a / 1 = %.4f (should be %.4f)\n", q16_to_float(div_identity), test_a);
    
    q16_16_t add_identity = q16_16_add(a, 0);
    printf("  a + 0 = %.4f (should be %.4f)\n", q16_to_float(add_identity), test_a);
    printf("\n");
    
    printf("Key takeaways:\n");
    printf("  - Add/sub: just integer ops (scale preserved)\n");
    printf("  - Multiply: widen FIRST, then shift right\n");
    printf("  - Divide: shift left FIRST, then divide\n");
    printf("  - All operations are pure integer arithmetic\n");
    
    return 0;
}
