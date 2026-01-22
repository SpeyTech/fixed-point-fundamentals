# Mathematical Foundations: Fixed-Point Representation

## Definition

A Qm.n fixed-point number is an integer representation where:

- **m** = number of integer bits (including sign for signed types)
- **n** = number of fractional bits
- **Total bits** = m + n

## Value Interpretation

For a raw integer value `r` in Qm.n format:

```
real_value = r / 2^n
```

## Range

For signed Qm.n:

```
minimum = -2^(m-1)
maximum = 2^(m-1) - 2^(-n)
```

## Precision

```
precision = 2^(-n)
```

## Q16.16 Example

- m = 16, n = 16
- Range: [-32768.0, 32767.99998...]
- Precision: 1/65536 ≈ 0.0000153

<!-- TODO: Expand with proofs -->
