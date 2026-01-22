# FPF-STRUCT-001: Fixed-Point Fundamentals — Data Structure Specification

**Component:** fixed-point-fundamentals  
**Version:** 1.0  
**Status:** ✅ APPROVED  
**Date:** January 2026  
**Language Constraint:** Strict C99 (no compiler extensions, no external dependencies)  
**License:** MIT (course + reference implementations)

---

## 1. Overview

This document defines all data structures, type aliases, and memory layouts for the fixed-point-fundamentals course. All structures are designed for:

- **Portability:** Strict C99, no compiler extensions
- **Determinism:** No padding ambiguity, explicit sizes
- **Auditability:** Clear memory budgets, no hidden state

**Relationship to FPF-MATH-001:** This document implements the types and fault model defined in the mathematical specification.

---

## 2. Platform Assumptions

| Requirement | Specification |
|-------------|---------------|
| C Standard | C99 (ISO/IEC 9899:1999) |
| `int8_t`, `int16_t`, `int32_t`, `int64_t` | Required (via `<stdint.h>`) |
| `CHAR_BIT` | 8 |
| Endianness | Not assumed (structures are endian-neutral) |
| `int128_t` | **Not available** (C99 constraint) |

---

## 3. Fixed-Point Type Aliases

### 3.1 Primary Types

```c
#include <stdint.h>

/* Q1.15: Normalised signals, audio (-1 to +1 range) */
typedef int16_t q1_15_t;

/* Q16.16: General-purpose fixed-point */
typedef int32_t q16_16_t;

/* Q8.24: High precision, limited range */
typedef int32_t q8_24_t;

/* Q32.32: Accumulator only (add/sub permitted, mul/div forbidden) */
typedef int64_t q32_32_t;
```

### 3.2 Type Properties

| Type | Storage | Signed | Fractional Bits | Integer Bits | Range | Precision |
|------|---------|--------|-----------------|--------------|-------|-----------|
| `q1_15_t` | 16 bits | Yes | 15 | 0 + sign | [-1, +0.99997] | 3.05×10⁻⁵ |
| `q16_16_t` | 32 bits | Yes | 16 | 15 + sign | [-32768, +32767.99...] | 1.53×10⁻⁵ |
| `q8_24_t` | 32 bits | Yes | 24 | 7 + sign | [-128, +127.99...] | 5.96×10⁻⁸ |
| `q32_32_t` | 64 bits | Yes | 32 | 31 + sign | [-2.1×10⁹, +2.1×10⁹] | 2.33×10⁻¹⁰ |

### 3.3 Scale Factor Constants

```c
/* Scale factors (2^F) */
#define Q1_15_SCALE   (1 << 15)           /* 32768 */
#define Q16_16_SCALE  (1 << 16)           /* 65536 */
#define Q8_24_SCALE   (1L << 24)          /* 16777216 - explicit long for safety */
#define Q32_32_SCALE  (1LL << 32)         /* 4294967296 */

/* Fractional bit counts */
#define Q1_15_FRAC_BITS   15
#define Q16_16_FRAC_BITS  16
#define Q8_24_FRAC_BITS   24
#define Q32_32_FRAC_BITS  32
```

### 3.4 Boundary Constants

```c
/* Q16.16 boundaries (most commonly used) */
#define Q16_16_MAX    INT32_MAX           /* +32767.99998 real */
#define Q16_16_MIN    INT32_MIN           /* -32768.0 real */
#define Q16_16_ONE    (1 << 16)           /* 1.0 real */
#define Q16_16_HALF   (1 << 15)           /* 0.5 real */

/* Q8.24 boundaries */
#define Q8_24_MAX     INT32_MAX
#define Q8_24_MIN     INT32_MIN
#define Q8_24_ONE     (1L << 24)

/* Q32.32 boundaries (accumulator only) */
#define Q32_32_MAX    INT64_MAX
#define Q32_32_MIN    INT64_MIN
#define Q32_32_ONE    (1LL << 32)
```

---

## 4. Fault Flags Structure

### 4.1 Definition

```c
/**
 * Fault flags for fixed-point operations.
 * 
 * Semantics: Sticky (once set, remain set until explicitly cleared).
 * Purpose: Post-mortem audit of computation pipelines.
 * 
 * Size: 4 bytes (32 bits)
 */
typedef struct {
    uint32_t overflow      : 1;  /* Result saturated (high or low) */
    uint32_t underflow     : 1;  /* Unsigned result below zero */
    uint32_t div_zero      : 1;  /* Division by zero attempted */
    uint32_t invalid_shift : 1;  /* Shift count >= bit width or negative */
    uint32_t _reserved     : 28; /* Reserved for future use (must be zero) */
} fpf_fault_flags_t;
```

