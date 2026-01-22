# Lesson 07: When to Use What

You now have the complete fixed-point toolkit. The final skill is knowing **when to use it**.

This lesson provides decision frameworks for:
1. **Float vs Fixed** — When does fixed-point make sense?
2. **Format Selection** — Which Q format for which signal?
3. **The Certification Bridge** — How this connects to safety-critical standards

---

## The Float vs Fixed Decision

### When to Use Floating-Point

Floating-point is appropriate when:

| Condition | Why Float Works |
|-----------|-----------------|
| **Prototyping / Research** | Speed of development matters more than determinism |
| **Wide dynamic range** | Signal spans 10+ orders of magnitude (astronomy, physics) |
| **Platform has FPU** | Hardware float is fast and energy-efficient |
| **No certification requirement** | Reproducibility isn't mandated |
| **Transcendentals dominate** | Heavy use of sin/cos/exp/log (and LUTs aren't practical) |

### When to Use Fixed-Point

Fixed-point is required or preferred when:

| Condition | Why Fixed Wins |
|-----------|----------------|
| **Certification required** | DO-178C, IEC 62304, ISO 26262 demand determinism |
| **No FPU available** | Soft-float is 10-100× slower than fixed-point |
| **Bit-exact reproducibility** | Same input must produce same output, always |
| **Formal verification** | Fixed-point is easier to prove correct |
| **Safety-critical control** | Predictable worst-case timing |
| **Resource-constrained** | 8/16-bit MCUs, tight memory budgets |

### The Decision Flowchart

```
                    ┌─────────────────────────────┐
                    │ Is certification required?  │
                    │ (DO-178C, IEC 62304, etc.) │
                    └─────────────┬───────────────┘
                                  │
                    ┌─────────────┴───────────────┐
                    │                             │
                   YES                            NO
                    │                             │
                    ▼                             ▼
            ┌───────────────┐         ┌─────────────────────┐
            │ USE FIXED     │         │ Does platform have  │
            │ (determinism  │         │ hardware FPU?       │
            │  required)    │         └──────────┬──────────┘
            └───────────────┘                    │
                                    ┌────────────┴────────────┐
                                    │                         │
                                   YES                        NO
                                    │                         │
                                    ▼                         ▼
                        ┌─────────────────────┐      ┌───────────────┐
                        │ Is bit-exact        │      │ USE FIXED     │
                        │ reproducibility     │      │ (soft-float   │
                        │ required?           │      │  too slow)    │
                        └──────────┬──────────┘      └───────────────┘
                                   │
                      ┌────────────┴────────────┐
                      │                         │
                     YES                        NO
                      │                         │
                      ▼                         ▼
              ┌───────────────┐        ┌───────────────┐
              │ USE FIXED     │        │ USE FLOAT     │
              │ (determinism) │        │ (convenience) │
              └───────────────┘        └───────────────┘
```

**The short version:** If you're asking "should I use fixed-point?", the answer is probably yes. If certification or determinism matters at all, the answer is definitely yes.

---

## Format Selection Guide

### The Core Trade-off

Every Q format trades **range** for **precision**:

| Format | Range | Precision | Typical Use |
|--------|-------|-----------|-------------|
| **Q1.15** | ±1.0 | 0.00003 | Normalised signals, audio, DSP coefficients |
| **Q8.24** | ±128 | 0.00000006 | PID coefficients, high-precision small values |
| **Q16.16** | ±32768 | 0.000015 | General purpose, sensor data, positions |
| **Q32.32** | ±2.1B | 0.0000000002 | Accumulators, sums (add/sub only!) |

### The Selection Algorithm

**Step 1: Determine your signal's range**

What are the minimum and maximum values you need to represent?

```
dynamic_range = max_value / min_nonzero_value
```

**Step 2: Determine required precision**

What's the smallest change you need to detect?

```
required_precision = smallest_meaningful_difference
```

**Step 3: Match to format**

| If you need... | Use... |
|----------------|--------|
| Range ≤ 1, precision ~0.00003 | Q1.15 |
| Range ≤ 128, precision ~0.0000001 | Q8.24 |
| Range ≤ 32768, precision ~0.00001 | Q16.16 |
| Accumulating many values | Q32.32 (sums only) |

### Quick Reference Table

| Signal Type | Recommended Format | Rationale |
|-------------|-------------------|-----------|
| Audio samples | Q1.15 | Normalised to ±1.0 |
| Sensor readings | Q16.16 | General purpose |
| Angular positions (radians) | Q16.16 | Range ±3.14... fits easily |
| PID coefficients (Kp, Ki, Kd) | Q8.24 | Often small, need precision |
| Running sums / integrals | Q32.32 | Prevent vanishing updates |
| Pixel coordinates | Q16.16 | Sub-pixel precision |
| Temperature (°C) | Q16.16 | Range -32768 to +32767 |
| Normalized weights | Q1.15 | Sum to 1.0 |
| Financial amounts | Q16.16 | ±$32K with sub-cent precision |

### The Mixed-Precision Pattern

Real systems rarely use a single format. The pattern from Lesson 06:

```
┌─────────────────────────────────────────────────────────┐
│                    MIXED-PRECISION PID                  │
├─────────────────────────────────────────────────────────┤
│  Coefficients (Kp, Ki, Kd)     →  Q8.24  (precision)   │
│  State (integral, last_error)  →  Q32.32 (no overflow) │
│  Input/Output (error, control) →  Q16.16 (interface)   │
└─────────────────────────────────────────────────────────┘
```

**Rule:** Match the format to the component's needs, not to a single "system format."

---

## The Certification Bridge

### Why This Matters for Safety-Critical Systems

The techniques in this course directly support certification under:

| Standard | Domain | Key Requirement |
|----------|--------|-----------------|
| **DO-178C** | Aviation | Deterministic execution, traceable requirements |
| **IEC 62304** | Medical devices | Reproducible behaviour, auditable code |
| **ISO 26262** | Automotive | Functional safety, fault detection |
| **IEC 61508** | Industrial | Safety integrity levels (SIL) |

Fixed-point arithmetic provides:

1. **Determinism** — Same inputs → same outputs, always
2. **Bounded execution time** — No floating-point surprises
3. **Traceability** — Math spec → code → test (literal transcription)
4. **Auditability** — Fault flags, overflow detection, clear failure modes

### From Teaching to Production

This course teaches **concepts** with standalone, copy-paste-friendly code.

For **production safety-critical systems**, you need:

| This Course (MIT) | Production Systems (certifiable-*) |
|-------------------|-------------------------------------|
| Teaching implementations | Formally verified implementations |
| Generic examples | DVM (Deterministic Virtual Machine) primitives |
| Standalone, MIT licensed | GPL + CLA, ecosystem integration |
| "Here's how it works" | "Here's proof it works" |

### The certifiable-* Ecosystem

If you're building systems that require certification, the [certifiable-inference](https://github.com/SpeyTech/certifiable-inference) project provides:

- **Bit-identical inference** across x86, ARM, RISC-V
- **Merkle audit trails** for training provenance
- **Formal mathematical specifications** (CT-MATH, CT-STRUCT)
- **DO-178C / IEC 62304 / ISO 26262** documentation templates

The fixed-point fundamentals you've learned here are the foundation. The certifiable-* ecosystem builds production infrastructure on top.

---

## Summary: The Decision Framework

### Float vs Fixed

```
Certification required?  → Fixed
No FPU?                  → Fixed  
Bit-exact needed?        → Fixed
Otherwise?               → Float is fine
```

### Format Selection

```
Normalised (±1)?         → Q1.15
Small, precise values?   → Q8.24
General purpose?         → Q16.16
Accumulator/sum?         → Q32.32
```

### The Golden Rules

1. **Match format to purpose** — Don't force everything into one Q format
2. **Widen for accumulation** — Sum in Q32.32, output in Q16.16
3. **Precision for coefficients** — Use Q8.24 for tuning parameters
4. **RNE by default** — Round-half-to-even prevents bias
5. **Always track faults** — Sticky flags catch problems early

---

## Course Complete

You've learned:

| Lesson | Key Concept |
|--------|-------------|
| 00 | Why floating-point fails (Patriot, Ariane 5) |
| 01 | Fixed-point fundamentals (Q notation, scaling) |
| 02 | Arithmetic operations (widen → compute → narrow) |
| 03 | Overflow and saturation (sticky fault flags) |
| 04 | Rounding strategies (RNE eliminates bias) |
| 05 | Conversion (format ↔ format, boundaries) |
| 06 | Practical patterns (accumulator, LUT, mixed PID) |
| 07 | When to use what (decision frameworks) |

**You are now equipped to:**
- Implement fixed-point arithmetic in strict C99
- Choose appropriate Q formats for your signals
- Build production-grade control systems
- Understand the path to formal certification

---

## Examples

See the `examples/` directory:

- [format_selector.c](examples/format_selector.c) — Interactive format recommendation tool

**Build and run:**

```bash
make        # Build all examples
make run    # Build and run all examples
make clean  # Remove built files
```

---

## Further Reading

- **FPF-MATH-001** — Mathematical closure specification (in `docs/`)
- **FPF-STRUCT-001** — Data structure specification (in `docs/`)
- **certifiable-inference** — Production fixed-point ML inference
- **DO-178C** — Software Considerations in Airborne Systems
- **IEC 62304** — Medical Device Software Lifecycle
- **ISO 26262** — Functional Safety for Road Vehicles

---

*"Fixed-point is not a limitation. It's a commitment to correctness."*

---

## Acknowledgements

This course was developed as part of the SpeyTech educational portfolio, alongside [c-from-scratch](https://github.com/SpeyTech/c-from-scratch) and [C-Sentinel](https://github.com/SpeyTech/C-Sentinel).

The methodology — "Math → Structs → Code" — ensures that every implementation is a literal transcription of proven mathematics.

Thank you for learning with us.

---

Copyright © 2026 William Murray. MIT License.

*Teaching the fundamentals. Production implementations at [certifiable-inference](https://github.com/SpeyTech/certifiable-inference).*
