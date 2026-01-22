# Lesson 02: Arithmetic Operations

Now that you understand fixed-point representation, let's implement arithmetic correctly.

## The Key Insight

Fixed-point arithmetic is just integer arithmetic with one crucial detail: **you must manage the scale factor**.

| Operation | Scale Behaviour | Action Required |
|-----------|-----------------|-----------------|
| Add / Sub | Same scale, no change | None (just integer ops) |
| Multiply | Scale doubles (2^F × 2^F = 2^2F) | Shift right by F |
| Divide | Scale cancels (2^F ÷ 2^F = 1) | Pre-shift left by F |

---

## Addition and Subtraction

Addition and subtraction are trivial. The scale factors are the same, so you just add or subtract the raw integers:

```
(a × 2^F) + (b × 2^F) = (a + b) × 2^F  ✓ Scale preserved
```

**The only concern:** overflow. We'll handle that properly in Lesson 03.

```c
/* Simple add (no overflow protection yet) */
q16_16_t q16_16_add_simple(q16_16_t a, q16_16_t b) {
    return a + b;  /* Just integer addition */
}
```

That's it. No scaling required.

---

## Multiplication: The Dangerous One

Multiplication is where fixed-point gets tricky. When you multiply two Q16.16 values:

```
(a × 2^16) × (b × 2^16) = (a × b) × 2^32  ✗ Wrong scale!
```

The result has **double** the fractional bits. You must shift right by F to restore the correct scale.

### The Problem: Overflow Before You Can Fix It

If you multiply two 32-bit integers, the result can be up to 64 bits. But if you do this in 32 bits:

```c
/* WRONG - overflows silently */
q16_16_t mul_bad(q16_16_t a, q16_16_t b) {
    return (a * b) >> 16;  /* Overflow happened before the shift! */
}
```

The multiplication overflows **before** you get to shift. The result is garbage.

### The Solution: Widen First

```c
/* CORRECT - widen to 64-bit, then shift */
q16_16_t q16_16_mul(q16_16_t a, q16_16_t b) {
    int64_t wide = (int64_t)a * (int64_t)b;  /* 64-bit intermediate */
    return (q16_16_t)(wide >> 16);            /* Shift back to Q16.16 */
}
```

**Pattern:** Always widen to a type that can hold the full product, then shift.

### Worked Example

Multiply 3.5 × 2.0 in Q16.16:

```
a = 3.5 × 65536 = 229376
b = 2.0 × 65536 = 131072

wide = 229376 × 131072 = 30,064,771,072 (fits in 64 bits)
result = 30,064,771,072 >> 16 = 458752

458752 / 65536 = 7.0 ✓
```

---

## Division: Scale It First

Division has the opposite problem. The scale factors cancel:

```
(a × 2^F) ÷ (b × 2^F) = a ÷ b  ✗ Lost the scale!
```

### The Solution: Pre-Scale the Numerator

Shift the numerator left by F bits **before** dividing:

```c
/* CORRECT - scale numerator first */
q16_16_t q16_16_div(q16_16_t a, q16_16_t b) {
    int64_t num = (int64_t)a << 16;  /* Scale up first */
    return (q16_16_t)(num / b);       /* Then divide */
}
```

### Worked Example

Divide 7.0 ÷ 2.0 in Q16.16:

```
a = 7.0 × 65536 = 458752
b = 2.0 × 65536 = 131072

num = 458752 << 16 = 30,064,771,072
result = 30,064,771,072 / 131072 = 229376

229376 / 65536 = 3.5 ✓
```

### Division Hazards

Division has two special cases that cause undefined behaviour in C:

1. **Division by zero:** Must check before dividing
2. **INT_MIN / -1:** Result doesn't fit in the signed type

We'll handle these properly in Lesson 03.

---

## The Complete Picture

Here's a reference implementation with all operations:

```c
#include <stdint.h>

typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS 16

/* Addition (simple, no overflow check) */
static inline q16_16_t q16_16_add(q16_16_t a, q16_16_t b) {
    return a + b;
}

/* Subtraction (simple, no overflow check) */
static inline q16_16_t q16_16_sub(q16_16_t a, q16_16_t b) {
    return a - b;
}

/* Multiplication (widen, multiply, shift) */
static inline q16_16_t q16_16_mul(q16_16_t a, q16_16_t b) {
    int64_t wide = (int64_t)a * (int64_t)b;
    return (q16_16_t)(wide >> Q16_16_FRAC_BITS);
}

/* Division (scale numerator, divide) */
static inline q16_16_t q16_16_div(q16_16_t a, q16_16_t b) {
    int64_t num = (int64_t)a << Q16_16_FRAC_BITS;
    return (q16_16_t)(num / b);
}
```

**Note:** These are simplified versions. Production code needs:
- Overflow detection and saturation (Lesson 03)
- Proper rounding instead of truncation (Lesson 04)
- Division by zero handling (Lesson 03)

---

## Why Multiply Is the Dangerous One

Consider what happens with near-maximum values:

```c
q16_16_t a = 0x7FFF0000;  /* ~32767, near max */
q16_16_t b = 0x00020000;  /* 2.0 */

/* Without widening: */
int32_t bad = a * b;       /* OVERFLOW! Undefined behaviour */

/* With widening: */
int64_t good = (int64_t)a * (int64_t)b;  /* Safe: fits in 64 bits */
```

The 32-bit multiplication overflows **silently**. In C, signed overflow is undefined behaviour — the compiler can do anything, including optimising away your overflow checks.

**Rule:** Always widen before multiply.

---

## Q32.32 Limitation

For Q32.32 (64-bit storage), multiplication would require a 128-bit intermediate:

```
64 bits × 64 bits = 128 bits needed
```

Standard C99 doesn't guarantee `int128_t`. Therefore:

- **Q32.32 supports:** add, subtract only
- **Q32.32 forbids:** multiply, divide

Use Q32.32 only for accumulators (long-running sums). See Lesson 06.

---

## Summary

| Operation | Formula | Implementation |
|-----------|---------|----------------|
| Add | a + b | Direct integer add |
| Sub | a - b | Direct integer sub |
| Mul | (a × b) >> F | Widen to 64-bit, multiply, shift right |
| Div | (a << F) / b | Widen, shift left, divide |

**Key rules:**
1. Add/sub: just do it (watch for overflow)
2. Multiply: **always widen first**
3. Divide: **scale numerator first**, check for zero

---

## Examples

See the `examples/` directory:

- [arithmetic_demo.c](examples/arithmetic_demo.c) — all four operations demonstrated
- [multiply_overflow.c](examples/multiply_overflow.c) — shows why widening is essential

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

These simplified implementations truncate results and ignore overflow. In safety-critical systems, that's not acceptable.

[Lesson 03: Overflow and Saturation →](../03-overflow-and-saturation/)

---

*"Widen first, ask questions later."*
