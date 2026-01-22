# Q Format Reference

Quick reference for common fixed-point formats.

## Format Notation

**Qm.n** = m integer bits (including sign) + n fractional bits

Total bits = m + n

## Common Formats

| Format | Bits | Range | Precision | Typical Use |
|--------|------|-------|-----------|-------------|
| Q1.15 | 16 | [-1, 1) | 3.05×10⁻⁵ | Audio, normalised signals |
| Q1.31 | 32 | [-1, 1) | 4.66×10⁻¹⁰ | High-precision normalised |
| Q16.16 | 32 | [-32768, 32768) | 1.53×10⁻⁵ | General purpose |
| Q8.24 | 32 | [-128, 128) | 5.96×10⁻⁸ | High precision, limited range |
| Q32.32 | 64 | [-2.1B, 2.1B) | 2.33×10⁻¹⁰ | Accumulators |

## Conversion Formulas

```c
// Float to Qm.n (initialisation only)
int32_t float_to_q16_16(float f) {
    return (int32_t)(f * 65536.0f);
}

// Qm.n to float (debug only)
float q16_16_to_float(int32_t q) {
    return (float)q / 65536.0f;
}

// Integer to Qm.n
int32_t int_to_q16_16(int16_t i) {
    return (int32_t)i << 16;
}

// Qm.n to integer (truncates)
int16_t q16_16_to_int(int32_t q) {
    return (int16_t)(q >> 16);
}
```

## Choosing a Format

1. **Determine your range** — what's the largest value you need?
2. **Determine your precision** — what's the smallest step you need?
3. **Pick the smallest format that fits both**

Example: Temperature sensor reading 0-100°C with 0.01° precision
- Range needs: 7 integer bits (128 > 100)
- Precision needs: ~7 fractional bits (1/128 ≈ 0.0078 < 0.01)
- Choice: Q8.8 (16-bit) or Q16.16 (32-bit) for headroom
