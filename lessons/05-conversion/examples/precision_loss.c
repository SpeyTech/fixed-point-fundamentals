/**
 * precision_loss.c
 * 
 * Visualises exactly which bits are lost when converting between
 * fixed-point formats. Shows the RNE decision point.
 * 
 * Part of: Fixed-Point Fundamentals
 * Lesson:  05 - Conversion
 * 
 * Copyright (c) 2026 William Murray. MIT License.
 */

#include <stdio.h>
#include <stdint.h>
#include <limits.h>

typedef int32_t q16_16_t;
typedef int32_t q8_24_t;

#define Q16_16_FRAC_BITS  16
#define Q8_24_FRAC_BITS   24

#define Q16_16_SCALE  (1 << 16)
#define Q8_24_SCALE   (1L << 24)

/* Print binary representation */
void print_binary(uint32_t val, int bits, int highlight_start, int highlight_end) {
    for (int i = bits - 1; i >= 0; i--) {
        if (i == highlight_end - 1 && highlight_start != highlight_end) {
            printf("[");
        }
        printf("%c", (val & (1U << i)) ? '1' : '0');
        if (i == highlight_start && highlight_start != highlight_end) {
            printf("]");
        }
        if (i > 0 && i % 8 == 0) {
            printf(" ");
        }
    }
}

/* RNE shift */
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

