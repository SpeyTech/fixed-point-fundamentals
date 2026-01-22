# Lesson 06: Practical Patterns

You now have the complete toolkit: representation, arithmetic, saturation, rounding, conversion. Time to apply it to real problems.

This lesson covers three production-grade patterns that appear in nearly every fixed-point system:

1. **The Accumulator Pattern** — Why narrow types lose small updates
2. **Lookup Tables & LERP** — Trig without floating-point
3. **Mixed-Precision PID** — Different formats for different jobs

---

## Pattern 1: The Accumulator Problem

### The Vanishing Update

Consider a sensor that outputs small corrections of `0.0001` in Q16.16:

```c
q16_16_t correction = float_to_q16(0.0001f);  /* Raw value: 6 */
q16_16_t accumulator = float_to_q16(1000.0f); /* Raw value: 65,536,000 */

for (int i = 0; i < 100000; i++) {
    accumulator = q16_16_add_sat(accumulator, correction, &flags);
}

/* Expected: 1000 + (0.0001 * 100000) = 1010 */
/* Actual: still ~1000 — corrections were too small! */
```

What happened? The correction `6` is being added to `65,536,000`. After rounding, it has no effect. The small updates **vanish**.

### The Solution: Widen the Accumulator

Use Q32.32 for the accumulator, even if your signal is Q16.16:

```c
/* Signal in Q16.16 */
q16_16_t correction = float_to_q16(0.0001f);

/* Accumulator in Q32.32 */
q32_32_t accumulator = q16_to_q32(float_to_q16(1000.0f));

for (int i = 0; i < 100000; i++) {
    /* Widen the correction, add to wide accumulator */
    q32_32_t wide_correction = q16_to_q32(correction);
    accumulator = q32_32_add_sat(accumulator, wide_correction, &flags);
}

/* Convert back to Q16.16 only at output */
q16_16_t output = q32_to_q16(accumulator, &flags);
```

The Q32.32 accumulator has 32 extra bits of precision. Small corrections accumulate properly, and you only lose precision once — at final output.

### When to Use Wide Accumulators

| Scenario | Narrow OK? | Use Q32.32? |
|----------|-----------|-------------|
| Adding similar magnitudes | ✅ | Optional |
| Summing many small values | ❌ | **Required** |
| Running average / integral | ❌ | **Required** |
| Dot product of long vectors | ❌ | **Required** |

**Rule of thumb:** If you're summing more than 1000 values, or if your smallest value is less than 1/1000th of your largest, use a wide accumulator.

---

## Pattern 2: Lookup Tables with LERP

### The Problem with Trig

Floating-point `sin()` and `cos()` are:
- Non-deterministic across platforms
- Slow on embedded systems
- Forbidden in our fixed-point architecture

The solution: precompute a lookup table and interpolate.

### The Sine Table

Store one quadrant (0° to 90°) of sine values. The rest can be derived by symmetry.

```c
/* 256 entries covering 0 to 90 degrees (π/2 radians) */
/* Stored as Q1.15 (range -1 to +1) */
static const int16_t sine_table[257] = {
    0,      /* sin(0°) = 0.0 */
    402,    /* sin(0.35°) ≈ 0.00613 */
    804,    /* sin(0.70°) ≈ 0.01227 */
    /* ... */
    32767   /* sin(90°) ≈ 1.0 */
};
```

### Linear Interpolation (LERP)

For angles between table entries, interpolate:

```
lerp(a, b, t) = a + t * (b - a)
```

Where `t` is the fractional position between entries (0.0 to 1.0).

```c
q16_16_t sine_lerp(q16_16_t angle) {
    /* Normalise angle to [0, 2π) as Q16.16 */
    /* Map to table index + fraction */
    
    uint32_t index = (angle >> 8) & 0xFF;     /* Integer part: table index */
    uint32_t frac = (angle & 0xFF) << 8;      /* Fractional part: 0-65535 */
    
    /* Look up adjacent values */
    int16_t y0 = sine_table[index];
    int16_t y1 = sine_table[index + 1];
    
    /* Linear interpolation */
    int32_t diff = (int32_t)y1 - (int32_t)y0;
    int32_t interp = y0 + ((diff * frac) >> 16);
    
    /* Convert Q1.15 result to Q16.16 */
    return (q16_16_t)(interp << 1);
}
```

### Quadrant Handling

To get full 360° coverage from a 90° table:

| Quadrant | Angle Range | Transformation |
|----------|-------------|----------------|
| Q1 | 0° - 90° | `sin(θ) = table[θ]` |
| Q2 | 90° - 180° | `sin(θ) = table[180° - θ]` |
| Q3 | 180° - 270° | `sin(θ) = -table[θ - 180°]` |
| Q4 | 270° - 360° | `sin(θ) = -table[360° - θ]` |

For cosine: `cos(θ) = sin(90° - θ)`.

### Accuracy vs Table Size

| Table Size | Memory | Max Error |
|------------|--------|-----------|
| 64 entries | 128 bytes | ~0.5% |
| 256 entries | 512 bytes | ~0.1% |
| 1024 entries | 2 KB | ~0.025% |

