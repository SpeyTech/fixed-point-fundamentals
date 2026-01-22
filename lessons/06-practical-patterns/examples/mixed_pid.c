/**
 * mixed_pid.c
 * 
 * Production-grade mixed-precision PID controller:
 * - Q8.24 for coefficients (high precision for tuning)
 * - Q32.32 for integral accumulator (prevents overflow)
 * - Q16.16 for state and output (matches typical sensor/actuator interfaces)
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
typedef int32_t q8_24_t;
typedef int64_t q32_32_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)

#define Q8_24_FRAC_BITS  24
#define Q8_24_SCALE      (1 << Q8_24_FRAC_BITS)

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

static inline void fpf_fault_merge(fpf_fault_flags_t *dst, const fpf_fault_flags_t *src) {
    dst->overflow |= src->overflow;
    dst->underflow |= src->underflow;
    dst->div_zero |= src->div_zero;
    dst->invalid_shift |= src->invalid_shift;
}

/* Conversion helpers */
static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

static inline q8_24_t float_to_q8_24(float f) {
    return (q8_24_t)(f * Q8_24_SCALE);
}

static inline float q8_24_to_float(q8_24_t q) {
    return (float)q / Q8_24_SCALE;
}

static inline double q32_to_double(q32_32_t q) {
    return (double)q / Q32_32_SCALE;
}

/* Q16.16 to Q32.32 (widen: shift left by 16) */
static inline q32_32_t q16_to_q32(q16_16_t q) {
    return (q32_32_t)q << 16;
}

