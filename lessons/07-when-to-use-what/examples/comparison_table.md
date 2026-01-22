# Fixed-Point vs Floating-Point Comparison

| Aspect | Fixed-Point | Floating-Point |
|--------|-------------|----------------|
| Determinism | ✓ Bit-identical across platforms | ✗ Platform-dependent |
| Range | Limited by format choice | Very wide (~10⁻³⁸ to 10³⁸) |
| Precision | Uniform across range | Varies with magnitude |
| Overflow | Explicit, detectable | Silent (infinity, NaN) |
| Hardware | Any integer ALU | Requires FPU |
| Certification | Easier to prove bounds | Harder to analyse |
| Performance | Often faster (no FPU) | Fast with FPU |
| Complexity | Must manage scale | Automatic |

## When to Use Fixed-Point

- Safety-critical systems (aerospace, medical, automotive)
- Embedded systems without FPU
- Deterministic computation requirements
- Cross-platform reproducibility needed
- Long-running accumulations

## When Floating-Point Is Fine

- Prototyping and research
- Single-platform applications
- Short computations
- When "close enough" is acceptable
- Graphics, games, simulations
