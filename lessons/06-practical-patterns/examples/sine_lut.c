/**
 * sine_lut.c
 * 
 * Demonstrates lookup table with linear interpolation (LERP) for
 * deterministic sine/cosine without floating-point trig functions.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  06 - Practical Patterns
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <math.h>

typedef int32_t q16_16_t;
typedef int16_t q1_15_t;

#define Q16_16_FRAC_BITS 16
#define Q16_16_SCALE     (1 << Q16_16_FRAC_BITS)
#define Q16_16_ONE       (1 << Q16_16_FRAC_BITS)

#define Q1_15_FRAC_BITS  15
#define Q1_15_SCALE      (1 << Q1_15_FRAC_BITS)

/* PI in Q16.16 (π ≈ 3.14159) */
#define Q16_16_PI        205887    /* 3.14159 * 65536 */
#define Q16_16_2PI       411775    /* 6.28318 * 65536 */
#define Q16_16_HALF_PI   102944    /* 1.57080 * 65536 */

/*
 * Sine lookup table: 257 entries covering 0 to 90 degrees (0 to π/2)
 * Stored as Q1.15 (range -1 to +1, resolution ~0.00003)
 * 
 * Entry i represents sin(i * 90° / 256) = sin(i * π / 512)
 * 
 * Generated with: q1_15 = round(sin(i * π / 512) * 32767)
 */
static const q1_15_t sine_table[257] = {
        0,   201,   402,   603,   804,  1005,  1206,  1406,
     1607,  1808,  2009,  2209,  2410,  2610,  2811,  3011,
     3211,  3411,  3611,  3811,  4011,  4210,  4409,  4608,
     4807,  5006,  5205,  5403,  5601,  5799,  5997,  6195,
     6392,  6589,  6786,  6982,  7179,  7375,  7571,  7766,
     7961,  8156,  8351,  8545,  8739,  8932,  9126,  9319,
     9511,  9703,  9895, 10087, 10278, 10469, 10659, 10849,
    11038, 11227, 11416, 11604, 11792, 11980, 12166, 12353,
    12539, 12724, 12909, 13094, 13278, 13462, 13645, 13827,
    14009, 14191, 14372, 14552, 14732, 14911, 15090, 15268,
    15446, 15623, 15799, 15975, 16150, 16325, 16499, 16672,
    16845, 17017, 17189, 17360, 17530, 17699, 17868, 18036,
    18204, 18371, 18537, 18702, 18867, 19031, 19194, 19357,
    19519, 19680, 19840, 20000, 20159, 20317, 20474, 20631,
    20787, 20942, 21096, 21249, 21402, 21554, 21705, 21855,
    22004, 22153, 22301, 22448, 22594, 22739, 22883, 23027,
    23169, 23311, 23452, 23592, 23731, 23869, 24006, 24143,
    24278, 24413, 24546, 24679, 24811, 24942, 25072, 25201,
    25329, 25456, 25582, 25707, 25831, 25954, 26077, 26198,
    26318, 26437, 26556, 26673, 26789, 26905, 27019, 27132,
    27244, 27355, 27466, 27575, 27683, 27790, 27896, 28001,
    28105, 28208, 28309, 28410, 28510, 28608, 28706, 28802,
    28897, 28992, 29085, 29177, 29268, 29358, 29446, 29534,
    29621, 29706, 29790, 29873, 29955, 30036, 30116, 30195,
    30272, 30349, 30424, 30498, 30571, 30643, 30713, 30783,
    30851, 30918, 30984, 31049, 31113, 31175, 31236, 31297,
    31356, 31413, 31470, 31525, 31580, 31633, 31684, 31735,
    31785, 31833, 31880, 31926, 31970, 32014, 32056, 32097,
    32137, 32176, 32213, 32249, 32284, 32318, 32350, 32382,
    32412, 32441, 32468, 32495, 32520, 32544, 32567, 32588,
    32609, 32628, 32646, 32662, 32678, 32692, 32705, 32717,
    32727, 32736, 32744, 32751, 32757, 32761, 32764, 32766,
    32767
};

