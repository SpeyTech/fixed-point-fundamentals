<p align="center">
  <img src="docs/assets/fpf-logo.svg" alt="Fixed-Point Fundamentals" width="400">
</p>

<h1 align="center">Fixed-Point Fundamentals</h1>

<p align="center">
  <strong>Learn fixed-point arithmetic from first principles.</strong><br>
  When floating-point isn't an option, you need to know this.
</p>

<p align="center">
  <a href="https://opensource.org/licenses/MIT"><img src="https://img.shields.io/badge/License-MIT-yellow.svg" alt="License: MIT"></a>
  <a href="https://www.iso.org/standard/29237.html"><img src="https://img.shields.io/badge/Standard-C99-blue.svg" alt="Standard: C99"></a>
  <img src="https://img.shields.io/badge/Lessons-8-orange.svg" alt="Lessons: 8">
</p>

---

## Why Fixed-Point?

Floating-point arithmetic is convenient but problematic:

- **Non-deterministic** — results vary across platforms (x87 vs SSE vs ARM)
- **Accumulation drift** — small errors compound over time
- **Certification challenges** — hard to prove bounds for safety-critical systems

Fixed-point gives you:

- **Bit-identical results** — same answer on every platform, every time
- **Bounded errors** — you know exactly how wrong you can be
- **No special hardware** — just integers, which every CPU handles identically

<p align="center">
  <img src="docs/assets/fpf-methodology.svg" alt="Math → Structs → Code" width="500">
</p>

**Core Principle:** *Prove first, code second.*

---

## Course Structure

| Lesson | Topic | What You'll Learn |
|:------:|:------|:------------------|
| **[00](lessons/00-why-not-floating-point/)** | Why Not Float? | Real failures, why IEEE 754 surprises you |
| **[01](lessons/01-fixed-point-fundamentals/)** | The Model | Q notation, representation, range vs precision |
| **[02](lessons/02-arithmetic-operations/)** | Arithmetic | Add, subtract, multiply, divide — done right |
| **[03](lessons/03-overflow-and-saturation/)** | Safety | Handling the edges without undefined behaviour |
| **[04](lessons/04-rounding-strategies/)** | Rounding | Truncation, round-half-up, round-to-nearest-even |
| **[05](lessons/05-conversion/)** | Conversion | Moving between representations safely |
| **[06](lessons/06-practical-patterns/)** | Patterns | PID controllers, filters, accumulators |
| **[07](lessons/07-when-to-use-what/)** | Strategy | Decision framework for real projects |

Each lesson includes working C99 code you can compile and run.

---

## Quick Start

```bash
git clone https://github.com/SpeyTech/fixed-point-fundamentals.git
cd fixed-point-fundamentals
make
```

Each lesson is self-contained. Start with lesson 00, or jump to what you need.

**Prerequisites:** C programming, basic arithmetic, a C compiler. No external dependencies.

---

## Who Is This For?

- **Embedded engineers** moving from floating-point to fixed-point
- **ML deployment engineers** targeting hardware without FPUs
- **Safety-critical developers** needing deterministic arithmetic
- **Anyone** who's been bitten by floating-point "surprises"

---

## Reference Materials

- **[Q Format Reference](reference/q_formats.md)** — common formats and their properties
- **[Common Pitfalls](reference/common_pitfalls.md)** — mistakes to avoid
- **[Further Reading](reference/further_reading.md)** — where to go next

---

## The Certification Bridge

<p align="center">
  <img src="docs/assets/fpf-bridge.svg" alt="From Teaching to Production" width="600">
</p>

This course teaches **concepts** with standalone, copy-paste-friendly code.

For **production safety-critical systems**, [certifiable-inference](https://github.com/SpeyTech/certifiable-inference) provides bit-identical inference across platforms, Merkle audit trails, and DO-178C / IEC 62304 / ISO 26262 alignment.

*Learn the fundamentals here. Build certified systems there.*

---

## Related Reading

Articles exploring these concepts in depth:

- [Fixed-Point Neural Networks: The Math Behind Q16.16](https://speytech.com/insights/fixed-point-neural-networks/) — how integer arithmetic enables deterministic AI
- [Round-to-Nearest-Even: The Rounding Mode That Makes Determinism Possible](https://speytech.com/insights/round-to-nearest-even/) — why banker's rounding matters
- [Why Floating Point Is Dangerous](https://speytech.com/ai-architecture/floating-point-danger/) — when 'mostly reproducible' isn't good enough
- [Bit-Perfect Reproducibility: Why It Matters and How to Prove It](https://speytech.com/insights/bit-perfect-reproducibility/) — what deterministic execution actually means

---

## Related Projects

- **[c-from-scratch](https://github.com/SpeyTech/c-from-scratch)** — Safety-critical C from first principles
- **[certifiable-inference](https://github.com/SpeyTech/certifiable-inference)** — Production fixed-point ML inference
- **[C-Sentinel](https://github.com/SpeyTech/C-Sentinel)** — Semantic security monitoring

---

## License

**MIT** — use it however you like.

---

<p align="center">
  <em>"Fixed-point is not a limitation. It's a commitment to correctness."</em>
</p>

<p align="center">
  William Murray — <a href="https://speytech.com">SpeyTech</a><br>
  Building deterministic systems in the Scottish Highlands.
</p>

<p align="center">
  <em>If even one person finds this useful, it was worth writing.</em>
</p>
