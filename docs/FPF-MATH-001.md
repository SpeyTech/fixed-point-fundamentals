# FPF-MATH-001: Fixed-Point Fundamentals — Mathematical Closure Architecture

**Component:** fixed-point-fundamentals  
**Version:** 1.0  
**Status:** ✅ APPROVED  
**Date:** January 2026  
**Language Constraint:** Strict C99 (no compiler extensions, no external dependencies)  
**License:** MIT (course + reference implementations)

---

## 1. Overview

This document defines the mathematical closure architecture for the fixed-point-fundamentals course: the formal numeric domains, deterministic rounding rules, and overflow semantics that guarantee all taught operations remain closed, deterministic, and auditable in strict C99.

**Course philosophy alignment:** "Prove first, code second."

**Implementation alignment:** "Literal transcription of math" and "C99 standard, no external dependencies."

---

## 2. Fixed-Point Model

### 2.1 Type Definition

A fixed-point type is defined by:

- **storage width** W (bits)
- **signedness** S ∈ {signed, unsigned}
- **fractional bits** F (scale factor 2^F)

A stored integer `r` represents the real value:

```
value(r) = r · 2^(-F)
```

**Notation:**

- **Qm.F** (signed) where m = W − 1 − F
- **UQm.F** (unsigned) where m = W − F

### 2.2 Bit-Field Layout

![Q16.16 Bit Layout](d1-q16-16-bit-layout.svg)

**Signed Qm.F (W bits):**

```
┌──────┬─────────────────────┬─────────────────────────┐
│ sign │   integer bits (m)  │  fractional bits (F)    │
│ 1bit │       m bits        │        F bits           │
└──────┴─────────────────────┴─────────────────────────┘
```

**Q16.16 Example (32 bits total):**

```
┌──────┬─────────────────────┬─────────────────────────┐
│  S   │     15 bits         │       16 bits           │
│      │   integer part      │    fractional part      │
└──────┴─────────────────────┴─────────────────────────┘
 bit 31     bits 30-16            bits 15-0

Range:     [-32768.0, 32767.99998...]
Precision: 1/65536 ≈ 0.0000153
```

---

## 3. Representable Domain and Closure Contract

### 3.1 Representable Set (Raw Integers)

For **signed** W-bit storage:

```
r ∈ {-2^(W-1), ..., 2^(W-1) - 1}
```

For **unsigned** W-bit storage:

```
r ∈ {0, ..., 2^W - 1}
```

The representable real set D(W, F, S) is the scaled image of these integers under r ↦ r · 2^(-F).

### 3.2 Closure Contract

For any operator ∘ ∈ {⊕, ⊖, ⊗, ⊘} defined for a type T, and any inputs a, b ∈ D(T):

1. The result **must** be in D(T), **or**
2. A defined boundary element of D(T) (saturation), with a raised fault flag.

**No operation may rely on:**

- Floating-point execution in core logic (only allowed at explicit boundaries)
- Undefined behaviour (e.g., signed overflow in C)

---

## 4. Canonical Course Formats

The course teaches these common formats and their trade-offs:

| Name | Storage | Signed | Fractional F | Range | Precision | Use Case |
|------|---------|--------|--------------|-------|-----------|----------|
| Q1.15 | int16_t | Yes | 15 | [-1, 1) | 3.05×10⁻⁵ | Normalised signals / audio |
| Q16.16 | int32_t | Yes | 16 | [-32768, 32768) | 1.53×10⁻⁵ | General-purpose fixed-point |
| Q8.24 | int32_t | Yes | 24 | [-128, 128) | 5.96×10⁻⁸ | Higher precision, limited range |
| Q32.32 | int64_t | Yes | 32 | [-2.1B, 2.1B) | 2.33×10⁻¹⁰ | Accumulators (sums only) |

**Critical C99 constraint:** Q32.32 is accumulator-only in this architecture (§8.0). Multiplicative operations would require 128-bit intermediates, which are not portable C99.