For most control applications, 256 entries is sufficient.

---

## Pattern 3: Mixed-Precision PID

### Why Mix Formats?

A PID controller has different precision requirements:

| Component | Need | Best Format |
|-----------|------|-------------|
| **Coefficients** (Kp, Ki, Kd) | High precision (tuning is sensitive) | Q8.24 |
| **State** (integral, last_error) | Wide range (accumulates over time) | Q16.16 or Q32.32 |
| **Output** (actuator command) | Matches actuator resolution | Q16.16 |

Using Q16.16 for everything wastes precision on coefficients and risks overflow on state.

### The Mixed-Precision Structure

```c
typedef struct {
    /* Coefficients in Q8.24 (high precision, limited range) */
    q8_24_t Kp;
    q8_24_t Ki;
    q8_24_t Kd;
    
    /* State in Q32.32 (wide accumulator for integral) */
    q32_32_t integral;
    q16_16_t last_error;
    
    /* Anti-windup limits in Q16.16 */
    q16_16_t integral_min;
    q16_16_t integral_max;
    
    /* Cumulative fault flags */
    fpf_fault_flags_t flags;
} mixed_pid_t;
```

### The Computation

```c
q16_16_t mixed_pid_compute(mixed_pid_t *pid, q16_16_t error) {
    fpf_fault_flags_t local_flags;
    fpf_fault_clear(&local_flags);
    
    /* P term: Q8.24 × Q16.16 → needs 64-bit intermediate → Q16.16 output */
    q16_16_t p_term = mul_q8_24_q16_16(pid->Kp, error, &local_flags);
    
    /* I term: accumulate in Q32.32 */
    q32_32_t wide_error = q16_to_q32(error);
    pid->integral = q32_32_add_sat(pid->integral, wide_error, &local_flags);
    
    /* Anti-windup: clamp integral */
    q32_32_t int_min = q16_to_q32(pid->integral_min);
    q32_32_t int_max = q16_to_q32(pid->integral_max);
    if (pid->integral > int_max) pid->integral = int_max;
    if (pid->integral < int_min) pid->integral = int_min;
    
    /* Convert integral to Q16.16 for multiplication */
    q16_16_t integral_q16 = q32_to_q16(pid->integral, &local_flags);
    q16_16_t i_term = mul_q8_24_q16_16(pid->Ki, integral_q16, &local_flags);
    
    /* D term: derivative of error */
    q16_16_t delta = q16_16_sub_sat(error, pid->last_error, &local_flags);
    q16_16_t d_term = mul_q8_24_q16_16(pid->Kd, delta, &local_flags);
    pid->last_error = error;
    
    /* Sum terms */
    q16_16_t output = q16_16_add_sat(p_term, i_term, &local_flags);
    output = q16_16_add_sat(output, d_term, &local_flags);
    
    /* Merge faults */
    fpf_fault_merge(&pid->flags, &local_flags);
    
    return output;
}
```

### Cross-Format Multiplication

Multiplying Q8.24 × Q16.16 requires care:

```c
q16_16_t mul_q8_24_q16_16(q8_24_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    /* Both are 32-bit signed, so widen to 64-bit */
    int64_t wide = (int64_t)a * (int64_t)b;
    
    /* a has 24 fractional bits, b has 16 → product has 40 fractional bits */
    /* We want 16 fractional bits → shift right by 24 */
    int64_t shifted = rne_shift(wide, 24);
    
    /* Saturate to Q16.16 range */
    if (shifted > INT32_MAX) { flags->overflow = 1; return INT32_MAX; }
    if (shifted < INT32_MIN) { flags->overflow = 1; return INT32_MIN; }
    
    return (q16_16_t)shifted;
}
```

### Why This Matters

With proper mixed precision:
- **Kp = 0.001** is representable with full precision in Q8.24
- **Integral** accumulates over hours without overflow in Q32.32
- **Output** matches the actuator's Q16.16 interface

Without it:
- Kp = 0.001 in Q16.16 is only `65` — you lose 4 significant digits
- Integral overflows after a few minutes of constant error
- Tuning becomes a guessing game

---

## Summary

| Pattern | Problem | Solution |
|---------|---------|----------|
| **Accumulator** | Small updates vanish | Sum in Q32.32, output in Q16.16 |
| **Lookup + LERP** | Trig is slow/non-deterministic | Precompute table, interpolate |
| **Mixed-Precision** | One format can't fit all needs | Match format to component requirements |

**Key principle:** Use the right precision for the job. Widen where you accumulate, narrow where you output.

---

## Examples

See the `examples/` directory:

- [accumulator.c](examples/accumulator.c) — vanishing update problem and Q32.32 solution
- [sine_lut.c](examples/sine_lut.c) — lookup table with LERP for sine/cosine
- [mixed_pid.c](examples/mixed_pid.c) — production-grade mixed-precision PID controller

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

We've built the complete toolkit. Now the question is: when do you use fixed-point vs floating-point? And which Q format for which problem?

[Lesson 07: When to Use What →](../07-when-to-use-what/)

---

*"The right precision in the right place. That's the whole game."*
