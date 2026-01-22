/**
 * format_selector.c
 * 
 * Interactive tool that recommends Q formats based on signal characteristics.
 * Demonstrates the decision framework for format selection.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  07 - When to Use What
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <float.h>

/*
 * Q Format Characteristics
 */
typedef struct {
    const char *name;
    int total_bits;
    int frac_bits;
    double min_value;
    double max_value;
    double precision;
    const char *typical_use;
} q_format_info_t;

static const q_format_info_t formats[] = {
    {
        .name = "Q1.15",
        .total_bits = 16,
        .frac_bits = 15,
        .min_value = -1.0,
        .max_value = 0.999969482421875,  /* (2^15 - 1) / 2^15 */
        .precision = 1.0 / 32768.0,       /* 2^-15 ≈ 0.0000305 */
        .typical_use = "Normalised signals, audio, DSP coefficients"
    },
    {
        .name = "Q8.24",
        .total_bits = 32,
        .frac_bits = 24,
        .min_value = -128.0,
        .max_value = 127.99999994039536,  /* (2^31 - 1) / 2^24 */
        .precision = 1.0 / 16777216.0,    /* 2^-24 ≈ 0.0000000596 */
        .typical_use = "PID coefficients, high-precision small values"
    },
    {
        .name = "Q16.16",
        .total_bits = 32,
        .frac_bits = 16,
        .min_value = -32768.0,
        .max_value = 32767.99998474121,   /* (2^31 - 1) / 2^16 */
        .precision = 1.0 / 65536.0,       /* 2^-16 ≈ 0.0000153 */
        .typical_use = "General purpose, sensor data, positions"
    },
    {
        .name = "Q32.32",
        .total_bits = 64,
        .frac_bits = 32,
        .min_value = -2147483648.0,
        .max_value = 2147483647.9999999998,
        .precision = 1.0 / 4294967296.0,  /* 2^-32 ≈ 0.000000000233 */
        .typical_use = "Accumulators, sums (ADD/SUB ONLY - no mul/div!)"
    }
};

#define NUM_FORMATS (sizeof(formats) / sizeof(formats[0]))

/*
 * Print format details
 */
void print_format_details(const q_format_info_t *fmt) {
    printf("  %-8s  %2d bits  Range: [%.2f, %.2f]  Precision: %.10f\n",
           fmt->name, fmt->total_bits, 
           fmt->min_value, fmt->max_value, fmt->precision);
    printf("            Typical use: %s\n", fmt->typical_use);
}

/*
 * Check if a format can represent the given range and precision
 */
int format_fits(const q_format_info_t *fmt, 
                double min_val, double max_val, double required_precision) {
    /* Check range */
    if (min_val < fmt->min_value || max_val > fmt->max_value) {
        return 0;  /* Range doesn't fit */
    }
    
    /* Check precision */
    if (required_precision < fmt->precision) {
        return 0;  /* Not enough precision */
    }
    
    return 1;  /* Fits! */
}

/*
 * Recommend a format based on signal characteristics
 */
const q_format_info_t* recommend_format(double min_val, double max_val, 
                                         double required_precision,
                                         int is_accumulator) {
    /* Special case: accumulators should use Q32.32 */
    if (is_accumulator) {
        return &formats[3];  /* Q32.32 */
    }
    
    /* Find the smallest format that fits */
    for (size_t i = 0; i < NUM_FORMATS - 1; i++) {  /* Exclude Q32.32 for non-accumulators */
        if (format_fits(&formats[i], min_val, max_val, required_precision)) {
            return &formats[i];
        }
    }
    
    /* Nothing fits - return Q32.32 as last resort (with warning) */
    return &formats[3];
}

/*
 * Calculate dynamic range in bits
 */
double calc_dynamic_range_bits(double max_val, double min_nonzero) {
    if (min_nonzero <= 0 || max_val <= 0) return 0;
    return log2(max_val / min_nonzero);
}

/*
 * Demo scenarios
 */
typedef struct {
    const char *name;
    const char *description;
    double min_val;
    double max_val;
    double precision;
    int is_accumulator;
} scenario_t;