---

## 5. Determinism Boundaries and Forbidden Operations

### 5.1 Boundary Rule (Float Usage)

Floating-point conversion is permitted **only** at explicit boundaries:

- **Initialisation / test harness:** float → fixed
- **Debug / display only:** fixed → float

Runtime float conversion in hot paths breaks determinism and is **forbidden**.

### 5.2 Forbidden in Core Logic

| Forbidden | Reason | Required Alternative |
|-----------|--------|----------------------|
| Signed integer overflow | UB in C (closure breach) | Widen + check + saturate |
| Mixed-Q arithmetic without explicit rescale | Violates scale invariants | Explicit rescale step |
| Implicit narrowing casts | Silent truncation | Checked narrowing with clamp |
| Q32.32 multiply/divide | Requires 128-bit intermediate | Forbidden (accumulator-only) |

---

## 6. Fault Model (Sticky, Auditable)

### 6.1 Fault Flags

```c
typedef struct {
    uint32_t overflow      : 1;  /* saturated high or low */
    uint32_t underflow     : 1;  /* unsigned below 0 (optional policy) */
    uint32_t div_zero      : 1;  /* division by zero attempted */
    uint32_t invalid_shift : 1;  /* shift >= bit width, or negative shift */
    uint32_t _reserved     : 28;
} fpf_fault_flags_t;
```

### 6.2 Sticky Semantics

Faults are **sticky** across a computation pipeline (e.g., PID loop), enabling post-mortem audit.

```c
static inline int fpf_has_fault(const fpf_fault_flags_t *f) {
    return (int)(f->overflow | f->underflow | f->div_zero | f->invalid_shift);
}
```

---

## 7. Deterministic Rounding

### 7.1 Supported Rounding Modes

| Mode | Name | Determinism | Bias |
|------|------|-------------|------|
| TRUNC | Truncate toward zero | Deterministic | Biased toward zero |
| RHU | Round half up | Deterministic | Biased positive |
| RNE | Round half to even | Deterministic | Unbiased for statistics |

### 7.2 RNE Rule (Tie-to-Even)

For an arithmetic right shift by k (i.e., divide by 2^k), RNE must:

1. Round to nearest
2. On exact halves, choose the **even** result

![RNE Number Line](d6-rne-number-line.svg)

**Examples:**

| Value | RNE Result | Reason |
|-------|------------|--------|
| 1.5 | 2 | Tie → even (2) |
| 2.5 | 2 | Tie → even (2) |
| 3.5 | 4 | Tie → even (4) |
| -1.5 | -2 | Tie → even (-2) |
| -2.5 | -2 | Tie → even (-2) |

**C99 negative-modulo trap avoidance:** This spec does not rely on `%` for power-of-2 remainder extraction in rounding logic. For power-of-2 divisors, remainder inspection must be implemented using absolute-value decomposition (portable) rather than signed `%` assumptions.

---

## 8. Closed Operations (Reference Math & C99 Constraints)

All operations are defined over raw integers a_r, b_r with width W and fractional bits F.

### 8.0 Architectural Constraints (The C99 Limit)

Standard C99 guarantees `int64_t` but does **not** guarantee `int128_t`. Therefore:

- **Transmission types (W ≤ 32):** Support add/sub/mul/div using `int64_t` intermediates.
- **Accumulator types (W = 64):** Support add/sub **only**. Mul/div are forbidden.

**Usage rule:** Q32.32 is strictly for sums / long-run aggregation (lesson 06 "Accumulators").

### 8.1 Addition / Subtraction (All W ≤ 64)

**Math:**

```
(a ⊕ b)_r = clamp_W(a_r + b_r)
(a ⊖ b)_r = clamp_W(a_r - b_r)
```

**C99 implementation contract:**