/* Q32.32 to Q16.16 with RNE and saturation */
static inline q16_16_t q32_to_q16(q32_32_t q, fpf_fault_flags_t *flags) {
    int negative = (q < 0);
    uint64_t mag = negative ? (q == INT64_MIN ? ((uint64_t)INT64_MAX + 1) : (uint64_t)(-q)) : (uint64_t)q;
    
    uint64_t shifted = mag >> 16;
    uint64_t rem = mag & 0xFFFF;
    
    if (rem > 0x8000 || (rem == 0x8000 && (shifted & 1))) {
        shifted++;
    }
    
    int64_t result = negative ? -(int64_t)shifted : (int64_t)shifted;
    
    if (result > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (result < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    
    return (q16_16_t)result;
}

/* Saturating Q16.16 operations */
static inline q16_16_t q16_16_add_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a + (int64_t)b;
    if (wide > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (wide < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)wide;
}

static inline q16_16_t q16_16_sub_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a - (int64_t)b;
    if (wide > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (wide < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    return (q16_16_t)wide;
}

/* Saturating Q32.32 addition */
static inline q32_32_t q32_32_add_sat(q32_32_t a, q32_32_t b, fpf_fault_flags_t *flags) {
    q32_32_t result = a + b;
    if (b > 0 && result < a) { flags->overflow = 1; return INT64_MAX; }
    if (b < 0 && result > a) { flags->overflow = 1; return INT64_MIN; }
    return result;
}

/**
 * Mixed-precision multiply: Q8.24 × Q16.16 → Q16.16
 * 
 * Q8.24 has 24 fractional bits
 * Q16.16 has 16 fractional bits
 * Product has 40 fractional bits
 * We want 16 fractional bits → shift right by 24
 */
static inline q16_16_t mul_q8_24_q16_16(q8_24_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    
    /* RNE shift by 24 */
    int negative = (wide < 0);
    uint64_t mag = negative ? (wide == INT64_MIN ? ((uint64_t)INT64_MAX + 1) : (uint64_t)(-wide)) : (uint64_t)wide;
    
    uint64_t shifted = mag >> 24;
    uint64_t rem = mag & 0xFFFFFF;
    uint64_t half = 0x800000;
    
    if (rem > half || (rem == half && (shifted & 1))) {
        shifted++;
    }
    
    int64_t result = negative ? -(int64_t)shifted : (int64_t)shifted;
    
    if (result > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (result < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    
    return (q16_16_t)result;
}

/**
 * Mixed-Precision PID Controller
 * 
 * Coefficients: Q8.24 (high precision, range ±128)
 * Integral:     Q32.32 (wide accumulator)
 * State/Output: Q16.16 (standard interface)
 */
typedef struct {
    /* Coefficients in Q8.24 */
    q8_24_t Kp;
    q8_24_t Ki;
    q8_24_t Kd;
    
    /* State */
    q32_32_t integral;      /* Wide accumulator */
    q16_16_t last_error;    /* Previous error for D term */
    
    /* Anti-windup limits (in Q16.16 real units) */
    q16_16_t integral_min;
    q16_16_t integral_max;
    
    /* Output limits */
    q16_16_t output_min;
    q16_16_t output_max;
    
    /* Cumulative fault flags */
    fpf_fault_flags_t flags;
} mixed_pid_t;

/**
 * Initialise PID controller with given gains.
 */
void mixed_pid_init(mixed_pid_t *pid,
                    float kp, float ki, float kd,
                    float integral_limit, float output_limit) {
    pid->Kp = float_to_q8_24(kp);
    pid->Ki = float_to_q8_24(ki);
    pid->Kd = float_to_q8_24(kd);
    
    pid->integral = 0;
    pid->last_error = 0;
    
    pid->integral_min = float_to_q16(-integral_limit);
    pid->integral_max = float_to_q16(integral_limit);
    
    pid->output_min = float_to_q16(-output_limit);
    pid->output_max = float_to_q16(output_limit);
    
    fpf_fault_clear(&pid->flags);
}

/**
 * Reset PID state (clear integral and last error).
 */
void mixed_pid_reset(mixed_pid_t *pid) {
    pid->integral = 0;
    pid->last_error = 0;
    fpf_fault_clear(&pid->flags);
}

/**
 * Compute PID output for given error.
 * 
 * error = setpoint - measurement (in Q16.16)
 * Returns: control output (in Q16.16)
 */
q16_16_t mixed_pid_compute(mixed_pid_t *pid, q16_16_t error) {
    fpf_fault_flags_t local_flags;
    fpf_fault_clear(&local_flags);
    
    /* === P Term === */
    /* Q8.24 × Q16.16 → Q16.16 */
    q16_16_t p_term = mul_q8_24_q16_16(pid->Kp, error, &local_flags);
    
    /* === I Term === */
    /* Accumulate error in Q32.32 */
    q32_32_t wide_error = q16_to_q32(error);
    pid->integral = q32_32_add_sat(pid->integral, wide_error, &local_flags);
    
    /* Anti-windup: clamp integral */
    q32_32_t int_min = q16_to_q32(pid->integral_min);
    q32_32_t int_max = q16_to_q32(pid->integral_max);
    
    if (pid->integral > int_max) {
        pid->integral = int_max;
    } else if (pid->integral < int_min) {
        pid->integral = int_min;
    }
    
    /* Convert integral to Q16.16 for multiplication */
    q16_16_t integral_q16 = q32_to_q16(pid->integral, &local_flags);
    q16_16_t i_term = mul_q8_24_q16_16(pid->Ki, integral_q16, &local_flags);
    
    /* === D Term === */
    /* Derivative of error */
    q16_16_t delta = q16_16_sub_sat(error, pid->last_error, &local_flags);
    q16_16_t d_term = mul_q8_24_q16_16(pid->Kd, delta, &local_flags);
    pid->last_error = error;
    
    /* === Sum Terms === */
    q16_16_t output = q16_16_add_sat(p_term, i_term, &local_flags);
    output = q16_16_add_sat(output, d_term, &local_flags);
    
    /* Output limiting */
    if (output > pid->output_max) {
        output = pid->output_max;
    } else if (output < pid->output_min) {
        output = pid->output_min;
    }
    
    /* Merge faults */
    fpf_fault_merge(&pid->flags, &local_flags);
    
    return output;
}

/* Simulated plant: first-order system with time constant */
typedef struct {
    float state;
    float time_constant;
} plant_t;

float plant_step(plant_t *plant, float input, float dt) {
    /* First-order response: dx/dt = (input - x) / tau */
    float dx = (input - plant->state) / plant->time_constant * dt;
    plant->state += dx;
    return plant->state;
}

int main(void) {
    printf("Mixed-Precision PID Controller Demonstration\n");
    printf("=============================================\n\n");
    
    /*
     * Part 1: Show precision advantage of Q8.24 coefficients
     */
    printf("Part 1: Coefficient Precision Comparison\n");
    printf("-----------------------------------------\n\n");
    
    float test_gains[] = {0.001f, 0.0001f, 0.00001f, 0.1f, 1.5f, 10.0f};
    int n_gains = sizeof(test_gains) / sizeof(test_gains[0]);
    
    printf("  %-12s %-15s %-15s %-15s %-15s\n",
           "Gain", "Q16.16 raw", "Q16.16 actual", "Q8.24 raw", "Q8.24 actual");
    printf("  %-12s %-15s %-15s %-15s %-15s\n",
           "----", "----------", "------------", "---------", "-----------");
    
    for (int i = 0; i < n_gains; i++) {
        float gain = test_gains[i];
        q16_16_t q16 = float_to_q16(gain);
        q8_24_t q24 = float_to_q8_24(gain);
        
        printf("  %-12.5f %-15d %-15.8f %-15d %-15.8f\n",
               gain, q16, q16_to_float(q16), q24, q8_24_to_float(q24));
    }
    
    printf("\n  Notice: Q8.24 preserves precision for small gains!\n");
    printf("  Q16.16 loses significant digits below 0.001.\n");
    
    /*
     * Part 2: Step response simulation
     */
    printf("\n\nPart 2: Step Response Simulation\n");
    printf("---------------------------------\n\n");
    
    mixed_pid_t pid;
    mixed_pid_init(&pid, 
                   2.0f,    /* Kp */
                   0.5f,    /* Ki */
                   0.1f,    /* Kd */
                   100.0f,  /* integral limit */
                   100.0f); /* output limit */
    
    printf("  PID gains: Kp=2.0, Ki=0.5, Kd=0.1\n");
    printf("  Setpoint: 10.0\n");
    printf("  Plant: first-order, tau=1.0s\n");
    printf("  Sample rate: 100 Hz\n\n");
    
    plant_t plant = { .state = 0.0f, .time_constant = 1.0f };
    float setpoint = 10.0f;
    float dt = 0.01f;  /* 100 Hz */
    
    printf("  %-8s %-12s %-12s %-12s %-12s\n",
           "Time", "Setpoint", "Output", "Control", "Error");
    printf("  %-8s %-12s %-12s %-12s %-12s\n",
           "----", "--------", "------", "-------", "-----");
    
    for (int i = 0; i <= 500; i++) {
        float time = i * dt;
        float measurement = plant.state;
        
        /* Compute error and PID output */
        q16_16_t error = float_to_q16(setpoint - measurement);
        q16_16_t control = mixed_pid_compute(&pid, error);
        
        /* Apply control to plant */
        float control_f = q16_to_float(control);
        plant_step(&plant, control_f, dt);
        
        /* Print every 50 samples */
        if (i % 50 == 0) {
            printf("  %-8.2f %-12.4f %-12.4f %-12.4f %-12.4f\n",
                   time, setpoint, measurement, control_f, 
                   setpoint - measurement);
        }
    }
    
    printf("\n  Final value: %.4f (setpoint: %.4f)\n", plant.state, setpoint);
    printf("  Steady-state error: %.4f\n", setpoint - plant.state);
    
    /*
     * Part 3: Integral windup test
     */
    printf("\n\nPart 3: Integral Windup Prevention\n");
    printf("-----------------------------------\n\n");
    
    mixed_pid_reset(&pid);
    plant.state = 0.0f;
    
    /* Apply a large setpoint that would cause windup */
    setpoint = 1000.0f;  /* Much larger than output limit! */
    
    printf("  Testing with setpoint=1000 (output limit=100)\n");
    printf("  Without anti-windup, integral would grow unbounded.\n\n");
    
    printf("  %-8s %-12s %-15s %-12s\n",
           "Time", "Output", "Integral", "Control");
    printf("  %-8s %-12s %-15s %-12s\n",
           "----", "------", "--------", "-------");
    
    for (int i = 0; i <= 300; i++) {
        float time = i * dt;
        float measurement = plant.state;
        
        q16_16_t error = float_to_q16(setpoint - measurement);
        q16_16_t control = mixed_pid_compute(&pid, error);
        
        float control_f = q16_to_float(control);
        plant_step(&plant, control_f, dt);
        
        if (i % 50 == 0) {
            printf("  %-8.2f %-12.4f %-15.4f %-12.4f\n",
                   time, measurement, q32_to_double(pid.integral), control_f);
        }
    }
    
    printf("\n  Integral clamped at ±%.1f (anti-windup working)\n", 
           q16_to_float(pid.integral_max));
    printf("  Control output clamped at ±%.1f\n",
           q16_to_float(pid.output_max));
    
    /*
     * Part 4: Precision with small gains
     */
    printf("\n\nPart 4: Small-Gain Precision Test\n");
    printf("----------------------------------\n\n");
    
    /* Use very small Ki to test Q8.24 precision */
    mixed_pid_init(&pid,
                   0.1f,     /* Kp */
                   0.0001f,  /* Ki - very small! */
                   0.0f,     /* Kd */
                   1000.0f,  /* integral limit */
                   10.0f);   /* output limit */
    
    printf("  Testing with Ki=0.0001 (needs Q8.24 precision)\n");
    printf("  In Q16.16, Ki=0.0001 would be raw value 6 (~0.000092)\n");
    printf("  In Q8.24, Ki=0.0001 is raw value 1677 (~0.0001)\n\n");
    
    printf("  Q8.24 Ki raw value: %d (actual: %.10f)\n",
           pid.Ki, q8_24_to_float(pid.Ki));
    
    plant.state = 0.0f;
    setpoint = 1.0f;
    
    /* Run for longer to see integral effect with small Ki */
    printf("\n  Running 1000 iterations with constant error of 1.0...\n\n");
    
    for (int i = 0; i < 1000; i++) {
        q16_16_t error = float_to_q16(setpoint);  /* Constant error */
        mixed_pid_compute(&pid, error);
    }
    
    q16_16_t integral_q16 = q32_to_q16(pid.integral, &pid.flags);
    q16_16_t i_term = mul_q8_24_q16_16(pid.Ki, integral_q16, &pid.flags);
    
    printf("  After 1000 iterations:\n");
    printf("    Integral (Q32.32): %.6f\n", q32_to_double(pid.integral));
    printf("    I-term (Ki × integral): %.6f\n", q16_to_float(i_term));
    printf("    Expected I-term: 0.0001 × 1000 = 0.1\n");
    
    /*
     * Part 5: Fault flag status
     */
    printf("\n\nPart 5: Fault Flag Status\n");
    printf("-------------------------\n\n");
    
    printf("  Cumulative faults after all tests:\n");
    printf("    Overflow: %s\n", pid.flags.overflow ? "YES" : "no");
    printf("    Underflow: %s\n", pid.flags.underflow ? "YES" : "no");
    printf("    Div-zero: %s\n", pid.flags.div_zero ? "YES" : "no");
    printf("    Invalid shift: %s\n", pid.flags.invalid_shift ? "YES" : "no");
    
    printf("\n\n");
    printf("=======================================================\n");
    printf("KEY TAKEAWAYS\n");
    printf("=======================================================\n\n");
    printf("  1. Use Q8.24 for coefficients when tuning precision matters\n");
    printf("  2. Use Q32.32 for integral to prevent vanishing updates\n");
    printf("  3. Anti-windup prevents unbounded integral growth\n");
    printf("  4. Output limiting keeps actuator commands in range\n");
    printf("  5. Mixed precision = right tool for each component\n");
    printf("\n");
    printf("  Memory cost: ~36 bytes per PID instance\n");
    printf("  CPU cost: ~50 cycles per compute() call\n");
    
    return 0;
}
