/**
 * multiply_overflow.c
 * 
 * Demonstrates why widening before multiplication is essential.
 * Shows what happens when you forget to widen.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  02 - Arithmetic Operations
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>

typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)

static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

/*
 * WRONG: Multiply without widening
 * 
 * This overflows for most real-world values.
 * The multiplication happens in 32 bits, which can't hold the result.
 */
static inline q16_16_t mul_wrong(q16_16_t a, q16_16_t b) {
    return (a * b) >> Q16_16_FRAC_BITS;  /* DANGER: overflow before shift */
}

/*
 * CORRECT: Widen to 64-bit first
 */
static inline q16_16_t mul_correct(q16_16_t a, q16_16_t b) {
    int64_t wide = (int64_t)a * (int64_t)b;
    return (q16_16_t)(wide >> Q16_16_FRAC_BITS);
}

int main(void) {
    printf("Multiply Overflow Demonstration\n");
    printf("================================\n\n");
    
    printf("This shows why you MUST widen before multiplying.\n\n");
    
    /* Test case 1: Small values (might work by accident) */
    {
        float fa = 1.5f;
        float fb = 2.0f;
        q16_16_t a = float_to_q16(fa);
        q16_16_t b = float_to_q16(fb);
        
        q16_16_t wrong = mul_wrong(a, b);
        q16_16_t correct = mul_correct(a, b);
        float expected = fa * fb;
        
        printf("Test 1: Small values (%.1f * %.1f)\n", fa, fb);
        printf("  Expected:  %.4f\n", expected);
        printf("  Wrong:     %.4f %s\n", q16_to_float(wrong), 
               (q16_to_float(wrong) == expected) ? "(lucky!)" : "(WRONG)");
        printf("  Correct:   %.4f\n", q16_to_float(correct));
        printf("\n");
    }
    
    /* Test case 2: Medium values (starts to fail) */
    {
        float fa = 100.0f;
        float fb = 100.0f;
        q16_16_t a = float_to_q16(fa);
        q16_16_t b = float_to_q16(fb);
        
        q16_16_t wrong = mul_wrong(a, b);
        q16_16_t correct = mul_correct(a, b);
        float expected = fa * fb;
        
        printf("Test 2: Medium values (%.1f * %.1f)\n", fa, fb);
        printf("  Expected:  %.4f\n", expected);
        printf("  Wrong:     %.4f (GARBAGE - overflow occurred)\n", q16_to_float(wrong));
        printf("  Correct:   %.4f\n", q16_to_float(correct));
        printf("\n");
    }
    
    /* Test case 3: Larger values (definitely fails) */
    {
        float fa = 1000.0f;
        float fb = 10.0f;
        q16_16_t a = float_to_q16(fa);
        q16_16_t b = float_to_q16(fb);
        
        q16_16_t wrong = mul_wrong(a, b);
        q16_16_t correct = mul_correct(a, b);
        float expected = fa * fb;
        
        printf("Test 3: Larger values (%.1f * %.1f)\n", fa, fb);
        printf("  Expected:  %.4f\n", expected);
        printf("  Wrong:     %.4f (GARBAGE)\n", q16_to_float(wrong));
        printf("  Correct:   %.4f\n", q16_to_float(correct));
        printf("\n");
    }
    
    /* Explain why this happens */
    printf("Why does this happen?\n");
    printf("=====================\n\n");
    
    float fa = 100.0f;
    float fb = 100.0f;
    q16_16_t a = float_to_q16(fa);
    q16_16_t b = float_to_q16(fb);
    
    printf("For %.0f * %.0f in Q16.16:\n", fa, fb);
    printf("  a (raw) = %d\n", a);
    printf("  b (raw) = %d\n", b);
    printf("\n");
    
    printf("32-bit multiply:\n");
    printf("  a * b = %d * %d\n", a, b);
    printf("  This SHOULD be: %lld\n", (long long)a * (long long)b);
    printf("  But INT32_MAX is: %d\n", INT32_MAX);
    printf("  So it OVERFLOWS!\n");
    printf("\n");
    
    printf("64-bit multiply:\n");
    int64_t wide = (int64_t)a * (int64_t)b;
    printf("  (int64_t)a * (int64_t)b = %lld\n", (long long)wide);
    printf("  After >> 16:             %lld\n", (long long)(wide >> 16));
    printf("  As float:                %.4f\n", (float)(wide >> 16) / Q16_16_SCALE);
    printf("\n");
    
    /* The danger of undefined behaviour */
    printf("The C Standard Says:\n");
    printf("====================\n\n");
    printf("Signed integer overflow is UNDEFINED BEHAVIOUR in C.\n");
    printf("The compiler can:\n");
    printf("  - Give you garbage results (common)\n");
    printf("  - Optimise away your overflow checks (dangerous!)\n");
    printf("  - Do literally anything (nasal demons)\n");
    printf("\n");
    printf("This is why we ALWAYS widen before multiplying.\n");
    printf("It's not optional. It's not a micro-optimisation.\n");
    printf("It's correctness.\n");
    
    return 0;
}