/* Conversion helpers */
static inline q16_16_t float_to_q16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}

static inline float q16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}

static inline float q1_15_to_float(q1_15_t q) {
    return (float)q / Q1_15_SCALE;
}

/**
 * Normalise angle to [0, 2π) in Q16.16
 */
static inline q16_16_t normalise_angle(q16_16_t angle) {
    /* Handle negative angles */
    while (angle < 0) {
        angle += Q16_16_2PI;
    }
    /* Handle angles >= 2π */
    while (angle >= Q16_16_2PI) {
        angle -= Q16_16_2PI;
    }
    return angle;
}

/**
 * Fixed-point sine using lookup table with linear interpolation.
 * 
 * Input:  angle in Q16.16 radians
 * Output: sin(angle) in Q16.16 (range approximately -1 to +1)
 * 
 * Method:
 * 1. Normalise angle to [0, 2π)
 * 2. Determine quadrant and map to [0, π/2]
 * 3. Index into table + LERP for fractional part
 * 4. Apply sign based on quadrant
 */
q16_16_t fpf_sin(q16_16_t angle) {
    /* Normalise to [0, 2π) */
    angle = normalise_angle(angle);
    
    /* Determine quadrant (0-3) */
    int quadrant = 0;
    q16_16_t reduced = angle;
    
    if (angle >= Q16_16_HALF_PI * 3) {
        /* Quadrant 4: 3π/2 to 2π → sin negative, use (2π - angle) */
        quadrant = 3;
        reduced = Q16_16_2PI - angle;
    } else if (angle >= Q16_16_PI) {
        /* Quadrant 3: π to 3π/2 → sin negative, use (angle - π) */
        quadrant = 2;
        reduced = angle - Q16_16_PI;
    } else if (angle >= Q16_16_HALF_PI) {
        /* Quadrant 2: π/2 to π → sin positive, use (π - angle) */
        quadrant = 1;
        reduced = Q16_16_PI - angle;
    }
    /* else Quadrant 1: 0 to π/2 → sin positive, use angle as is */
    
    /* Map reduced angle [0, π/2] to table index [0, 256]
     * 
     * We want: index = (reduced / (π/2)) * 256
     * 
     * reduced is Q16.16, so reduced = real_angle * 65536
     * π/2 in Q16.16 = Q16_16_HALF_PI = 102944
     * 
     * index = (reduced * 256) / Q16_16_HALF_PI
     * 
     * To get sub-index precision (for LERP), we compute:
     * scaled = (reduced * 256 * 65536) / Q16_16_HALF_PI
     * Then index = scaled >> 16, frac = scaled & 0xFFFF
     */
    uint64_t scaled = ((uint64_t)reduced * 256 * 65536) / Q16_16_HALF_PI;
    
    /* Extract integer index and fractional part */
    uint32_t index = (uint32_t)(scaled >> 16);
    if (index > 255) index = 255;  /* Clamp to valid range */
    
    uint32_t frac = (uint32_t)(scaled & 0xFFFF);  /* Fractional part, 16 bits */
    
    /* Lookup adjacent values (Q1.15 format: -32768 to +32767 represents -1 to +1) */
    int32_t y0 = sine_table[index];
    int32_t y1 = sine_table[index + 1];
    
    /* Linear interpolation: y0 + frac * (y1 - y0) / 65536 */
    int32_t diff = y1 - y0;
    int32_t interp = y0 + ((diff * (int32_t)frac) >> 16);
    
    /* Convert Q1.15 to Q16.16
     * Q1.15: value/32768 gives real number in [-1, 1)
     * Q16.16: value/65536 gives real number
     * So: Q16.16_value = Q1.15_value * 2
     */
    q16_16_t result = (q16_16_t)(interp * 2);
    
    /* Apply sign for quadrants 3 and 4 */
    if (quadrant == 2 || quadrant == 3) {
        result = -result;
    }
    
    return result;
}

/**
 * Fixed-point cosine: cos(x) = sin(x + π/2)
 */
q16_16_t fpf_cos(q16_16_t angle) {
    return fpf_sin(angle + Q16_16_HALF_PI);
}