int main(void) {
    printf("Precision Loss Visualisation\n");
    printf("============================\n\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 1: Q8.24 → Q16.16 (Losing 8 bits of precision)\n");
    printf("----------------------------------------------------\n\n");
    
    printf("Q8.24 format:  [S IIIIIII] [FFFFFFFF FFFFFFFF FFFFFFFF]\n");
    printf("                sign+int    24 fractional bits\n\n");
    
    printf("Q16.16 format: [S IIIIIII IIIIIIII] [FFFFFFFF FFFFFFFF]\n");
    printf("                sign + 15 int bits   16 fractional bits\n\n");
    
    printf("When converting Q8.24 → Q16.16, the lower 8 fractional bits are lost.\n");
    printf("RNE examines these bits to decide rounding.\n\n");
    
    /* Create some Q8.24 values with different lower 8-bit patterns */
    struct {
        q8_24_t value;
        const char *description;
    } test_cases[] = {
        /* value = integer_part * 2^24 + fractional_part */
        /* Let's create 1.0 + various fractional amounts */
        
        /* 1.0 exactly */
        {(q8_24_t)(1.0f * Q8_24_SCALE), "1.0 exactly"},
        
        /* 1.0 + small amount (lower 8 bits = 0x40, less than half) */
        {(q8_24_t)(1.0f * Q8_24_SCALE) + 0x40, "1.0 + 0x40 (< half)"},
        
        /* 1.0 + half (lower 8 bits = 0x80, exactly half) */
        {(q8_24_t)(1.0f * Q8_24_SCALE) + 0x80, "1.0 + 0x80 (= half, result even)"},
        
        /* 1.0 + more than half (lower 8 bits = 0xC0) */
        {(q8_24_t)(1.0f * Q8_24_SCALE) + 0xC0, "1.0 + 0xC0 (> half)"},
        
        /* 1.5 (Q16.16 bit 0 = 0, so even) + half */
        {(q8_24_t)(1.5f * Q8_24_SCALE) + 0x80, "1.5 + 0x80 (= half, Q16 even)"},
        
        /* 1.5 + small offset to make Q16.16 odd, then + half */
        {(q8_24_t)(1.5f * Q8_24_SCALE) + 0x100 + 0x80, "1.5+ε + 0x80 (= half, Q16 odd)"},
    };
    int n_tests = sizeof(test_cases) / sizeof(test_cases[0]);
    
    printf("  %-30s %-14s %-14s %s\n", "Description", "Q8.24", "Q16.16", "Lost Bits → Decision");
    printf("  %-30s %-14s %-14s %s\n", "-----------", "-----", "------", "-------------------");
    
    for (int i = 0; i < n_tests; i++) {
        q8_24_t q8 = test_cases[i].value;
        
        /* Extract the lower 8 bits (what will be lost) */
        uint32_t lost_bits = q8 & 0xFF;
        uint32_t half = 0x80;
        
        /* Truncate */
        q16_16_t q16_trunc = q8 >> 8;
        
        /* RNE */
        q16_16_t q16_rne = (q16_16_t)rne_shift((int64_t)q8, 8);
        
        /* Determine RNE decision */
        const char *decision;
        if (lost_bits < half) {
            decision = "down";
        } else if (lost_bits > half) {
            decision = "UP";
        } else {
            /* Exactly half - check if result is even */
            if (q16_trunc & 1) {
                decision = "UP (tie→even)";
            } else {
                decision = "down (tie→even)";
            }
        }
        
        printf("  %-30s %-14d %-14d 0x%02X → %s\n",
               test_cases[i].description, q8, q16_rne, lost_bits, decision);
    }
    
    printf("\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 2: Bit-Level Visualisation\n");
    printf("-------------------------------\n\n");
    
    q8_24_t example = (q8_24_t)(1.0f * Q8_24_SCALE) + 0x123456;  /* 1.0 + some fraction */
    
    printf("Example: Q8.24 value with fractional part 0x123456\n\n");
    
    printf("Q8.24 (32 bits):\n");
    printf("  Binary: ");
    print_binary((uint32_t)example, 32, 0, 8);
    printf("\n");
    printf("          ");
    printf("SIIIIIIII FFFFFFFF FFFFFFFF [LLLLLLLL]\n");
    printf("                             ^^^^^^^^ lost (8 bits)\n\n");
    
    uint32_t kept = (example >> 8) & 0xFFFF;  /* 16 fractional bits kept */
    uint32_t lost = example & 0xFF;           /* 8 bits lost */
    
    printf("  Kept fractional bits:  0x%04X (%d)\n", kept, kept);
    printf("  Lost fractional bits:  0x%02X (%d)\n", lost, lost);
    printf("  Half threshold:        0x80 (128)\n");
    printf("  Decision: lost (0x%02X) %s half (0x80) → %s\n",
           lost,
           lost > 0x80 ? ">" : (lost < 0x80 ? "<" : "="),
           lost > 0x80 ? "round UP" : (lost < 0x80 ? "round down" : "tie to even"));
    
    printf("\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 3: Q16.16 → Q8.24 (Gaining 8 bits, Losing Range)\n");
    printf("-----------------------------------------------------\n\n");
    
    printf("When converting Q16.16 → Q8.24:\n");
    printf("  - We GAIN 8 bits of precision (shift left by 8)\n");
    printf("  - We LOSE range: Q16.16 max ~32768, Q8.24 max ~128\n");
    printf("  - Values >= 128.0 MUST saturate\n\n");
    
    float range_tests[] = {0.5f, 50.0f, 100.0f, 127.9f, 128.0f, 200.0f, 1000.0f};
    int n_range = sizeof(range_tests) / sizeof(range_tests[0]);
    
    printf("  %-10s %-14s %-14s %-14s %s\n", "Value", "Q16.16", "→ Q8.24", "Back", "Status");
    printf("  %-10s %-14s %-14s %-14s %s\n", "-----", "------", "-------", "----", "------");
    
    for (int i = 0; i < n_range; i++) {
        float f = range_tests[i];
        q16_16_t q16 = (q16_16_t)(f * Q16_16_SCALE);
        
        /* Convert to Q8.24 with saturation check */
        q8_24_t q8;
        const char *status;
        
        /* 128.0 in Q16.16 = 128 * 65536 = 8388608 */
        if (q16 >= 8388608) {
            q8 = INT32_MAX;
            status = "SATURATED";
        } else if (q16 < -8388608) {
            q8 = INT32_MIN;
            status = "SATURATED";
        } else {
            q8 = (q8_24_t)(q16 << 8);
            status = "OK";
        }
        
        float back = (float)q8 / Q8_24_SCALE;
        
        printf("  %-10.1f %-14d %-14d %-14.4f %s\n", f, q16, q8, back, status);
    }
    
    printf("\n");
    
    /* ─────────────────────────────────────────────────────────────────────── */
    printf("Part 4: The Complete Picture\n");
    printf("----------------------------\n\n");
    
    printf("Conversion summary:\n\n");
    printf("  Format     Frac Bits   Range              Precision\n");
    printf("  ------     ---------   -----              ---------\n");
    printf("  Q1.15      15          [-1, +1)           3.05e-5\n");
    printf("  Q16.16     16          [-32768, +32768)   1.53e-5\n");
    printf("  Q8.24      24          [-128, +128)       5.96e-8\n");
    printf("  Q32.32     32          [-2.1B, +2.1B)     2.33e-10\n");
    printf("\n");
    
    printf("  Gaining precision (shift left):  Safe if range allows\n");
    printf("  Losing precision (shift right):  Apply RNE to lost bits\n");
    printf("  Gaining range:                   Always safe\n");
    printf("  Losing range:                    Must saturate\n");
    printf("\n");
    
    printf("  The 'danger zone' is Q32.32 → Q16.16:\n");
    printf("    - Lose 16 bits precision (apply RNE)\n");
    printf("    - Lose range from ±2.1B to ±32768 (must saturate)\n");
    printf("    - Double jeopardy!\n");
    
    return 0;
}
