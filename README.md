# MiniC Compiler — C++ / LLVM

A self-contained compiler for MiniC, a small C-like language, written in C++ on top of the
[LLVM](https://llvm.org) C++ API (LLVM 22). The compiler is a classic five-stage pipeline —
hand-written lexer, recursive-descent parser, AST, semantic analysis, and LLVM IR code
generation — and can lower MiniC source all the way to ARM64 assembly or an object file
using an in-process LLVM `TargetMachine`.

## Highlights

- Hand-written **lexer** and **recursive-descent parser** (no parser generators).
- Polymorphic **AST** with a separate semantic-analysis pass (symbol tables, type/void/array checks).
- **LLVM IR** code generation via `IRBuilder`, with an **O2** optimization pass pipeline.
- **ARM64 backend** emitted in-process through `TargetMachine` (no external `clang` subprocess needed).
- **CFG visualizer** (`cfgviz`) that dumps Graphviz DOT for any function.
- **42/42 automated tests** covering every pipeline stage, including end-to-end linking and running of generated object files.

## Build Status

All stages verified end-to-end on Apple Silicon (arm64-apple-darwin):

- Lexing, parsing, AST, semantic analysis
- LLVM IR emission and O2 optimization
- ARM64 assembly and object-file emission
- Object files link with `clang` and execute correctly (`fib(10) == 55`, `foo() == 10`, …)

## Requirements

- CMake ≥ 3.20
- A C++17 compiler (Apple clang or GCC)
- LLVM 22 development libraries (Homebrew: `brew install llvm`)

## Building

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_DIR=/opt/homebrew/opt/llvm/lib/cmake/llvm
cmake --build build -j8
```

This produces two binaries:

- `build/minic` — the compiler driver
- `build/cfgviz` — the control-flow-graph visualizer

## Usage

```
Usage: minic [options] <input.c>

  --tokens   print the token stream
  --ast      print the AST dump
  --ir       print LLVM IR to stdout (default)
  --optir    print LLVM IR after the O2 optimization pipeline
  --asm      emit ARM64 assembly
  --obj      emit an ARM64 object file
  --cfg      emit a Graphviz DOT control-flow graph
  -o <file>  output file for --asm / --obj / --cfg
  --help     show this help
```

### Compile and run

```bash
./build/minic --asm -o out.s examples/fibonacci.c   # ARM64 assembly
./build/minic --obj -o out.o examples/fibonacci.c   # ARM64 object file
clang out.o -o out && ./out; echo $?                # link & run → 55
```

### Inspect a pipeline stage

```bash
./build/minic --tokens tests/fixtures/fib.c     # token stream
./build/minic --ast    tests/fixtures/fib.c     # AST dump
./build/minic --ir     tests/fixtures/fib.c     # LLVM IR
./build/minic --optir  tests/fixtures/fib.c     # LLVM IR after O2
./build/minic --cfg -o cfg.dot tests/fixtures/fib.c
dot -Tpdf cfg.dot -o cfg.pdf                    # visualize the CFG
```

## Language

MiniC is a C subset supporting `int`/`void`, global and local variables, one-dimensional
arrays, functions (including recursion), `if`/`else`, `while`, `return`, prefix `++`/`--`,
and the operators `+ - * / % && || == != < >` with unary `-` and `!`.

Example — recursive Fibonacci (`examples/fibonacci.c`):

```c
int fib(int n) {
  if (n < 2) return n;
  return fib(n-1) + fib(n-2);
}

int main() {
  int k = 10;
  int result;
  k = fib(k);
  return k;
}
```

## Architecture

```
MiniC source (.c)
    │
    ▼
┌────────────┐  Token stream   ┌──────────────────┐  AST   ┌───────────────┐
│  Lexer     ├─────────────────►│  Parser          ├───────►│  AST (nodes)  │
│  (hand-wr.)│                  │  (rec. descent)  │        └──────┬────────┘
└────────────┘                  └──────────────────┘               │
                                                     ┌─────────────▼─────────────┐
                                                     │  SemanticAnalyzer         │
                                                     │  (symbol tables, checks)  │
                                                     └─────────────┬─────────────┘
                                                                   │  validated AST
                                                                   ▼
                                                     ┌──────────────────────────┐
                                                     │  CodeGen (IRBuilder)     │
                                                     │  LLVM IR module          │
                                                     └────────────┬─────────────┘
                                                                  │
                                             ┌────────────────────┴─────────────────────┐
                                             ▼                                          ▼
                               ┌─────────────────────────┐              ┌──────────────────────────┐
                               │  O2 PassBuilder         │              │  TargetMachine            │
                               │  (optimized IR)         │              │  (ARM64 asm / object)     │
                               └─────────────────────────┘              └──────────────────────────┘
```

## Project Structure

```
MiniC-With-LLVM/
  CMakeLists.txt            # Build: minic_core lib + minic/cfgviz executables
  include/minic/
    Token.h                 # Token kinds, tokenKindName
    Lexer.h                 # Hand-written lexical analyzer
    Parser.h                # Recursive-descent parser interface
    AST.h                   # AST node hierarchy
    SemanticAnalyzer.h      # Symbol tables and semantic checks
    CodeGen.h               # LLVM IR lowering
    CfgDump.h               # CFG → Graphviz DOT
    Diagnostics.h           # Source diagnostics
  src/
    Token.cpp               # Token table
    Lexer.cpp               # Scanner
    Parser.cpp              # Precedence-climbing expression parser
    AST.cpp                 # Node printing + type helpers
    SemanticAnalyzer.cpp    # Two-pass symbol resolution
    CodeGen.cpp             # IRBuilder-based lowering
    CfgDump.cpp             # Per-function CFG dump
    main.cpp                # CLI driver, IR emission, backend
  tools/
    cfgviz.cpp              # CFG visualizer tool
  tests/
    run_tests.sh            # 42-stage test driver
    fixtures/               # 6 valid + 7 error programs
  examples/
    fibonacci.c             # Recursion example
    foo.c                   # Arrays + function calls example
```

## Testing

```bash
ctest --test-dir build --output-on-failure
# or, directly:
bash tests/run_tests.sh ./build/minic ./build/cfgviz tests/fixtures examples
```

The suite exercises every stage — token patterns, AST structure, semantic diagnostics,
LLVM IR shape, O2 optimization results, ARM64 assembly content, CFG output, and
end-to-end execution of linked object files (with expected exit codes).

## Notes

- The AST carries source locations, so semantic and codegen errors point at the offending token.
- Arrays are `[N x i32]` types — zero-initialized globals for global arrays, entry-block
  allocas for locals — and access lowers to `getelementptr` + `load`/`store`.
- The backend targets the host CPU by default (`llvm::sys::getDefaultTargetTriple()`) and emits
  relocatable, PIC-compatible object files with proper Mach-O symbol mangling (`_fib`, `_main`).
