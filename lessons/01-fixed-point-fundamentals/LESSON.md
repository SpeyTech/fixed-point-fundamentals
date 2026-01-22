# Lesson 01: Fixed-Point Fundamentals

Now that you understand why floating-point fails, let's learn what fixed-point is and how it works.

## The Core Idea

Fixed-point arithmetic is simple:

**Store integers. Interpret them as scaled values.**

That's it. No special hardware. No magic. Just integers with an agreed-upon scale factor.

```
stored_integer × scale_factor = real_value
```

Or equivalently:

```
real_value = stored_integer × 2^(-F)
```

Where F is the number of **fractional bits**.

---

## Q Notation

Fixed-point formats are described using **Q notation**:

- **Qm.F** — signed, with m integer bits and F fractional bits
- **UQm.F** — unsigned, with m integer bits and F fractional bits

The total storage is:
- Signed: W = 1 (sign) + m (integer) + F (fractional)
- Unsigned: W = m + F

### Example: Q16.16

- **Storage:** 32 bits (`int32_t`)
- **Sign bit:** 1 bit
- **Integer bits:** 15 bits
- **Fractional bits:** 16 bits
- **Scale factor:** 2^16 = 65536

```
┌──────┬─────────────────────┬─────────────────────────┐
│ sign │   integer (15 bits) │  fractional (16 bits)   │
└──────┴─────────────────────┴─────────────────────────┘
 bit 31     bits 30-16            bits 15-0
```

The value 1.0 is stored as 65536 (because 65536 × 2^(-16) = 1.0).

The value 0.5 is stored as 32768 (because 32768 × 2^(-16) = 0.5).

---

## Range vs Precision

Every fixed-point format is a trade-off between **range** (how big can values get?) and **precision** (how small a difference can you represent?).

| Format | Storage | Range | Precision | Use Case |
|--------|---------|-------|-----------|----------|
| Q1.15 | 16-bit | [-1, +1) | 3.05×10⁻⁵ | Normalised audio/signals |
| Q16.16 | 32-bit | [-32768, +32768) | 1.53×10⁻⁵ | General purpose |
| Q8.24 | 32-bit | [-128, +128) | 5.96×10⁻⁸ | High precision, small range |
| Q32.32 | 64-bit | [-2.1B, +2.1B) | 2.33×10⁻¹⁰ | Accumulators only |

**Key insight:** More fractional bits = more precision, but less range.

### Choosing a Format

1. **Determine your range** — what's the largest value you need?
2. **Determine your precision** — what's the smallest step you need?
3. **Pick the smallest format that fits both**

---

## The Type Definition

In C99, we define fixed-point types as aliases to standard integer types:

```c
#include <stdint.h>

typedef int16_t q1_15_t;    /* Q1.15: normalised signals */
typedef int32_t q16_16_t;   /* Q16.16: general purpose */
typedef int32_t q8_24_t;    /* Q8.24: high precision */
typedef int64_t q32_32_t;   /* Q32.32: accumulators only */
```

The type alias makes the intent clear, but underneath it's just an integer.

---

## Scale Factor Constants

Define your scale factors as constants:

```c
#define Q16_16_FRAC_BITS  16
#define Q16_16_SCALE      (1 << 16)           /* 65536 */
#define Q16_16_ONE        (1 << 16)           /* 1.0 in Q16.16 */
#define Q16_16_HALF       (1 << 15)           /* 0.5 in Q16.16 */
```

---

## Conversion: Real World ↔ Fixed-Point

### Integer to Fixed-Point

Shift left by F bits:

```c
q16_16_t int_to_q16_16(int16_t i) {
    return (q16_16_t)i << Q16_16_FRAC_BITS;
}
```

**Example:** `int_to_q16_16(5)` returns `327680` (which represents 5.0)

### Fixed-Point to Integer

Shift right by F bits (truncates toward zero):

```c
int16_t q16_16_to_int(q16_16_t q) {
    return (int16_t)(q >> Q16_16_FRAC_BITS);
}
```

**Example:** `q16_16_to_int(327680)` returns `5`

### Float to Fixed-Point (Boundary Only!)

**Warning:** Only use this at initialisation or in test harnesses. Never in hot paths.

```c
q16_16_t float_to_q16_16(float f) {
    return (q16_16_t)(f * Q16_16_SCALE);
}
```

**Example:** `float_to_q16_16(1.5f)` returns `98304` (which represents 1.5)

### Fixed-Point to Float (Debug Only!)

**Warning:** Only use this for debugging or display. Never in production logic.

```c
float q16_16_to_float(q16_16_t q) {
    return (float)q / Q16_16_SCALE;
}
```

---

## Why No Floats in Core Logic?

The moment you use floating-point in your computation:

1. **Determinism is lost** — results may vary across platforms
2. **Error bounds become unprovable** — you can't certify behaviour
3. **The whole point is defeated** — you're back to the problems from Lesson 00

Floating-point conversion is permitted **only at boundaries:**

- **Input:** Convert sensor readings to fixed-point once, at initialisation
- **Output:** Convert to float for display or logging only

Everything in between must be pure integer arithmetic.

---

## Worked Example

Let's trace through a simple calculation:

**Goal:** Represent 3.75 and 2.25, then add them.

```c
#include <stdio.h>
#include <stdint.h>

typedef int32_t q16_16_t;

#define Q16_16_FRAC_BITS  16
#define Q16_16_SCALE      (1 << 16)

int main(void) {
    /* Convert at boundary (initialisation) */
    q16_16_t a = (q16_16_t)(3.75f * Q16_16_SCALE);  /* 245760 */
    q16_16_t b = (q16_16_t)(2.25f * Q16_16_SCALE);  /* 147456 */
    
    /* Pure integer arithmetic */
    q16_16_t c = a + b;  /* 393216 */
    
    /* Convert at boundary (display only) */
    printf("a = %d (%.4f)\n", a, (float)a / Q16_16_SCALE);
    printf("b = %d (%.4f)\n", b, (float)b / Q16_16_SCALE);
    printf("c = %d (%.4f)\n", c, (float)c / Q16_16_SCALE);
    
    return 0;
}
```

**Output:**
```
a = 245760 (3.7500)
b = 147456 (2.2500)
c = 393216 (6.0000)
```

The addition `a + b` is just integer addition. No floating-point. Bit-identical on every platform.

---

## The Determinism Guarantee

Because fixed-point uses only integer operations:

- **Same inputs → same outputs**, always
- **Every platform**, every compiler, every time
- **Provable bounds** — you know exactly what can happen

This is why fixed-point is used in:

- Avionics (DO-178C)
- Medical devices (IEC 62304)
- Automotive safety (ISO 26262)
- Anywhere lives depend on predictable behaviour

---

## Summary

- Fixed-point = integers with implicit scale factor
- **Qm.F notation** describes the format (m integer bits, F fractional bits)
- More fractional bits = more precision, less range
- Convert to/from float **only at boundaries**
- Core logic uses **pure integer arithmetic**
- Result: **deterministic, provable, portable**

---

## Examples

See the `examples/` directory:

- [q16_16_basics.c](examples/q16_16_basics.c) — basic Q16.16 operations
- [format_comparison.c](examples/format_comparison.c) — comparing different Q formats

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

Now that you understand the representation, let's learn how to do arithmetic safely.

[Lesson 02: Arithmetic Operations →](../02-arithmetic-operations/)

---

*"An integer is an integer is an integer. That's the point."*