static const scenario_t scenarios[] = {
    {
        .name = "Audio Sample",
        .description = "16-bit audio normalised to ±1.0",
        .min_val = -1.0,
        .max_val = 1.0,
        .precision = 0.0001,
        .is_accumulator = 0
    },
    {
        .name = "Temperature Sensor",
        .description = "Industrial sensor, -40°C to +125°C, 0.1°C resolution",
        .min_val = -40.0,
        .max_val = 125.0,
        .precision = 0.1,
        .is_accumulator = 0
    },
    {
        .name = "PID Coefficient (Ki)",
        .description = "Integral gain, typically 0.0001 to 10.0",
        .min_val = 0.0,
        .max_val = 10.0,
        .precision = 0.0000001,
        .is_accumulator = 0
    },
    {
        .name = "Angular Position",
        .description = "Servo angle in radians, ±2π",
        .min_val = -6.283185,
        .max_val = 6.283185,
        .precision = 0.0001,
        .is_accumulator = 0
    },
    {
        .name = "Running Sum",
        .description = "Accumulating 1M sensor readings",
        .min_val = -1000000.0,
        .max_val = 1000000.0,
        .precision = 0.001,
        .is_accumulator = 1
    },
    {
        .name = "Motor Encoder",
        .description = "Position counts, ±30000 with sub-count interpolation",
        .min_val = -30000.0,
        .max_val = 30000.0,
        .precision = 0.01,
        .is_accumulator = 0
    },
    {
        .name = "Normalized Weight",
        .description = "Neural network weight, typically ±1.0",
        .min_val = -1.0,
        .max_val = 1.0,
        .precision = 0.00001,
        .is_accumulator = 0
    },
    {
        .name = "Financial Amount",
        .description = "Currency in dollars, ±$10000 with sub-cent precision",
        .min_val = -10000.0,
        .max_val = 10000.0,
        .precision = 0.001,
        .is_accumulator = 0
    }
};

#define NUM_SCENARIOS (sizeof(scenarios) / sizeof(scenarios[0]))

