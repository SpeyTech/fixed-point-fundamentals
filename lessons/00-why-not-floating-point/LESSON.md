# Lesson 00: Why Not Floating Point?

Before learning fixed-point, you need to understand why floating-point fails.

## The Problem

IEEE 754 floating-point is the default for most programming. It's convenient, well-supported, and "good enough" for most applications.

But "good enough" isn't good enough when:

- **Lives depend on correct answers**
- **Results must match across platforms**
- **Errors accumulate over millions of operations**
- **You need to prove your system is correct**

This lesson shows you real failures caused by floating-point arithmetic, and explains *why* they happened.

---

## The Illusion of Precision

Floating-point numbers look precise. They're not.

```c
#include <stdio.h>

int main(void) {
    float a = 0.1f;
    float b = 0.2f;
    float c = a + b;
    
    if (c == 0.3f) {
        printf("Equal\n");
    } else {
        printf("Not equal: %.20f\n", c);
    }
    return 0;
}
```

**Output:**
```
Not equal: 0.30000001192092895508
```

Why? Because 0.1, 0.2, and 0.3 cannot be represented exactly in binary floating-point. Every operation introduces a small error. These errors accumulate.

---

## Real-World Failure: Patriot Missile (1991)

On 25 February 1991, a Patriot missile battery in Dhahran, Saudi Arabia, failed to intercept an incoming Scud missile. 28 American soldiers died.

**The cause:** A floating-point timing error.

The Patriot's system clock counted time in 0.1-second increments. But 0.1 cannot be represented exactly in binary:

```
0.1 (decimal) = 0.0001100110011001100... (binary, repeating)
```

The system used a 24-bit register, truncating this to:

```
0.00011001100110011001100 (binary)
```

The error per 0.1 seconds: approximately 0.000000095 seconds.

Sounds tiny. But the battery had been running for about 100 hours:

```
100 hours × 60 minutes × 60 seconds × 10 ticks/second = 3,600,000 ticks

Error = 3,600,000 × 0.000000095 ≈ 0.34 seconds
```

A Scud missile travels at approximately 1,676 metres per second. In 0.34 seconds:

```
1,676 m/s × 0.34 s ≈ 570 metres
```

The Patriot was looking for the Scud **570 metres from where it actually was**. It never saw it coming.

**The lesson:** Small floating-point errors, accumulated over time, can be catastrophic.

---

## Real-World Failure: Ariane 5 (1996)

On 4 June 1996, the Ariane 5 rocket exploded 37 seconds after launch. The rocket and its payload were worth approximately $370 million.

**The cause:** A floating-point to integer conversion overflow.

The rocket's inertial reference system measured horizontal velocity as a 64-bit floating-point number. This value was then converted to a 16-bit signed integer for another system.

The Ariane 5 was faster than its predecessor (Ariane 4). The horizontal velocity exceeded 32,767 — the maximum value for a 16-bit signed integer.

The conversion overflowed. The guidance system received garbage data. The rocket thought it was wildly off course and attempted to "correct" by swinging its engines hard over. The aerodynamic forces tore it apart.

**The lesson:** Floating-point values can exceed the range of fixed-width integers. Without explicit bounds checking, this causes silent corruption or crashes.

---

## The Platform Problem

Even when floating-point doesn't overflow, it may give different answers on different platforms.

### Why Results Vary

1. **Extended precision:** x87 FPU uses 80-bit internal registers; SSE uses 64-bit. Same code, different results.

2. **Compiler optimisations:** `-ffast-math` reorders operations, changing rounding behaviour.

3. **Instruction selection:** Different CPUs may use different instructions for the same operation.

4. **Fused multiply-add:** `a * b + c` computed in one instruction rounds differently than two separate operations.

### Example: Cross-Platform Divergence

```c
double compute(double a, double b, double c) {
    return a * b + c;
}
```

Compile with:
- GCC on x86_64 with SSE: one result
- GCC on x86 with x87: different result  
- Clang with `-ffast-math`: possibly different again
- ARM with FMA instruction: yet another result

For games or graphics, nobody notices. For safety-critical systems, this is unacceptable.

---

## Accumulation Drift

Even if you stay on one platform, errors accumulate over time.

```c
#include <stdio.h>

int main(void) {
    float sum = 0.0f;
    
    for (int i = 0; i < 1000000; i++) {
        sum += 0.1f;
    }
    
    printf("Expected: 100000.0\n");
    printf("Actual:   %.1f\n", sum);
    printf("Error:    %.1f\n", sum - 100000.0f);
    
    return 0;
}
```

**Output:**
```
Expected: 100000.0
Actual:   100958.3
Error:    958.3
```

Almost 1% error from simply adding the same number repeatedly. In a control loop running for hours, these errors compound.

---

## When Floating-Point Is Dangerous

Floating-point becomes dangerous when:

| Condition | Risk |
|-----------|------|
| Long-running systems | Error accumulation |
| Cross-platform deployment | Non-reproducible results |
| Safety-critical decisions | Unprovable bounds |
| Financial calculations | Rounding disputes |
| Certification required | Cannot demonstrate correctness |

---

## What Fixed-Point Solves

Fixed-point arithmetic addresses all of these:

| Problem | Fixed-Point Solution |
|---------|---------------------|
| Representation error | Known, bounded, explicit |
| Platform variation | Bit-identical across all platforms |
| Accumulation drift | Controlled, predictable |
| Overflow | Detectable, with fault flags |
| Certification | Provable bounds, deterministic |

The trade-off: you must manage scale factors and ranges yourself. But you gain **determinism** — the same inputs always produce the same outputs, everywhere.

---

## Summary

- Floating-point **cannot represent** many decimal values exactly
- Small errors **accumulate** over time and iterations
- Results **vary across platforms** due to precision, optimisation, and instruction differences
- Real systems have **failed catastrophically** due to floating-point issues
- Fixed-point gives you **determinism** at the cost of manual scale management

---

## Examples

See the `examples/` directory for runnable demonstrations:

- [rounding_surprise.c](examples/rounding_surprise.c) — 0.1 + 0.2 ≠ 0.3
- [accumulation_drift.c](examples/accumulation_drift.c) — error growth over iterations
- [platform_divergence.c](examples/platform_divergence.c) — different results on different settings

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Next

Now that you understand why floating-point fails, let's learn what fixed-point is and how it works.

[Lesson 01: Fixed-Point Fundamentals →](../01-fixed-point-fundamentals/)

---

*"If you can't prove it's correct, assume it's wrong."*
