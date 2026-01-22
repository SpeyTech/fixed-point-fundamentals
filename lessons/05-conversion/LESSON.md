# Lesson 05: Conversion

So far, your Q16.16 values live in isolation. Real systems mix formats:

- **Q1.15** for normalised audio input
- **Q32.32** for the internal accumulator
- **Q16.16** for the actuator output

Moving between these safely is harder than it looks.

---

## The Conversion Matrix

| From → To | Precision | Range | Action Required |
|-----------|-----------|-------|-----------------|
| Q16.16 → Q8.24 | Gaining | Losing | Shift left, **saturate** on overflow |
| Q8.24 → Q16.16 | Losing | Gaining | Shift right with **RNE** |
| Q16.16 → Q32.32 | Gaining | Gaining | Shift left (safe) |
| Q32.32 → Q16.16 | Losing | Losing | Shift right with RNE, **saturate** |
| int → fixed | N/A | Check range | Shift left, saturate |
| fixed → int | Losing | N/A | Shift right with rounding policy |

**Key insight:** Gaining precision is safe. Losing precision requires rounding. Losing range requires saturation.

---

## Integer ↔ Fixed-Point

### Integer to Fixed-Point

Shift left by F bits. Check for overflow.

```c
q16_16_t int_to_q16_16(int32_t i, fpf_fault_flags_t *flags) {
    /* Check if shift would overflow */
    if (i > (INT32_MAX >> 16) || i < (INT32_MIN >> 16)) {
        flags->overflow = 1;
        return (i > 0) ? INT32_MAX : INT32_MIN;
    }
    return (q16_16_t)(i << 16);
}
```

For Q16.16, the safe range is [-32768, 32767].

### Fixed-Point to Integer

Shift right by F bits. Choose your rounding policy.

```c
/* Truncating (fast, biased) */
int32_t q16_16_to_int_trunc(q16_16_t q) {
    return q >> 16;
}

/* RNE (unbiased) */
int32_t q16_16_to_int_rne(q16_16_t q) {
    int32_t integer_part = q >> 16;
    int32_t frac_part = q & 0xFFFF;
    int32_t half = 0x8000;
    
    if (frac_part > half) {
        return (q >= 0) ? integer_part + 1 : integer_part - 1;
    } else if (frac_part == half) {
        /* Tie: round to even */
        if (integer_part & 1) {
            return (q >= 0) ? integer_part + 1 : integer_part - 1;
        }
    }
    return integer_part;
}
```

---

## Float ↔ Fixed-Point (Boundary Only!)

**Warning:** Float conversion breaks determinism. Use only at system boundaries.

### Float to Fixed-Point (Initialisation)

```c
q16_16_t float_to_q16_16(float f, fpf_fault_flags_t *flags) {
    /* Check range */
    if (f >= 32768.0f) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (f < -32768.0f) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    return (q16_16_t)(f * 65536.0f);
}
```

### Fixed-Point to Float (Debug/Display Only)

```c
float q16_16_to_float(q16_16_t q) {
    return (float)q / 65536.0f;
}
```

**Use cases for float conversion:**
- Reading configuration from a file
- Initialising constants at startup
- Logging for debugging
- Display to user

**Never** use float conversion in hot paths or control loops.

---

## Fixed-Point ↔ Fixed-Point (Rescaling)

This is where it gets interesting. Different Q formats have different scale factors.

### The Formula

To convert from Q format with F₁ fractional bits to Q format with F₂ fractional bits:

```
If F₂ > F₁:  shift left by (F₂ - F₁)   → gaining precision
If F₂ < F₁:  shift right by (F₁ - F₂)  → losing precision (apply RNE)
```

### Q16.16 → Q8.24 (Gaining Precision, Losing Range)

```c
q8_24_t q16_16_to_q8_24(q16_16_t q, fpf_fault_flags_t *flags) {
    /* Q16.16 range: [-32768, 32768)
     * Q8.24 range:  [-128, 128)
     * Must saturate if |value| >= 128
     */
    
    /* Check range before shift */
    /* 128.0 in Q16.16 = 128 * 65536 = 8388608 */
    if (q >= 8388608) {
        flags->overflow = 1;
        return INT32_MAX;  /* Q8.24 max */
    }
    if (q < -8388608) {
        flags->overflow = 1;
        return INT32_MIN;  /* Q8.24 min */
    }
    
    /* Safe to shift: F₂ - F₁ = 24 - 16 = 8 */
    return (q8_24_t)(q << 8);
}
```

### Q8.24 → Q16.16 (Losing Precision, Gaining Range)

```c
q16_16_t q8_24_to_q16_16(q8_24_t q, fpf_fault_flags_t *flags) {
    (void)flags;  /* No overflow possible (range expands) */
    
    /* Shift right by 8 with RNE */
    /* F₁ - F₂ = 24 - 16 = 8 */
    return (q16_16_t)rne_shift((int64_t)q, 8);
}
```

