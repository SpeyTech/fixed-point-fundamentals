# Lesson 04: Rounding Strategies

In Lesson 03, we saturated at the edges. But there's a subtler problem hiding in the middle: **accumulated bias**.

Every time we multiply two Q16.16 numbers, we shift right by 16 to restore the scale. In C, that shift truncates toward zero. Seems harmless — until you run a million iterations.

---

## The Hidden Drift

Consider a sensor reading `1.9` in Q16.16:

```
1.9 × 65536 = 124,518.4 → stored as 124,518 (truncated)
```

We lost `0.4` of a unit. That's `0.4 / 65536 ≈ 0.000006` in real terms. Negligible, right?

Now multiply that by 10 million samples over 24 hours:

```
0.000006 × 10,000,000 = 60 units of drift
```

For a navigation system, that's 60 metres. For a financial system, that's £60. **Invisible in testing, fatal in production.**

---

## Three Rounding Modes

| Mode | Name | Rule | Bias |
|------|------|------|------|
| **TRUNC** | Truncate | Drop fractional bits | Toward zero |
| **RHU** | Round Half Up | ≥ 0.5 rounds up | Positive bias |
| **RNE** | Round Half to Even | 0.5 rounds to nearest even | **Unbiased** |

### Truncation (TRUNC)

The default in C. Fast, but biased toward zero.

```c
int64_t shifted = wide >> 16;  /* Always loses the fractional part */
```

- `1.9` → `1`
- `1.1` → `1`
- `-1.9` → `-1` (toward zero, not toward negative infinity)

### Round Half Up (RHU)

The schoolbook method. Add 0.5 before truncating.

```c
int64_t shifted = (wide + (1 << 15)) >> 16;
```

- `1.5` → `2`
- `2.5` → `3`
- `1.4` → `1`

Better than truncation, but still biased positive. Every `.5` rounds up.

### Round Half to Even (RNE)

The IEEE 754 standard. Also called "Banker's Rounding."

- `1.5` → `2` (nearest even)
- `2.5` → `2` (nearest even)
- `3.5` → `4` (nearest even)

On exact halves, choose the **even** result. Over millions of operations, the bias cancels out.

---

## Why RNE Wins

Consider rounding many `.5` values:

| Value | RHU | RNE |
|-------|-----|-----|
| 0.5 | 1 | 0 |
| 1.5 | 2 | 2 |
| 2.5 | 3 | 2 |
| 3.5 | 4 | 4 |
| 4.5 | 5 | 4 |
| **Sum** | **15** | **12** |
| **True sum** | 12.5 | 12.5 |

RHU accumulates +2.5 error. RNE accumulates -0.5 error.

Over a uniform distribution of inputs, RNE's errors cancel. RHU's don't.

---

## Implementing RNE (Portable C99)

The trick: work on the **magnitude**, then reapply the sign. This avoids C99's undefined behaviour with negative modulo.

```c
/**
 * Round-half-to-even shift for signed 64-bit value.
 * Shifts right by k bits with RNE rounding.
 * 
 * Portable C99: no reliance on negative modulo behaviour.
 */
static inline int64_t rne_shift(int64_t value, int k) {
    if (value == 0 || k == 0) return value;
    
    /* Work on magnitude (safely handle INT64_MIN) */
    int negative = (value < 0);
    uint64_t mag;
    
    if (value == INT64_MIN) {
        mag = (uint64_t)INT64_MAX + 1;  /* 2^63 */
    } else {
        mag = (uint64_t)(negative ? -value : value);
    }
    
    /* Extract quotient and remainder */
    uint64_t q = mag >> k;
    uint64_t rem = mag & ((1ULL << k) - 1);
    uint64_t half = 1ULL << (k - 1);
    
    /* RNE decision */
    if (rem > half) {
        q++;  /* Round up */
    } else if (rem == half) {
        if (q & 1) q++;  /* Tie: round to even */
    }
    /* else: round down (do nothing) */
    
    /* Reapply sign */
    return negative ? -(int64_t)q : (int64_t)q;
}
```

---

## Updated Multiply with RNE

Here's the complete saturating multiply with RNE rounding:

```c
typedef enum {
    FPF_ROUND_TRUNC = 0,
    FPF_ROUND_RHU   = 1,
    FPF_ROUND_RNE   = 2
} fpf_round_mode_t;

q16_16_t q16_16_mul_rne(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    int64_t wide = (int64_t)a * (int64_t)b;
    
    /* RNE shift instead of truncating shift */
    int64_t shifted = rne_shift(wide, 16);
    
    /* Saturate */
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

## Updated Division with RNE

Division also needs RNE. The remainder tells us which way to round:

```c
q16_16_t q16_16_div_rne(q16_16_t a, q16_16_t b, fpf_fault_flags_t *flags) {
    /* Division by zero */
    if (b == 0) {
        flags->div_zero = 1;
        return (a >= 0) ? INT32_MAX : INT32_MIN;
    }
    
    /* INT_MIN / -1 trap */
    if (a == INT32_MIN && b == -1) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    
    /* Scale and divide */
    int64_t num = (int64_t)a << 16;
    int64_t q0 = num / b;
    int64_t rem = num % b;
    
    /* RNE on the rational result */
    /* Compare 2*|rem| with |b| to determine rounding */
    int64_t abs_rem = (rem < 0) ? -rem : rem;
    int64_t abs_b = (b < 0) ? -b : b;
    int64_t twice_rem = abs_rem * 2;
    
    if (twice_rem > abs_b) {
        /* Round away from zero */
        q0 += (q0 >= 0) ? 1 : -1;
    } else if (twice_rem == abs_b) {
        /* Tie: round to even */
        if (q0 & 1) {
            q0 += (q0 >= 0) ? 1 : -1;
        }
    }
    /* else: round toward zero (do nothing) */
    
    /* Saturate */
    if (q0 > INT32_MAX) {
        flags->overflow = 1;
        return INT32_MAX;
    }
    if (q0 < INT32_MIN) {
        flags->overflow = 1;
        return INT32_MIN;
    }
    
    return (q16_16_t)q0;
}
```

---

## The Bias Test: 1 Million Operations

The definitive test: accumulate a million multiplications and compare the drift.

```c
/* Multiply 1.0001 by itself, one million times */
q16_16_t value = float_to_q16(1.0001f);
q16_16_t acc_trunc = Q16_16_ONE;
q16_16_t acc_rne = Q16_16_ONE;

for (int i = 0; i < 1000000; i++) {
    acc_trunc = q16_16_mul_trunc(acc_trunc, value, &flags);
    acc_rne = q16_16_mul_rne(acc_rne, value, &flags);
}

/* Compare against high-precision reference */
double expected = pow(1.0001, 1000000);  /* ≈ 2.718... (e) */
```

TRUNC will drift low. RNE will track the true value.

---

## When to Use Each Mode

| Mode | Use Case |
|------|----------|
| **TRUNC** | DSP where speed matters more than long-term accuracy |
| **RHU** | Display rounding (humans expect 0.5 → 1) |
| **RNE** | Accumulators, control loops, financial calculations |

**Default recommendation:** RNE for everything unless you have a specific reason not to.

---

## Performance Cost

RNE is slightly slower than truncation:

| Operation | TRUNC | RNE | Overhead |
|-----------|-------|-----|----------|
| Multiply | ~5 cycles | ~12 cycles | ~2.4× |
| Division | ~20 cycles | ~25 cycles | ~1.25× |

On a 100 MHz embedded system, that's 70 ns vs 120 ns per multiply. For most applications, the accuracy gain is worth it. For DSP inner loops at MHz rates, benchmark first.

---

## Summary

| Concept | Implementation |
|---------|----------------|
| Truncation | `>> k` (C default, biased) |
| Round Half Up | `(x + half) >> k` (still biased) |
| Round Half to Even | Compare remainder to half, tie to even |
| Portable C99 | Work on magnitude, reapply sign |

**Key rules:**
1. **TRUNC** is fast but accumulates bias
2. **RNE** is unbiased over large sample counts
3. **Always** work on magnitude for negative numbers (C99 `%` trap)
4. **Default** to RNE unless you have a reason not to

---

## Examples

See the `examples/` directory:

- [rounding_modes.c](examples/rounding_modes.c) — demonstrates all 3 modes side-by-side
- [bias_accumulation.c](examples/bias_accumulation.c) — 1M operation drift comparison

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

We can represent numbers and operate on them safely. But how do we get data in and out? Float at the boundary, integer conversions, format changes.

[Lesson 05: Conversion →](../05-conversion/)

---

*"Truncation is a policy. RNE is a commitment to truth."*
