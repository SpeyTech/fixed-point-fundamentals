/**
 * fault_pipeline.c
 * 
 * Demonstrates sticky fault flags across a computation pipeline.
 * Shows how faults accumulate and persist until explicitly cleared.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  03 - Overflow and Saturation
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>

typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)

/* Fault flags structure */
typedef struct {
    uint32_t overflow      : 1;
    uint32_t underflow     : 1;
    uint32_t div_zero      : 1;
    uint32_t invalid_shift : 1;
    uint32_t _reserved     : 28;
} fpf_fault_flags_t;

/* Fault operations */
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

static inline void fpf_fault_merge(fpf_fault_flags_t *dst,
                                    const fpf_fault_flags_t *src) {
    dst->overflow      |= src->overflow;
    dst->underflow     |= src->underflow;
    dst->div_zero      |= src->div_zero;
    dst->invalid_shift |= src->invalid_shift;
}

/* Conversions */
static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

/* Saturating operations */
q16_16_t q16_16_add_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a + (int64_t)b;
    if (wide > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (wide < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)wide;
}

q16_16_t q16_16_sub_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a - (int64_t)b;
    if (wide > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (wide < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)wide;
}

q16_16_t q16_16_mul_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    int64_t shifted = wide >> Q16_16_FRAC_BITS;
    if (shifted > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (shifted < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)shifted;
}

q16_16_t q16_16_div_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    if (b == 0) { flags->div_zero = 1; return (a >= 0) ? INT32_MAX : INT32_MIN; }
    if (a == INT32_MIN && b == -1) { flags->overflow = 1; return INT32_MAX; }
    int64_t num = (int64_t)a << Q16_16_FRAC_BITS;
    int64_t result = num / b;
    if (result > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (result < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)result;
}

/* Simulated PID-like computation */
typedef struct {
    q16_16_t Kp;
    q16_16_t Ki;
    q16_16_t Kd;
    q16_16_t integral;
    q16_16_t last_error;
} pid_state_t;

q16_16_t pid_compute(pid_state_t *pid, q16_16_t error, fpf_fault_flags_t *flags) {
    /* P term */
    q16_16_t p_term = q16_16_mul_sat(pid->Kp, error, flags);
    
    /* I term: accumulate integral */
    pid->integral = q16_16_add_sat(pid->integral, error, flags);
    q16_16_t i_term = q16_16_mul_sat(pid->Ki, pid->integral, flags);
    
    /* D term: rate of change */
    q16_16_t delta = q16_16_sub_sat(error, pid->last_error, flags);
    q16_16_t d_term = q16_16_mul_sat(pid->Kd, delta, flags);
    pid->last_error = error;
    
    /* Sum all terms */
    q16_16_t output = q16_16_add_sat(p_term, i_term, flags);
    output = q16_16_add_sat(output, d_term, flags);
    
    return output;
}

void print_flags_inline(const fpf_fault_flags_t *f) {
    if (!fpf_has_fault(f)) {
        printf("[OK]");
    } else {
        printf("[");
        if (f->overflow) printf("OVF ");
        if (f->div_zero) printf("DIV0 ");
        if (f->underflow) printf("UND ");
        if (f->invalid_shift) printf("SHIFT ");
        printf("]");
    }
}