/**
 * Generate a sine wave at a given frequency.
 * 
 * phase: current phase in Q16.16 radians
 * phase_increment: 2π * frequency / sample_rate in Q16.16
 */
typedef struct {
    q16_16_t phase;
    q16_16_t phase_increment;
} sine_oscillator_t;

void sine_osc_init(sine_oscillator_t *osc, float frequency, float sample_rate) {
    osc->phase = 0;
    osc->phase_increment = float_to_q16(2.0f * 3.14159265f * frequency / sample_rate);
}

q16_16_t sine_osc_next(sine_oscillator_t *osc) {
    q16_16_t sample = fpf_sin(osc->phase);
    
    /* Advance phase */
    osc->phase += osc->phase_increment;
    if (osc->phase >= Q16_16_2PI) {
        osc->phase -= Q16_16_2PI;
    }
    
    return sample;
}

int main(void) {
    printf("Sine Lookup Table with LERP Demonstration\n");
    printf("=========================================\n\n");
    
    /*
     * Part 1: Basic sine/cosine comparison with floating-point
     */
    printf("Part 1: Accuracy Comparison (Fixed vs Float)\n");
    printf("---------------------------------------------\n\n");
    
    printf("  %-12s %-12s %-12s %-12s\n", 
           "Angle", "Float sin", "Fixed sin", "Error");
    printf("  %-12s %-12s %-12s %-12s\n",
           "-----", "---------", "---------", "-----");
    
    float test_angles[] = {0.0f, 0.5f, 1.0f, 1.5707963f, 2.0f, 3.14159f, 4.0f, 5.0f, 6.0f};
    int n_tests = sizeof(test_angles) / sizeof(test_angles[0]);
    
    double max_error = 0.0;
    double sum_error = 0.0;
    
    for (int i = 0; i < n_tests; i++) {
        float angle = test_angles[i];
        float float_sin = sinf(angle);
        
        q16_16_t fixed_angle = float_to_q16(angle);
        q16_16_t fixed_sin = fpf_sin(fixed_angle);
        float fixed_sin_f = q16_to_float(fixed_sin);
        
        float error = fixed_sin_f - float_sin;
        double abs_error = fabs(error);
        
        if (abs_error > max_error) max_error = abs_error;
        sum_error += abs_error;
        
        printf("  %-12.4f %-12.6f %-12.6f %+.6f\n",
               angle, float_sin, fixed_sin_f, error);
    }
    
    printf("\n  Max error: %.6f\n", max_error);
    printf("  Avg error: %.6f\n", sum_error / n_tests);
    
    /*
     * Part 2: Cosine test
     */
    printf("\n\nPart 2: Cosine Verification\n");
    printf("---------------------------\n\n");
    
    printf("  %-12s %-12s %-12s %-12s\n",
           "Angle", "Float cos", "Fixed cos", "Error");
    printf("  %-12s %-12s %-12s %-12s\n",
           "-----", "---------", "---------", "-----");
    
    for (int i = 0; i < n_tests; i++) {
        float angle = test_angles[i];
        float float_cos = cosf(angle);
        
        q16_16_t fixed_angle = float_to_q16(angle);
        q16_16_t fixed_cos = fpf_cos(fixed_angle);
        float fixed_cos_f = q16_to_float(fixed_cos);
        
        float error = fixed_cos_f - float_cos;
        
        printf("  %-12.4f %-12.6f %-12.6f %+.6f\n",
               angle, float_cos, fixed_cos_f, error);
    }
    
    /*
     * Part 3: Identity verification: sin²(x) + cos²(x) = 1
     */
    printf("\n\nPart 3: Identity Verification (sin² + cos² = 1)\n");
    printf("-----------------------------------------------\n\n");
    
    printf("  %-12s %-12s %-12s %-12s %-12s\n",
           "Angle", "sin²", "cos²", "Sum", "Error");
    printf("  %-12s %-12s %-12s %-12s %-12s\n",
           "-----", "----", "----", "---", "-----");
    
    for (int i = 0; i < n_tests; i++) {
        float angle = test_angles[i];
        q16_16_t fixed_angle = float_to_q16(angle);
        
        q16_16_t s = fpf_sin(fixed_angle);
        q16_16_t c = fpf_cos(fixed_angle);
        
        /* s² + c² in Q16.16 */
        int64_t s2 = ((int64_t)s * (int64_t)s) >> 16;
        int64_t c2 = ((int64_t)c * (int64_t)c) >> 16;
        int64_t sum = s2 + c2;
        
        float sum_f = (float)sum / Q16_16_SCALE;
        float error = sum_f - 1.0f;
        
        printf("  %-12.4f %-12.6f %-12.6f %-12.6f %+.6f\n",
               angle, 
               (float)s2 / Q16_16_SCALE,
               (float)c2 / Q16_16_SCALE,
               sum_f, error);
    }
    
    /*
     * Part 4: Sine wave oscillator
     */
    printf("\n\nPart 4: Sine Wave Oscillator (10 Hz @ 1000 Hz sample rate)\n");
    printf("---------------------------------------------------------\n\n");
    
    sine_oscillator_t osc;
    sine_osc_init(&osc, 10.0f, 1000.0f);  /* 10 Hz tone at 1 kHz sample rate */
    
    printf("  Phase increment: %.6f rad/sample\n", q16_to_float(osc.phase_increment));
    printf("  (Should be 2π × 10 / 1000 ≈ 0.0628)\n\n");
    
    printf("  First 25 samples (1/4 cycle):\n\n");
    printf("  %-8s %-12s %-12s\n", "Sample", "Phase", "Output");
    printf("  %-8s %-12s %-12s\n", "------", "-----", "------");
    
    for (int i = 0; i < 25; i++) {
        float phase = q16_to_float(osc.phase);
        q16_16_t sample = sine_osc_next(&osc);
        float output = q16_to_float(sample);
        
        printf("  %-8d %-12.4f %-12.6f\n", i, phase, output);
    }
    
    /*
     * Part 5: Full cycle verification
     */
    printf("\n\nPart 5: Full Cycle Verification (100 samples @ 1 Hz, 100 Hz SR)\n");
    printf("--------------------------------------------------------------\n\n");
    
    sine_osc_init(&osc, 1.0f, 100.0f);  /* 1 Hz at 100 Hz = exactly 100 samples per cycle */
    
    /* Sample at key points: 0, 25, 50, 75, 100 (0°, 90°, 180°, 270°, 360°) */
    printf("  %-10s %-10s %-12s %-12s\n", "Sample", "Degrees", "Expected", "Actual");
    printf("  %-10s %-10s %-12s %-12s\n", "------", "-------", "--------", "------");
    
    for (int i = 0; i <= 100; i++) {
        q16_16_t sample = sine_osc_next(&osc);
        
        if (i == 0 || i == 25 || i == 50 || i == 75 || i == 100) {
            float expected;
            int degrees = (i * 360) / 100;
            
            switch (i) {
                case 0:   expected = 0.0f; break;
                case 25:  expected = 1.0f; break;
                case 50:  expected = 0.0f; break;
                case 75:  expected = -1.0f; break;
                case 100: expected = 0.0f; break;
                default:  expected = 0.0f;
            }
            
            printf("  %-10d %-10d %-12.6f %-12.6f\n",
                   i, degrees, expected, q16_to_float(sample));
        }
    }
    
    printf("\n\n");
    printf("=======================================================\n");
    printf("KEY TAKEAWAYS\n");
    printf("=======================================================\n\n");
    printf("  1. Lookup tables eliminate floating-point trig entirely\n");
    printf("  2. LERP between table entries improves accuracy cheaply\n");
    printf("  3. Store only one quadrant; derive others by symmetry\n");
    printf("  4. 256-entry table gives ~0.1%% accuracy (good enough for control)\n");
    printf("  5. Result is deterministic across all platforms\n");
    printf("\n");
    printf("  Memory cost: 257 × 2 bytes = 514 bytes\n");
    printf("  Speed: ~20 cycles (vs ~100+ for float sin())\n");
    
    return 0;
}
