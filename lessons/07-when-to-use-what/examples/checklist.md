# Should I Use Fixed-Point? Checklist

Answer these questions for your project:

## Requirements

- [ ] Must results be bit-identical across platforms?
- [ ] Is this safety-critical (lives at stake)?
- [ ] Do you need to prove error bounds?
- [ ] Will the system run for extended periods?
- [ ] Is certification required (DO-178C, IEC 62304, ISO 26262)?

## Constraints

- [ ] Is there no FPU available?
- [ ] Is memory extremely limited?
- [ ] Is power consumption critical?

## Scoring

- **3+ checks in Requirements**: Strong case for fixed-point
- **Any check in Constraints**: Consider fixed-point
- **0-1 checks total**: Floating-point probably fine

## Next Steps

If fixed-point is right for your project:

1. Determine your range requirements
2. Determine your precision requirements  
3. Choose a Q format (see [q_formats.md](../../../reference/q_formats.md))
4. Implement using patterns from this course
5. For production ML, see [certifiable-inference](https://github.com/SpeyTech/certifiable-inference)