### 4.2 Memory Layout

```
Byte 0: Flags (overflow, underflow, div_zero, invalid_shift)
Bytes 1-3: Reserved padding (zero)

Total: 4 bytes
```

### 4.3 Operations

```c
static inline void fpf_fault_clear(fpf_fault_flags_t *f) {
    f->overflow = 0;
    f->underflow = 0;
    f->div_zero = 0;
    f->invalid_shift = 0;
    f->_reserved = 0;
}

static inline int fpf_has_fault(const fpf_fault_flags_t *f) {
    return (int)(f->overflow | f->underflow | f->div_zero | f->invalid_shift);
}

static inline void fpf_fault_merge(fpf_fault_flags_t *dst, 
                                   const fpf_fault_flags_t *src) {
    dst->overflow      |= src->overflow;
    dst->underflow     |= src->underflow;
    dst->div_zero      |= src->div_zero;
    dst->invalid_shift |= src->invalid_shift;
}
```

---

## 5. Operation Result Structure

### 5.1 Definition

```c
typedef struct {
    q16_16_t value;              /* 4 bytes */
    fpf_fault_flags_t flags;     /* 4 bytes */
} fpf_result_q16_16_t;           /* Total: 8 bytes */

typedef struct {
    q8_24_t value;               /* 4 bytes */
    fpf_fault_flags_t flags;     /* 4 bytes */
} fpf_result_q8_24_t;            /* Total: 8 bytes */

typedef struct {
    q32_32_t value;              /* 8 bytes */
    fpf_fault_flags_t flags;     /* 4 bytes */
    /* Implicit padding: 4 bytes (compiler-inserted for alignment) */
} fpf_result_q32_32_t;           /* Total: 16 bytes */
```

### 5.2 Memory Layout (fpf_result_q32_32_t)

![fpf_result_q32_32_t Memory Layout](d-struct-1-q32-32-result-layout.svg)

| Offset | Size | Field | Note |
|--------|------|-------|------|
| 0 | 8 | `value` (int64_t) | 8-byte aligned |
| 8 | 4 | `flags` (struct) | |
| 12 | 4 | PADDING | Added by compiler for alignment |
| **Total** | **16** | | |

**Note:** On most 32-bit and 64-bit architectures (ARM Cortex-M, x64), `int64_t` requires 8-byte alignment. The compiler adds 4 bytes of padding after `flags` to ensure structure size is a multiple of 8.

---

## 6. Rounding Mode Enumeration

### 6.1 Definition

```c
typedef enum {
    FPF_ROUND_TRUNC = 0,  /* Truncate toward zero (biased) */
    FPF_ROUND_RHU   = 1,  /* Round half up (biased positive) */
    FPF_ROUND_RNE   = 2   /* Round half to even (unbiased) */
} fpf_round_mode_t;
```

### 6.2 Default

```c
#define FPF_ROUND_DEFAULT  FPF_ROUND_RNE
```

---

## 7. Context Structure (Optional)

### 7.1 Definition

```c
/**
 * Operation context for configurable behaviour.
 * 
 * Usage: Pass to operations that support multiple rounding modes
 *        or need cumulative fault tracking.
 * Size: 8 bytes
 */
typedef struct {
    fpf_round_mode_t round_mode;   /* 4 bytes (enum is int in C99) */
    fpf_fault_flags_t flags;       /* 4 bytes */
} fpf_context_t;
```

### 7.2 Operations

```c
static inline void fpf_context_init(fpf_context_t *ctx) {
    ctx->round_mode = FPF_ROUND_DEFAULT;
    fpf_fault_clear(&ctx->flags);
}

static inline void fpf_context_init_with_mode(fpf_context_t *ctx,
                                               fpf_round_mode_t mode) {
    ctx->round_mode = mode;
    fpf_fault_clear(&ctx->flags);
}
```

---

## 8. Conversion Helper Types

### 8.1 Format Descriptor

```c
/**
 * Describes a fixed-point format for generic operations.
 * 
 * Usage: Runtime format selection (e.g., conversion functions).
 * Size: 4 bytes
 */
typedef struct {
    uint8_t total_bits;     /* Total storage width (16, 32, or 64) */
    uint8_t frac_bits;      /* Number of fractional bits (F) */
    uint8_t is_signed;      /* 1 = signed, 0 = unsigned */
    uint8_t _reserved;      /* Padding (must be zero) */
} fpf_format_t;
```