- For W ≤ 32: widen to `int64_t`, compute, clamp.
- For W = 64: detect overflow without widening (portable signed overflow detection).

**Portable overflow detection (signed add):**

For `int64_t a, b`, let `s = a + b`. Overflow occurred iff:

- `b > 0` and `s < a`, OR
- `b < 0` and `s > a`

On overflow:

- Set `overflow` flag
- Return `INT64_MAX` if positive overflow, else `INT64_MIN`

![Saturation Curve](d7-saturation-curve.svg)

### 8.2 Multiplication (W ≤ 32 only)

**Math:**

```
p = a_r · b_r
(a ⊗ b)_r = clamp_W(RNE_shift(p, F))
```

**C99 implementation contract:**

1. Compute `int64_t p = (int64_t)a_r * (int64_t)b_r;`
2. Apply RNE when shifting right by F
3. Clamp back to W-bit destination

#### 8.2.1 RNE Shift for Signed int64_t (Portable, No Negative-Modulo)

Define:

- `k = F` (1 ≤ k ≤ 31 for W ≤ 32 formats used in course)
- `mag = abs(p)` computed safely in unsigned space
- `q = mag >> k`
- `rem = mag & ((1ULL << k) - 1)`
- `half = 1ULL << (k - 1)`

**RNE decision:**

- If `rem > half` → increment q
- If `rem == half` and `(q & 1) == 1` → increment q (tie to even)
- Else no increment

**Reapply sign:**

- If `p < 0` → result = `-(int64_t)q`
- Else result = `+(int64_t)q`

**Closure note:** Remainder inspection is performed on magnitude, avoiding C99 `%` behaviour for negatives.

### 8.3 Division (W ≤ 32 only)

**Math:**

```
(a ⊘ b)_r = clamp_W(RNE(a_r · 2^F / b_r))
```

**C99 implementation contract (deterministic, fully defined):**

**Step 1 — Zero check:**

If `b_r == 0`:
- Set `div_zero` flag
- Return saturation bound:
  - If signed: `INT32_MAX` when `a_r >= 0`, else `INT32_MIN`
  - If unsigned: `UINT32_MAX`

**Step 2 — Signed division overflow ("INT_MIN / -1 trap"):**

If signed and `a_r == INT32_MIN && b_r == -1`:
- Set `overflow` flag
- Return `INT32_MAX`

**Step 3 — Widen & scale:**

```c
int64_t num = ((int64_t)a_r << F);
```

(Valid for W ≤ 32 and F ≤ 31 in this course)

**Step 4 — Quotient + remainder:**

```c
int64_t q0 = num / b_r;
int64_t rem = num % b_r;
```

(Here `%` is safe because rounding uses absolute values, not sign-sensitive "half detection".)

**Step 5 — RNE on exact rational:**

Let:
- `A = abs(rem)`
- `B = abs(b_r)`

Compare `2 * A` with `B`:
- If `2 * A > B` → increment magnitude of q0
- If `2 * A == B` → increment magnitude if q0 is odd (tie to even)

Increment direction: toward +∞ if q0 positive, toward −∞ if negative (i.e., increase magnitude by 1).

**Step 6 — Clamp:**

Saturate to destination range; set `overflow` flag on clamp.

### 8.4 Q32.32 Summary Table (C99-safe)

| Operation | Q16.16 / Q8.24 (W=32) | Q32.32 (W=64) |
|-----------|----------------------|---------------|
| Add | ✅ (widen to 64) | ✅ (overflow detect) |
| Sub | ✅ (widen to 64) | ✅ (overflow detect) |
| Mul | ✅ (64-bit intermediate) | ❌ Forbidden (needs 128-bit) |
| Div | ✅ (scale-then-divide) | ❌ Forbidden (needs 128-bit) |

---

## 9. Conversion Contract (Scale Discipline)

Conversions must be **explicit** and **deterministic** (lesson 05).

### 9.1 Integer ↔ Fixed