int main(void) {
    printf("Fault Pipeline Demonstration\n");
    printf("============================\n\n");
    
    /* Scenario 1: Normal operation */
    printf("Scenario 1: Normal PID operation\n");
    printf("--------------------------------\n");
    {
        pid_state_t pid = {
            .Kp = float_to_q16(1.0f),
            .Ki = float_to_q16(0.1f),
            .Kd = float_to_q16(0.01f),
            .integral = 0,
            .last_error = 0
        };
        fpf_fault_flags_t flags;
        
        printf("  Kp=1.0, Ki=0.1, Kd=0.01\n\n");
        
        float errors[] = {10.0f, 8.0f, 5.0f, 2.0f, 0.5f};
        int n = sizeof(errors) / sizeof(errors[0]);
        
        for (int i = 0; i < n; i++) {
            fpf_fault_clear(&flags);
            q16_16_t error = float_to_q16(errors[i]);
            q16_16_t output = pid_compute(&pid, error, &flags);
            
            printf("  Tick %d: error=%.1f, output=%.4f ", 
                   i, errors[i], q16_to_float(output));
            print_flags_inline(&flags);
            printf("\n");
        }
        printf("\n");
    }
    
    /* Scenario 2: Integral windup (will overflow) */
    printf("Scenario 2: Integral windup (overflow)\n");
    printf("--------------------------------------\n");
    {
        pid_state_t pid = {
            .Kp = float_to_q16(1.0f),
            .Ki = float_to_q16(10.0f),  /* High Ki causes windup */
            .Kd = float_to_q16(0.0f),
            .integral = 0,
            .last_error = 0
        };
        fpf_fault_flags_t flags;
        fpf_fault_flags_t cumulative_flags;
        fpf_fault_clear(&cumulative_flags);
        
        printf("  Kp=1.0, Ki=10.0 (HIGH!), Kd=0.0\n");
        printf("  Constant error of 1000.0 for 20 ticks\n\n");
        
        for (int i = 0; i < 20; i++) {
            fpf_fault_clear(&flags);
            q16_16_t error = float_to_q16(1000.0f);
            q16_16_t output = pid_compute(&pid, error, &flags);
            
            /* Merge into cumulative */
            fpf_fault_merge(&cumulative_flags, &flags);
            
            printf("  Tick %2d: integral=%.1f, output=%.1f ", 
                   i, q16_to_float(pid.integral), q16_to_float(output));
            print_flags_inline(&flags);
            printf("\n");
        }
        
        printf("\n  Cumulative flags after 20 ticks: ");
        print_flags_inline(&cumulative_flags);
        printf("\n");
        
        if (fpf_has_fault(&cumulative_flags)) {
            printf("  ** WARNING: Overflow occurred during computation! **\n");
        }
        printf("\n");
    }
    
    /* Scenario 3: Show sticky behavior explicitly */
    printf("Scenario 3: Sticky flag demonstration\n");
    printf("-------------------------------------\n");
    {
        fpf_fault_flags_t flags;
        fpf_fault_clear(&flags);
        
        printf("  Starting with clean flags.\n\n");
        
        /* Step 1: Normal operation */
        q16_16_t a = float_to_q16(100.0f);
        q16_16_t b = float_to_q16(50.0f);
        q16_16_t r1 = q16_16_add_sat(a, b, &flags);
        printf("  Step 1: 100 + 50 = %.1f ", q16_to_float(r1));
        print_flags_inline(&flags);
        printf("\n");
        
        /* Step 2: Normal operation */
        q16_16_t r2 = q16_16_mul_sat(r1, float_to_q16(2.0f), &flags);
        printf("  Step 2: %.1f * 2 = %.1f ", q16_to_float(r1), q16_to_float(r2));
        print_flags_inline(&flags);
        printf("\n");
        
        /* Step 3: OVERFLOW! */
        q16_16_t r3 = q16_16_mul_sat(r2, float_to_q16(10000.0f), &flags);
        printf("  Step 3: %.1f * 10000 = %.1f ", q16_to_float(r2), q16_to_float(r3));
        print_flags_inline(&flags);
        printf("  <-- OVERFLOW HERE\n");
        
        /* Step 4: Normal again, but flag still set */
        q16_16_t r4 = q16_16_add_sat(float_to_q16(1.0f), float_to_q16(1.0f), &flags);
        printf("  Step 4: 1 + 1 = %.1f ", q16_to_float(r4));
        print_flags_inline(&flags);
        printf("  <-- Flag still set!\n");
        
        /* Step 5: Still set */
        q16_16_t r5 = q16_16_sub_sat(float_to_q16(10.0f), float_to_q16(5.0f), &flags);
        printf("  Step 5: 10 - 5 = %.1f ", q16_to_float(r5));
        print_flags_inline(&flags);
        printf("  <-- Still set!\n");
        
        printf("\n  Flags are STICKY. Once set, they stay set.\n");
        printf("  This lets you check ONCE at the end of a pipeline.\n");
        
        printf("\n  Clearing flags...\n");
        fpf_fault_clear(&flags);
        printf("  After clear: ");
        print_flags_inline(&flags);
        printf("\n");
    }
    
    printf("\nKey takeaways:\n");
    printf("  - Clear flags at the START of your pipeline\n");
    printf("  - Check flags at the END of your pipeline\n");
    printf("  - Flags are sticky: they accumulate across operations\n");
    printf("  - A set flag means SOMETHING went wrong, somewhere\n");
    printf("  - In production: log, alert, or take corrective action\n");
    
    return 0;
}
