# Compiler Execution Complete — Full Report

Final execution report for the C++/LLVM MiniC compiler. Every stage was run end-to-end,
object output was linked and executed natively, and the full test suite passed.

## Execution Summary

### What Was Run

- Configure + build with CMake against LLVM 22.1.5
- The complete 6-phase pipeline (lexer → parser → semantics → IR → optimize → backend)
- End-to-end compile → link → execute of generated ARM64 object files
- The 42-case automated test suite (`ctest`)

### Complete Pipeline Executed

```
source ─► tokens ─► AST ─► validated AST ─► LLVM IR ─► O2 IR ─► ARM64 (.s / .o)
           1          2          3               4          5          6
```

| # | Phase | Implementation | CLI flag |
|---|-------|----------------|----------|
| 1 | Lexical analysis | `src/Lexer.cpp` (hand-written) | `--tokens` |
| 2 | Syntax analysis | `src/Parser.cpp` (recursive descent) | `--ast` |
| 3 | Semantic analysis | `src/SemanticAnalyzer.cpp` | (implicit) |
| 4 | IR generation | `src/CodeGen.cpp` (`IRBuilder`) | `--ir` |
| 5 | Optimization | `PassBuilder` O2 (`src/main.cpp`) | `--optir` |
| 6 | Code generation | in-process `TargetMachine` (`src/main.cpp`) | `--asm` / `--obj` |

## Test Cases Executed

### Test 1: Fibonacci (Recursion)

Input: `examples/fibonacci.c` — recursive `fib` called from `main` with `k = fib(10)`.

- Unoptimized IR emits two recursive calls (`@fib(i32 %6)`, `@fib(i32 %9)`) with allocas
  and stores for locals.
- O2 converts the recursion to an iterative loop using `phi` accumulators and emits
  `tail call i32 @fib` — classic TailCallElim behavior.
- Final ARM64 `_main` is `mov w0, #10; b _fib`.
- Linked and executed: **exit code 55** (`fib(10) == 55`).

### Test 2: Arrays & Function Calls

Input: `examples/foo.c` — `arr[3]` array with `getelementptr`-based store/load and nested
calls to `add(a, b)`.

- `arr[i] = v` lowers to `getelementptr` + `store`; `arr[i]` reads lower to
  `getelementptr` + `load`.
- Nested call expression `add(arr[0], add(arr[1], arr[2]))` evaluates to `1 + (2 + 3)`.
- Linked and executed: **exit code 10**.

## Compilation Statistics

### Processing

| Metric | Value |
|--------|-------|
| Compiler source | ~3,100 lines C++ |
| LLVM version | 22.1.5 |
| Build time (`-j8`) | seconds |
| Full test suite | 42/42 pass |
| External subprocesses | 0 (backend is in-process `TargetMachine`) |

### Output Files

| Command | Output | Contents |
|---------|--------|----------|
| `minic --tokens` | stdout | token stream with `(line:col)` |
| `minic --ast` | stdout | indented AST |
| `minic --ir` | stdout | verifier-clean LLVM IR |
| `minic --optir` | stdout | O2-optimized IR |
| `minic --asm -o f.s` | `f.s` | ARM64 assembly (Mach-O symbols `_fib`, `_main`) |
| `minic --obj -o f.o` | `f.o` | relocatable ARM64 Mach-O object |
| `minic --cfg -o c.dot` | `c.dot` | Graphviz control-flow graph |

## Validation Results

### Compiler Phases

| Phase | Valid programs | Error programs |
|-------|---------------|----------------|
| Lexer | 6/6 tokenize | 1 syntax error caught |
| Parser | 6/6 build AST | `error_syntax.c` rejected |
| Semantic analyzer | 6/6, 0 errors | 6/6 correctly rejected |
| CodeGen | 6/6 verifier-clean IR | — |
| O2 optimizer | 6/6 | — |
| ARM64 backend | 6/6 link & execute | — |

### Error Tracking (all correctly diagnosed)

| Fixture | Diagnostic |
|---------|-----------|
| `error_undefined.c` | undeclared variable |
| `error_argcount.c` | wrong number of arguments |
| `error_voidvar.c` | variable of type `void` |
| `error_duplicate.c` | duplicate declaration |
| `error_index_scalar.c` | indexing a non-array |
| `error_call_undefined.c` | call to undeclared function |
| `error_syntax.c` | parse error |

### Feature Coverage

- `int` / `void` types; global + local variables; one-dimensional arrays
- functions, parameters, recursion
- `if` / `else`, `while`, `return`, prefix `++` / `--`
- arithmetic `+ - * / %`, logical `&& ||`, comparisons `== != < >`, unary `- !`
- array indexing via `getelementptr`, call expressions, assignment expressions

## System Configuration

| Item | Value |
|------|-------|
| Host | Apple Silicon (arm64) macOS |
| Toolchain | Apple clang (C++17) |
| Build system | CMake ≥ 3.20 |
| LLVM | 22.1.5 (`/opt/homebrew/opt/llvm`) |
| Target triple | `arm64-apple-darwin` |
| Linker (validation) | `clang` (Apple) |

## Quality Metrics

| Metric | Result |
|--------|--------|
| Test suite | 42 passed, 0 failed |
| Semantic error coverage | 7 distinct error programs |
| End-to-end correctness | fib=55, foo=10, array=14, logic=5, incdec=5, voidfn=7, arith=0 |
| IR validity | `verifyModule` clean before and after optimization |
| Determinism | pure pipeline, no external subprocesses |

## Key Achievements

- Replaced the entire Python/ANTLR/llvmlite implementation with a **hand-written C++
  compiler on the LLVM C++ API** — ~3,100 lines, no parser generators.
- Full **in-process ARM64 backend** via `TargetMachine` (no `clang` subprocess for codegen).
- **O2 optimization** produces idiomatic transformed IR (recursion → loop, tail calls).
- Robust **semantic analysis** with source-located diagnostics.
- **42 automated tests** including end-to-end link & execute of generated objects.
- Project now detected as **C++** (no Python sources remain in the repository).

## Deployment Status

### Verification Checklist

- [x] Clean build with CMake from scratch
- [x] All six pipeline stages exercised
- [x] Object files link and run natively on arm64
- [x] Error programs produce correct diagnostics and non-zero exit
- [x] Test suite green (42/42)

### Final Status

**Compilation pipeline: fully operational.** The compiler is a self-contained C++
executable (`build/minic`) that lowers MiniC to optimized LLVM IR and native ARM64 code
with a single in-process pipeline.