### 8.2 Predefined Formats

```c
static const fpf_format_t FPF_FORMAT_Q1_15  = { 16, 15, 1, 0 };
static const fpf_format_t FPF_FORMAT_Q16_16 = { 32, 16, 1, 0 };
static const fpf_format_t FPF_FORMAT_Q8_24  = { 32, 24, 1, 0 };
static const fpf_format_t FPF_FORMAT_Q32_32 = { 64, 32, 1, 0 };
```

---

## 9. Memory Budget Summary

| Structure | Size (bytes) | Alignment | Note |
|-----------|--------------|-----------|------|
| `fpf_fault_flags_t` | 4 | 4 | |
| `fpf_result_q16_16_t` | 8 | 4 | Compact |
| `fpf_result_q8_24_t` | 8 | 4 | Compact |
| `fpf_result_q32_32_t` | 16 | 8 | Includes 4B padding |
| `fpf_context_t` | 8 | 4 | |
| `fpf_format_t` | 4 | 1 | Packed by bytes |

**Total for typical usage (context + result):** 16-24 bytes

---

## 10. Header File Organisation

### 10.1 Recommended Structure

```
include/
├── fpf_types.h       # Type aliases (§3)
├── fpf_faults.h      # Fault flags (§4)
├── fpf_ops.h         # Operation declarations
├── fpf_convert.h     # Conversion functions (§8)
└── fpf.h             # Master include
```

### 10.2 Master Header

```c
/**
 * @file fpf.h
 * @brief Fixed-Point Fundamentals - Master Header
 * @license MIT
 */

#ifndef FPF_H
#define FPF_H

#include "fpf_types.h"
#include "fpf_faults.h"
#include "fpf_ops.h"
#include "fpf_convert.h"

#endif /* FPF_H */
```

---

## 11. Static Assertions (C99 Compatible)

**Note:** Standard `_Static_assert` is C11. For strict C99 compliance, we use a macro fallback.

```c
#include <stdint.h>
#include <limits.h>

#if __STDC_VERSION__ >= 201112L
    /* C11 and later: use native _Static_assert */
    #define FPF_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#else
    /* C99 fallback: negative array size on failure */
    #define FPF_ASSERT_CONCAT_(a, b) a##b
    #define FPF_ASSERT_CONCAT(a, b) FPF_ASSERT_CONCAT_(a, b)
    #define FPF_STATIC_ASSERT(cond, msg) \
        typedef char FPF_ASSERT_CONCAT(static_assert_failed_at_line_, __LINE__) \
        [(cond) ? 1 : -1]
#endif

/* Verify platform assumptions */
FPF_STATIC_ASSERT(CHAR_BIT == 8, "CHAR_BIT must be 8");
FPF_STATIC_ASSERT(sizeof(int16_t) == 2, "int16_t must be 2 bytes");
FPF_STATIC_ASSERT(sizeof(int32_t) == 4, "int32_t must be 4 bytes");
FPF_STATIC_ASSERT(sizeof(int64_t) == 8, "int64_t must be 8 bytes");

/* Verify structure sizes */
FPF_STATIC_ASSERT(sizeof(fpf_fault_flags_t) == 4, "fpf_fault_flags_t size mismatch");
FPF_STATIC_ASSERT(sizeof(fpf_result_q16_16_t) == 8, "fpf_result_q16_16_t size mismatch");
FPF_STATIC_ASSERT(sizeof(fpf_format_t) == 4, "fpf_format_t size mismatch");
```

---

## 12. Course Traceability

| Structure | FPF-MATH-001 Section | Lessons |
|-----------|----------------------|---------|
| Type aliases (§3) | §2, §4 | 01-fixed-point-fundamentals |
| `fpf_fault_flags_t` (§4) | §6 | 03-overflow-and-saturation |
| `fpf_result_*` (§5) | §6, §8 | 02-arithmetic-operations |
| `fpf_round_mode_t` (§6) | §7 | 04-rounding-strategies |
| `fpf_context_t` (§7) | §7 | 06-practical-patterns |
| `fpf_format_t` (§8) | §9 | 05-conversion |

---

## 13. Document Control

| Version | Date | Author | Change |
|---------|------|--------|--------|
| 1.0 | January 2026 | William Murray | Initial release; C99 static assert macro; clarified padding in fpf_result_q32_32_t |

---

*Data structures for deterministic fixed-point arithmetic. Strict C99, no surprises.*

Copyright © 2026 William Murray. MIT License.