int main(void) {
    printf("Fixed-Point Format Selector\n");
    printf("===========================\n\n");
    
    /*
     * Part 1: Format Reference
     */
    printf("Part 1: Available Formats\n");
    printf("-------------------------\n\n");
    
    printf("  %-8s  %-8s  %-25s  %-15s\n", 
           "Format", "Bits", "Range", "Precision");
    printf("  %-8s  %-8s  %-25s  %-15s\n",
           "------", "----", "-----", "---------");
    
    for (size_t i = 0; i < NUM_FORMATS; i++) {
        const q_format_info_t *f = &formats[i];
        char range_str[32];
        snprintf(range_str, sizeof(range_str), "[%.0f, %.0f]", 
                 f->min_value, f->max_value);
        printf("  %-8s  %-8d  %-25s  %.10f\n",
               f->name, f->total_bits, range_str, f->precision);
    }
    
    printf("\n  Note: Q32.32 is for accumulators only (add/sub). No mul/div in C99!\n");
    
    /*
     * Part 2: Scenario Analysis
     */
    printf("\n\nPart 2: Scenario Analysis\n");
    printf("-------------------------\n\n");
    
    for (size_t i = 0; i < NUM_SCENARIOS; i++) {
        const scenario_t *s = &scenarios[i];
        const q_format_info_t *rec = recommend_format(
            s->min_val, s->max_val, s->precision, s->is_accumulator);
        
        printf("  Scenario: %s\n", s->name);
        printf("    %s\n", s->description);
        printf("    Range: [%.6f, %.6f]\n", s->min_val, s->max_val);
        printf("    Required precision: %.10f\n", s->precision);
        if (s->is_accumulator) {
            printf("    Type: ACCUMULATOR (summing many values)\n");
        }
        printf("    → Recommended: %s\n", rec->name);
        printf("      %s\n", rec->typical_use);
        printf("\n");
    }
    
    /*
     * Part 3: The Decision Matrix
     */
    printf("\nPart 3: Quick Decision Matrix\n");
    printf("-----------------------------\n\n");
    
    printf("  ┌─────────────────────────────────────────────────────────────┐\n");
    printf("  │                    FORMAT SELECTION GUIDE                   │\n");
    printf("  ├─────────────────────────────────────────────────────────────┤\n");
    printf("  │  Signal Type              │  Format   │  Why                │\n");
    printf("  ├───────────────────────────┼───────────┼─────────────────────┤\n");
    printf("  │  Normalised (±1.0)        │  Q1.15    │  Max precision      │\n");
    printf("  │  Small coefficients       │  Q8.24    │  High precision     │\n");
    printf("  │  General sensor data      │  Q16.16   │  Good range/prec    │\n");
    printf("  │  Accumulators/sums        │  Q32.32   │  No overflow        │\n");
    printf("  └─────────────────────────────────────────────────────────────┘\n");
    
    /*
     * Part 4: Float vs Fixed Decision
     */
    printf("\n\nPart 4: Float vs Fixed Decision\n");
    printf("--------------------------------\n\n");
    
    printf("  USE FIXED-POINT WHEN:\n");
    printf("    ✓ Certification required (DO-178C, IEC 62304, ISO 26262)\n");
    printf("    ✓ No hardware FPU available\n");
    printf("    ✓ Bit-exact reproducibility needed\n");
    printf("    ✓ Formal verification required\n");
    printf("    ✓ WCET (worst-case execution time) must be bounded\n");
    printf("\n");
    printf("  USE FLOATING-POINT WHEN:\n");
    printf("    ✓ Rapid prototyping (convenience over correctness)\n");
    printf("    ✓ Dynamic range > 10 orders of magnitude\n");
    printf("    ✓ Hardware FPU available AND no determinism required\n");
    printf("    ✓ Heavy transcendental math (and LUTs not practical)\n");
    
    /*
     * Part 5: Precision Analysis Tool
     */
    printf("\n\nPart 5: Precision Analysis\n");
    printf("--------------------------\n\n");
    
    printf("  How many significant bits do you need?\n\n");
    
    printf("  %-20s %-15s %-15s %-15s\n",
           "Precision Required", "Bits Needed", "Q1.15 (15)", "Q16.16 (16)");
    printf("  %-20s %-15s %-15s %-15s\n",
           "------------------", "-----------", "----------", "-----------");
    
    double precisions[] = {0.1, 0.01, 0.001, 0.0001, 0.00001, 0.000001};
    int n_prec = sizeof(precisions) / sizeof(precisions[0]);
    
    for (int i = 0; i < n_prec; i++) {
        double p = precisions[i];
        int bits_needed = (int)ceil(-log2(p));
        const char *q1_15 = (bits_needed <= 15) ? "✓ OK" : "✗ NO";
        const char *q16_16 = (bits_needed <= 16) ? "✓ OK" : "✗ NO";
        
        printf("  %-20.6f %-15d %-15s %-15s\n",
               p, bits_needed, q1_15, q16_16);
    }
    
    printf("\n  Formula: bits_needed = ceil(-log2(precision))\n");
    
    /*
     * Part 6: The Golden Rules
     */
    printf("\n\nPart 6: The Golden Rules\n");
    printf("------------------------\n\n");
    
    printf("  1. MATCH FORMAT TO PURPOSE\n");
    printf("     Don't force everything into one Q format.\n");
    printf("     Use Q8.24 for coefficients, Q16.16 for state, Q32.32 for sums.\n");
    printf("\n");
    printf("  2. WIDEN FOR ACCUMULATION\n");
    printf("     Sum in Q32.32, convert to Q16.16 only at output.\n");
    printf("     Prevents the \"vanishing update\" problem.\n");
    printf("\n");
    printf("  3. RNE BY DEFAULT\n");
    printf("     Round-half-to-even prevents statistical bias.\n");
    printf("     Use truncation only when speed > accuracy.\n");
    printf("\n");
    printf("  4. ALWAYS TRACK FAULTS\n");
    printf("     Sticky flags catch overflow/underflow early.\n");
    printf("     Check at end of pipeline, not every operation.\n");
    printf("\n");
    printf("  5. PROVE BEFORE YOU CODE\n");
    printf("     Mathematical specification → Implementation → Test.\n");
    printf("     If you can't write the math, don't write the code.\n");
    
    printf("\n\n");
    printf("=======================================================\n");
    printf("COURSE COMPLETE\n");
    printf("=======================================================\n\n");
    printf("  You now have the knowledge to:\n");
    printf("    • Implement fixed-point arithmetic in strict C99\n");
    printf("    • Choose appropriate Q formats for your signals\n");
    printf("    • Build production-grade control systems\n");
    printf("    • Understand the path to formal certification\n");
    printf("\n");
    printf("  For production safety-critical systems, see:\n");
    printf("    https://github.com/SpeyTech/certifiable-inference\n");
    printf("\n");
    printf("  Thank you for learning with us.\n");
    
    return 0;
}