### Q16.16 → Q32.32 (Safe: Both Expand)

```c
q32_32_t q16_16_to_q32_32(q16_16_t q) {
    /* Both precision and range expand - always safe */
    /* Shift left by 32 - 16 = 16 */
    return (q32_32_t)q << 16;
}
```

### Q32.32 → Q16.16 (Dangerous: Both Contract)

```c
q16_16_t q32_32_to_q16_16(q32_32_t q, fpf_fault_flags_t *flags) {
    /* Must handle both precision loss AND range overflow */
    
    /* Shift right by 16 with RNE first */
    int64_t shifted = rne_shift(q, 16);
    
    /* Then saturate to Q16.16 range */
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
```

---

## Generic Rescale Function

For maximum flexibility, a generic rescaler:

```c
int64_t fpf_rescale(int64_t value, 
                    int from_frac_bits, 
                    int to_frac_bits,
                    fpf_round_mode_t mode,
                    fpf_fault_flags_t *flags) {
    
    int shift = to_frac_bits - from_frac_bits;
    
    if (shift > 0) {
        /* Gaining precision: shift left */
        /* Check for overflow before shifting */
        int64_t max_safe = INT64_MAX >> shift;
        int64_t min_safe = INT64_MIN >> shift;
        
        if (value > max_safe) {
            flags->overflow = 1;
            return INT64_MAX;
        }
        if (value < min_safe) {
            flags->overflow = 1;
            return INT64_MIN;
        }
        
        return value << shift;
        
    } else if (shift < 0) {
        /* Losing precision: shift right with rounding */
        return rounded_shift(value, -shift, mode);
        
    } else {
        /* Same format */
        return value;
    }
}
```

---

## Visualising Precision Loss

When converting Q8.24 → Q16.16, you lose 8 bits of precision:

```
Q8.24:  [SSSS SSSS][IIII IIII][FFFF FFFF FFFF FFFF FFFF FFFF]
                               ^^^^^^^^^^^^^^^^ ^^^^^^^^
                               kept (16 bits)   lost (8 bits)

Q16.16: [SSSS SSSS SSSS SSSS][IIII IIII IIII IIII][FFFF FFFF FFFF FFFF]
```

The 8 lost bits are where RNE makes its decision. If those bits represent:
- Less than 0.5 of the new LSB → round down
- More than 0.5 → round up
- Exactly 0.5 → round to even

---

## The Conversion Pipeline Pattern

In a real system, data flows through multiple formats:

```c
void process_sample(float raw_input, int32_t *output) {
    fpf_fault_flags_t flags;
    fpf_fault_clear(&flags);
    
    /* 1. Boundary: float → Q16.16 */
    q16_16_t input = float_to_q16_16(raw_input, &flags);
    
    /* 2. Upscale for precision: Q16.16 → Q32.32 */
    q32_32_t acc = q16_16_to_q32_32(input);
    
    /* 3. Accumulate in high precision */
    static q32_32_t integrator = 0;
    integrator = q32_32_add_sat(integrator, acc, &flags);
    
    /* 4. Downscale for output: Q32.32 → Q16.16 */
    q16_16_t result = q32_32_to_q16_16(integrator, &flags);
    
    /* 5. Extract integer for actuator */
    *output = q16_16_to_int_rne(result);
    
    /* 6. Check faults */
    if (fpf_has_fault(&flags)) {
        /* Log, alert, or take corrective action */
    }
}
```

---

## Summary

| Conversion | Precision | Range | Method |
|------------|-----------|-------|--------|
| int → fixed | N/A | Check | Shift left, saturate |
| fixed → int | Lose | N/A | Shift right, RNE |
| float → fixed | N/A | Check | Multiply, saturate (boundary only) |
| fixed → float | N/A | N/A | Divide (debug only) |
| Q_a → Q_b (F_b > F_a) | Gain | Check | Shift left, saturate |
| Q_a → Q_b (F_b < F_a) | Lose | Gain | Shift right, RNE |

**Key rules:**
1. **Float conversion only at boundaries**
2. **Gaining precision** → shift left, check range
3. **Losing precision** → shift right with RNE
4. **Always track faults** through the pipeline
5. **Document your Q format** at every variable

---

## Examples

See the `examples/` directory:

- [conversions.c](examples/conversions.c) — all conversion functions demonstrated
- [precision_loss.c](examples/precision_loss.c) — visualise what bits are lost

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

Now we can represent, operate, round, and convert. Time to put it all together with practical patterns: PID controllers, filters, dot products.

[Lesson 06: Practical Patterns →](../06-practical-patterns/)

---

*"Every conversion is a contract. Document it."*
