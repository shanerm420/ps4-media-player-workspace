# FEX as a theory — what it is, what transfers, what does not

Owner-proposed 2026-11-30: *"look into it to figure out what it is in the
technology behind it ... I think it might help us as a Hybrid Theory."*
This note is research. Nothing here is measured on a console, and nothing was
built.

## 1. What FEX is

**FEX-Emu** (MIT, SonicAdvance1 and skmp) runs x86 and x86-64 Linux programs on
ARM64 Linux. It is not an interpreter and not a whole-machine emulator: it is a
**userspace binary recompiler**. Guest machine code is decoded ahead of
execution, lifted into an intermediate representation, and emitted as ARM64 that
runs directly on the host CPU. qemu-user, box64 and Rosetta 2 are the neighbours
in that category.

The pipeline, from the project's own sources:

- **Frontend** (`FEXCore/Source/Interface/Core/Frontend`, x86 tables): decodes
  x86-64 into an **SSA IR** — `FEXCore/docs/IR.md`. Values are explicitly sized;
  scalar and vector ops are separate; guest CPU state and guest memory are
  separate op families (`LoadContext`/`StoreContext` vs `LoadMem`/`StoreMem`);
  `CPUID` and `syscall` are first-class ops, so constant propagation can fold
  them into a direct call.
- **Backend** (`.../Core/JIT`, `.../Core/Dispatcher`): an ARM64 emitter with a
  register allocator and block linking, plus an interpreter backend and an
  x86-64 backend (used to test one against the other). The dispatcher is the
  canonical loop: *look the guest address up in the block cache; if it is
  missing, compile it; jump to it.* Compiled code is emitted into a temporary
  buffer and relocated into the real code buffer to keep lock contention down.
- **Block cache**: L1/L2/L3 lookup, plus an experimental **disk code cache** that
  stores compiled blocks and relocations, so a second run starts warm instead of
  recompiling — the answer to "stutter on first play".
- **Self-modifying code**: with full SMC checks FEX stores the original guest
  bytes and validates them (CRC32) before a cached block is allowed to run, and
  invalidates the block when they change. Correctness bought with a per-block
  check, not with never caching.
- **Memory model**: emulating x86's strong ordering on ARM's weak model is named
  by the project as its single biggest cost. `TSOEnabled=0` trades that
  correctness for speed per application; one independent RK3588 measurement put
  the gain at ~7%, concentrated in memory-ordering-bound work.
- **Thunking** (`ThunkLibs/README.md`): a guest library and a host library are
  paired. A dedicated opcode (`0xF 0x3F`, `OP_THUNK`) carries a
  `library:function` string; arguments are marshalled from the guest ABI to the
  host ABI; `Context::HandleCallback` brings control back for callbacks; a
  special `fex:loadlib` thunk `dlopen`s the host library. This is how FEX
  "forwards OpenGL and Vulkan to the host's own drivers" instead of emulating a
  GPU.
- **Hybrid processes, in FEX's own sense** (wiki `Development:ARM64EC`): on
  Windows, `WOW64` runs an x86 process with FEX as the CPU engine and native
  ARM64 copies of everything else; **ARM64EC** goes further with an ARM64 ABI
  that recompiled x86-64 code can call directly, so native and translated code
  coexist in one process and only the boundary functions are thunked. ARM64X
  merges both variants into one binary through linker relocations.

## 2. How fast it is

Reported, not measured here: the project itself says slowdown depends entirely
on the code being run, commonly **10-30%** in benchmark-shaped work and far worse
in memory-ordering-heavy code; independent runs put tuned FEX at roughly
**71-98% of native** depending on the test; Wube measured native ARM64 Factorio
about **11%** ahead of x86-under-FEX; a CrossOver ARM64 test had Dota 2 via FEX
at or above the native Mac build with better 1% lows. The direction of all of
it: near-native when the work is compute and the crossings are few, poor when
the translated code fights the host's memory model.

## 3. The theory, in three rules

1. **Translate once, keep the result, link the pieces.** The expensive
   transformation is paid once and the product is reused; the cache is what
   turns "works" into "smooth".
2. **Never translate what can run natively — cross at the narrowest interface.**
   The GPU is not emulated; one thunk per call crosses into the host's own
   driver. The interface is small, explicit and counted.
3. **Trade fidelity per target, not globally.** Accuracy is a knob with a
   measured price, set per application, not a virtue imposed on everything.

## 4. What that maps onto here

- **Rule 1 is already our best move, and it is measurable.** TESSERACT went
  **240 -> 38 ms** by rasterizing 32 edges once into an additive layer, blurring
  once, and sampling twice per pixel, instead of 64 `expf` per pixel per frame.
  `lut_build()`, the baked background, and the hashed still-frame cache are the
  same idea. The remaining per-frame recomputation is where the next win is.
- **Rule 2 is the GPU question, restated honestly.** Our renderer is a software
  rasterizer painting a whole frame per frame; the "native library" on this
  machine is Piglet/GNM. A hybrid would not be a second renderer — it would be
  one narrow crossing: our canvas uploaded once, a bloom/composite pass done by
  the hardware, the result presented. Two of our own facts bound it: retail has
  **no GLSL compiler**, so a shader must be compiled off-console and shipped —
  which is precisely FEX's disk code cache, applied to shaders; and the measured
  floor is `flush`/present at **21.6-24.5 ms**, so a pass that only shortens
  `paint` cannot by itself buy 30 fps.
- **Rule 3 is already in `config.ini`.** Per-look quality keys are the same
  shape as `TSOEnabled`: the expensive fidelity is optional and its price is
  quoted.

## 5. What does not transfer

- **The emulator itself.** This console is x86-64: there is no instruction set
  to translate, and FEX translates *towards* ARM64. Porting it would be
  translating in the wrong direction on the wrong machine.
- **A JIT of our own.** It needs a code generator on the console and
  writable-executable memory; neither is established here, and a self-modifying
  renderer would make the package's behaviour unauditable.
- **The idea that the theory is a solution.** FEX's biggest published gains came
  from months of removing per-instruction overhead, measured every step — the
  method, not a trick. Any hybrid here has to be argued with a frame-time
  difference at 1920x1080 on this console, not with the analogy.

## 6. Status

- **Read:** project site, `FEXCore/docs/IR.md`, `Core.cpp`, `Dispatcher.cpp`,
  `ThunkLibs/README.md`, wiki `Development:ARM64EC`, plus independent
  performance write-ups (box86.org 2022 comparison, RK3588 benchmarks, Wube's
  Factorio figures, CrossOver Dota 2 test).
- **Not verified:** any claim about how a hybrid pass performs on this console.
  No console is reachable from here, and no GPU experiment has been run.
- **Owner decision registered** in `docs/DECISIONS.md` (M5) as
  *owner-proposed, under review, untested*.
