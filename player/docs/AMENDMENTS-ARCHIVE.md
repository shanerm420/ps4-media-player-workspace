# Amendment archive

Full wording of amendments whose bodies no longer fit in `AGENTS.md`. The rule
reads as amended there; the original text lives here so a reader can see exactly
what moved and why.

**A4 — "the type was wrong" read from the console's log.** *Before:* A2 concluded
`u_blurRadius` is `FLOAT_VEC2` and "is set with `glUniform2f`". *After:* the driver
reports `u_blurRadius type=0x8B50 FLOAT_VEC2 size=1 **loc=49**`, and
`glUniform2f` **at that same location** is refused with the identical
`illegal to set uniform data with different types`, while `glUniform1fv` on
`u_gaussianKernel[0]` (loc=51) answers `Failed to retrieve uniform info`. So the
**location** the driver returns is not usable by its own setters, and no type
inference from the log can fix it. The rule is now: probe every set once, at link,
before any frame is timed; skip a uniform that refuses, and never spend a frame
discovering it. *Evidence:* `gpu-bloom99.log` 2026-11-24, the `SET`/`UNI` block
plus three `state=VOID err=0x0502` configurations. *Status:* measured on this console; rule R21. Superseded by A5.