- **int_to_fixed(i):** `i << F` (checked shift; clamp on overflow)
- **fixed_to_int(r):** `RNE_shift(r, F)` or `TRUNC` (explicit choice)

### 9.2 Fixed ↔ Fixed (Rescale)

To convert from fractional bits F_a to F_b:

- If `F_b > F_a`: left shift by `F_b - F_a` (checked + clamp)
- If `F_b < F_a`: RNE shift right by `F_a - F_b`

**Mixing Q formats without rescale is a contract violation.**

---

## 10. Core Invariants

1. **Scale invariant:** Every stored integer is interpreted with exactly one declared F.

2. **No-UB invariant:** No signed overflow; no invalid shifts.

3. **Determinism invariant:** Same inputs + same rounding mode ⇒ bit-identical results across platforms (within C99 integer semantics).

4. **Accumulator-only invariant (Q32.32):** Q32.32 may be used for sum/aggregate add/sub only.

---

## 11. Test Vectors (Closure Evidence)

### 11.1 RNE Examples (Concept)

| Input | Output | Reason |
|-------|--------|--------|
| 1.5 | 2 | Tie → even |
| 2.5 | 2 | Tie → even |
| 3.5 | 4 | Tie → even |

### 11.2 Saturating Add (Q16.16 stored in int32)

If `a = INT32_MAX`, `b = 1`:

- Result = `INT32_MAX`
- Flag: `overflow` set

### 11.3 Division Overflow Trap

If `a_r = INT32_MIN`, `b_r = -1`:

- Result = `INT32_MAX`
- Flag: `overflow` set

### 11.4 Q32.32 Enforcement

Any attempt to define `q32_32_mul()` or `q32_32_div()` in the reference layer **SHALL FAIL** review (out of architecture for strict C99).

---

## 12. Course Traceability Matrix

| Topic | Section | Lessons |
|-------|---------|---------|
| Q notation, scaling, range/precision | §2–§4 | 01-fixed-point-fundamentals |
| Add/Sub/Mul/Div mechanics (W ≤ 32) | §8.1–§8.3 | 02-arithmetic-operations |
| Overflow + saturation + sticky faults | §6, §8.1 | 03-overflow-and-saturation |
| Rounding modes + RNE | §7, §8.2–§8.3 | 04-rounding-strategies |
| Conversion boundaries | §9 | 05-conversion |
| Accumulators + patterns | §4, §8.0, §8.4 | 06-practical-patterns |
| Choosing formats | §4, §8.4, §10 | 07-when-to-use-what |

---

## 13. Diagram Index

**Included in this document (docs/):**

| ID | Section | File | Description |
|----|---------|------|-------------|
| D1 | §2.2 | `d1-q16-16-bit-layout.svg` | Q16.16 bit layout (sign, integer, fractional regions) |
| D6 | §7.2 | `d6-rne-number-line.svg` | Number line showing RNE behaviour at tie points |
| D7 | §8.1 | `d7-saturation-curve.svg` | Saturation curve (linear region + flat boundaries) |

**For lesson materials:**

| ID | Lesson | Description |
|----|--------|-------------|
| D2 | 01 | Number line showing representable values with precision gaps |
| D3 | 01/07 | Range vs precision trade-off comparison across formats |
| D4 | 05 | System boundary diagram (where float conversion is permitted) |
| D5 | 03 | Pipeline showing sticky fault flag propagation |
| D8 | 05 | Conversion flow between Q formats |

---

## 14. Document Control

| Version | Date | Author | Change |
|---------|------|--------|--------|
| 1.0 | January 2026 | William Murray | Finalised for C99 closure; Q32.32 accumulator-only; negative-modulo + INT_MIN/-1 fixes |

---

*Teaching the fundamentals. Production implementations belong elsewhere; this course remains MIT, standalone, and strictly C99.*

Copyright © 2026 William Murray. MIT License.
