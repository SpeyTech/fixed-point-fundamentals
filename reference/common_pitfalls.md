# Common Fixed-Point Pitfalls

Mistakes that will bite you.

## 1. Forgetting to Widen Before Multiply

```c
// WRONG — overflows silently
int32_t mul_bad(int32_t a, int32_t b) {
    return (a * b) >> 16;  // Overflow before shift!
}

// RIGHT — widen first
int32_t mul_good(int32_t a, int32_t b) {
    int64_t wide = (int64_t)a * (int64_t)b;
    return (int32_t)(wide >> 16);
}
```

## 2. Signed Integer Overflow (Undefined Behaviour)

```c
// WRONG — undefined behaviour in C
int32_t add_bad(int32_t a, int32_t b) {
    return a + b;  // UB if overflow!
}

// RIGHT — detect and saturate
int32_t add_safe(int32_t a, int32_t b) {
    int64_t wide = (int64_t)a + (int64_t)b;
    if (wide > INT32_MAX) return INT32_MAX;
    if (wide < INT32_MIN) return INT32_MIN;
    return (int32_t)wide;
}
```

## 3. Mixing Q Formats Without Conversion

```c
// WRONG — different scales
int32_t a_q16 = ...;  // Q16.16
int32_t b_q24 = ...;  // Q8.24
int32_t c = a_q16 + b_q24;  // Garbage!

// RIGHT — convert first
int32_t b_as_q16 = b_q24 >> 8;  // Convert Q8.24 to Q16.16
int32_t c = a_q16 + b_as_q16;
```

## 4. Float Conversion in Hot Paths

```c
// WRONG — non-deterministic at runtime
for (int i = 0; i < 1000000; i++) {
    int32_t x = (int32_t)(sensor_reading * 65536.0f);  // Bad!
    process(x);
}

// RIGHT — convert at boundaries only
int32_t x = float_to_q16(initial_reading);  // Once, at init
for (int i = 0; i < 1000000; i++) {
    x = update_fixed(x);  // All fixed-point
}
```

## 5. Assuming Truncation Is Fine

```c
// Truncation introduces bias toward zero
// After millions of operations, errors accumulate

// Use round-to-nearest-even for unbiased results
int32_t round_rne(int64_t x, int shift) {
    int64_t half = 1LL << (shift - 1);
    int64_t mask = (1LL << shift) - 1;
    int64_t frac = x & mask;
    int64_t quot = x >> shift;
    
    if (frac > half) return quot + 1;
    if (frac < half) return quot;
    return quot + (quot & 1);  // Round to even
}
```

## 6. Forgetting Division Scales Wrong

```c
// Division removes the scale factor
int32_t a_q16 = int_to_q16(10);  // 10.0 in Q16.16
int32_t b_q16 = int_to_q16(2);   // 2.0 in Q16.16

// WRONG
int32_t c = a_q16 / b_q16;  // Result is 5, not 5.0 in Q16.16!

// RIGHT — pre-scale numerator
int32_t div_q16(int32_t a, int32_t b) {
    int64_t wide = (int64_t)a << 16;
    return (int32_t)(wide / b);
}
```
