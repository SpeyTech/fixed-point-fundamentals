# Lesson 03: Overflow and Saturation

In Lesson 02, we implemented basic arithmetic. But we ignored a critical problem: **what happens at the edges?**

## The Problem

In C, signed integer overflow is **undefined behaviour**. The compiler can do literally anything:

- Give you garbage results
- Optimise away your overflow checks
- Launch nasal demons

For safety-critical systems, "anything can happen" is unacceptable. We need **defined, predictable behaviour** at every edge.

---

## Two Approaches to Overflow

When a computation exceeds the representable range, you have two choices:

| Approach | Behaviour | Use Case |
|----------|-----------|----------|
| **Wrap** | Result wraps around (modulo) | DSP, hashing, crypto |
| **Saturate** | Result clamps to MAX or MIN | Control systems, safety-critical |

For most safety-critical applications, **saturation** is correct. A control system that wraps from +MAX to -MAX will oscillate wildly. One that saturates at +MAX stays at full throttle — aggressive but stable.

---

## The Saturation Pattern

The pattern is simple: **widen, compute, clamp**.

```c
q16_16_t saturating_add(q16_16_t a, q16_16_t b) {
    int64_t wide = (int64_t)a + (int64_t)b;  /* Widen: can't overflow */
    
    if (wide > INT32_MAX) return INT32_MAX;   /* Clamp high */
    if (wide < INT32_MIN) return INT32_MIN;   /* Clamp low */
    
    return (int32_t)wide;                     /* Safe narrow */
}
```

By widening to 64-bit first, the addition **cannot overflow**. Then we check bounds before narrowing back.

---

## Fault Flags: Knowing When It Happened

Saturation keeps your system stable, but you need to **know** when it happened. A saturated PID controller is masking a problem — maybe a sensor failed, maybe the setpoint is unreachable.

We track this with **fault flags**:

```c
typedef struct {
    uint32_t overflow      : 1;  /* Saturated high or low */
    uint32_t underflow     : 1;  /* Unsigned below zero */
    uint32_t div_zero      : 1;  /* Division by zero */
    uint32_t invalid_shift : 1;  /* Shift count out of range */
    uint32_t _reserved     : 28;
} fpf_fault_flags_t;
```

---

## Sticky Semantics

Fault flags are **sticky**: once set, they stay set until explicitly cleared.

Why? Because in a pipeline of 100 operations, you want to know if **any** of them faulted, not just the last one.

```c
/* Check if any fault occurred */
static inline int fpf_has_fault(const fpf_fault_flags_t *f) {
    return (int)(f->overflow | f->underflow | f->div_zero | f->invalid_shift);
}

/* Clear all faults (start of computation) */
static inline void fpf_fault_clear(fpf_fault_flags_t *f) {
    f->overflow = 0;
    f->underflow = 0;
    f->div_zero = 0;
    f->invalid_shift = 0;
    f->_reserved = 0;
}

/* Merge faults from another operation (sticky OR) */
static inline void fpf_fault_merge(fpf_fault_flags_t *dst,
                                    const fpf_fault_flags_t *src) {
    dst->overflow      |= src->overflow;
    dst->underflow     |= src->underflow;
    dst->div_zero      |= src->div_zero;
    dst->invalid_shift |= src->invalid_shift;
}
```

---

## Complete Saturating Operations

Here's the full implementation with fault tracking:

### Addition

```c
q16_16_t q16_16_add_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a + (int64_t)b;
    
    if (wide > INT32_MAX) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (wide < INT32_MIN) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    
    return (q16_16_t)wide;
}
```

### Subtraction

```c
q16_16_t q16_16_sub_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a - (int64_t)b;
    
    if (wide > INT32_MAX) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (wide < INT32_MIN) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    
    return (q16_16_t)wide;
}
```

### Multiplication

```c
q16_16_t q16_16_mul_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    int64_t shifted = wide >> 16;  /* Restore scale */
    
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

### Division

Division has extra hazards:

```c
q16_16_t q16_16_div_sat(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    /* Division by zero */
    if (b == 0) {
        flags->div_zero = 1;
        return (a >= 0) ? INT32_MAX : INT32_MIN;
    }
    
    /* INT_MIN / -1 trap (result doesn't fit) */
    if (a == INT32_MIN && b == -1) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    
    int64_t num = (int64_t)a << 16;
    int64_t result = num / b;
    
    if (result > INT32_MAX) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (result < INT32_MIN) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    
    return (q16_16_t)result;
}
```

---

## Q32.32 Overflow Detection (No Widening Available)

For 64-bit types, we can't widen to 128 bits in portable C99. Instead, we detect overflow **after** the operation using sign analysis:

```c
q32_32_t q32_32_add_sat(q32_32_t a, q32_32_t b, fpf_fault_flags_t *flags) {
    q32_32_t result = a + b;
    
    /* Overflow occurred if:
     *   - Both positive, but result negative (positive overflow)
     *   - Both negative, but result positive (negative overflow)
     */
    if (b > 0 && result < a) {
        flags->overflow = 1;
        return INT64_MAX;
    }
    if (b < 0 && result > a) {
        flags->overflow = 1;
        return INT64_MIN;
    }
    
    return result;
}
```

**Note:** This works because we're checking immediately after the operation, before the compiler can optimise based on "overflow can't happen."

---

## Pipeline Example

Here's how fault flags work across a pipeline:

```c
void compute_pid(q16_16_t error, q16_16_t *output, fpf_fault_flags_t *flags) {
    fpf_fault_clear(flags);  /* Start clean */
    
    /* Each operation may set flags */
    q16_16_t p_term = q16_16_mul_sat(Kp, error, flags);
    
    integral = q16_16_add_sat(integral, error, flags);
    q16_16_t i_term = q16_16_mul_sat(Ki, integral, flags);
    
    q16_16_t delta = q16_16_sub_sat(error, last_error, flags);
    q16_16_t d_term = q16_16_mul_sat(Kd, delta, flags);
    
    *output = q16_16_add_sat(p_term, i_term, flags);
    *output = q16_16_add_sat(*output, d_term, flags);
    
    last_error = error;
    
    /* Check at end: did ANY operation overflow? */
    if (fpf_has_fault(flags)) {
        /* Log, alert, or take corrective action */
    }
}
```

The flags accumulate. If step 2 overflows but steps 3-6 don't, the overflow flag is still set at the end.

---

## Summary

| Concept | Implementation |
|---------|----------------|
| Saturation | Widen → compute → clamp to [MIN, MAX] |
| Fault flags | Bit field tracking overflow, div_zero, etc. |
| Sticky semantics | Once set, stays set until cleared |
| Q32.32 | Sign-based overflow detection (no widening) |
| Pipeline | Clear at start, check at end |

**Key rules:**
1. **Never** rely on signed overflow behaviour
2. **Always** widen before operations (where possible)
3. **Always** track when saturation occurs
4. **Clear** flags at pipeline start, **check** at pipeline end

---

## Examples

See the `examples/` directory:

- [saturating_ops.c](examples/saturating_ops.c) — all saturating operations
- [fault_pipeline.c](examples/fault_pipeline.c) — sticky flags across a pipeline

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

We're truncating results when we shift. That introduces bias. For long-running systems, that bias accumulates.

[Lesson 04: Rounding Strategies →](../04-rounding-strategies/)

---

*"Saturation is not failure. Undetected saturation is failure."*
