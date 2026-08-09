# Visual Architecture & Quick Reference

A quick-reference guide to the C++/LLVM MiniC compiler — how the pieces fit together,
what each file is responsible for, and the vocabulary you need to talk about it.

## Architecture Diagram

```
                        MiniC source (.c)
                              │
                              ▼
                  ┌─────────────────────────┐
                  │  Lexer  (hand-written)  │   src/Lexer.cpp
                  │  characters → tokens    │
                  └────────────┬────────────┘
                               │  Token stream
                               ▼
                  ┌──────────────────────────────┐
                  │  Parser  (recursive descent) │   src/Parser.cpp
                  │  tokens → AST                │
                  └────────────┬─────────────────┘
                               │  Abstract Syntax Tree
                               ▼
                  ┌───────────────────────────────────────┐
                  │  SemanticAnalyzer                     │   src/SemanticAnalyzer.cpp
                  │  symbol tables, scope, type / void /  │
                  │  array / arg-count checks             │
                  └────────────┬──────────────────────────┘
                               │  validated AST
                               ▼
                  ┌──────────────────────────────┐
                  │  CodeGen  (IRBuilder)        │   src/CodeGen.cpp
                  │  AST → LLVM IR module        │
                  └────────────┬─────────────────┘
                               │
                 ┌─────────────┴─────────────┐
                 ▼                           ▼
      ┌─────────────────────────┐   ┌──────────────────────────┐
      │  O2 optimization        │   │  TargetMachine           │   src/main.cpp
      │  PassBuilder pipeline   │   │  ARM64 .s / .o emission  │
      └─────────────────────────┘   └──────────────────────────┘
                 └─────────────┬─────────────┘
                               ▼
              optimized LLVM IR / native ARM64 output
```

Data flows in one direction: **source → tokens → AST → validated AST → LLVM IR → target code**.
There is no backtracking between stages; each stage consumes the previous stage's output.

## File Structure & Responsibilities

| File | Stage | Responsibility |
|------|-------|----------------|
| `include/minic/Token.h` + `src/Token.cpp` | 1 | Token kinds, names, `tokenKindName()` |
| `include/minic/Lexer.h` + `src/Lexer.cpp` | 1 | Hand-written scanner |
| `include/minic/Parser.h` + `src/Parser.cpp` | 2 | Recursive-descent parser |
| `include/minic/AST.h` + `src/AST.cpp` | 2–3 | AST node hierarchy + dump |
| `include/minic/SemanticAnalyzer.h` + `src/SemanticAnalyzer.cpp` | 3 | Symbol tables & checks |
| `include/minic/CodeGen.h` + `src/CodeGen.cpp` | 4 | LLVM IR lowering |
| `include/minic/CfgDump.h` + `src/CfgDump.cpp` | 4–5 | CFG → Graphviz DOT |
| `include/minic/Diagnostics.h` | all | Source-located error reporting |
| `src/main.cpp` | 5 | CLI, optimizer, ARM64 backend |
| `tools/cfgviz.cpp` | 5 | Standalone CFG visualizer |
| `CMakeLists.txt` | — | Build: `minic_core` lib + `minic`/`cfgviz` exes |
| `tests/run_tests.sh` | — | 42-case test driver |
| `tests/fixtures/*.c` | — | 6 valid + 7 error programs |

## Compilation Phase Overview

### Phase 1: Lexical Analysis — `src/Lexer.cpp`
Reads the source character by character and groups characters into **tokens**: keywords
(`int`, `void`, `if`, `else`, `while`, `return`), identifiers, integer literals
(decimal/octal/hex), and operators/punctuation. Each token carries its kind, lexeme,
and a `(line, column)` location used for diagnostics.

### Phase 2: Syntax Analysis — `src/Parser.cpp`
A hand-written recursive-descent parser. Expressions use precedence climbing so
`a + b * c` binds correctly. It produces the **AST** — a tree of typed C++ nodes, each
holding its source location.

### Phase 3: Semantic Analysis — `src/SemanticAnalyzer.cpp`
Two passes over the AST:
1. Collect every function and its arity into a global symbol table.
2. Walk statements/expressions, maintaining per-scope local symbol tables, checking that
   every identifier is defined, every call matches its arity, `void` is not used for
   variables, array indexing is applied only to arrays, and no duplicate definitions exist.

### Phase 4: Intermediate Code Generation — `src/CodeGen.cpp`
Walks the validated AST with an `IRBuilder`, lowering each construct to LLVM IR:
allocas for locals, `icmp`/`zext`/`br` for conditions, `getelementptr` for array access,
`call` for function calls. Every function ends with at least a `ret` (dead blocks are
handled), so the IR is always well-formed.

### Phase 5: Optimization — `src/main.cpp`
Runs the LLVM **O2** pass pipeline (`PassBuilder`) over the module via the new pass manager.

### Phase 6: Code Generation (backend) — `src/main.cpp`
Configures an in-process `TargetMachine` for the host triple (ARM64), sets the module
data layout, and emits either assembly or a relocatable Mach-O object file with a
`legacy::PassManager`. The result links directly with `clang` and runs as a native binary.

## Quick Reference: What Each File Does

### `src/Lexer.cpp`
`Lexer::next()` — the scanner. Skips whitespace/comments, maps keywords by string lookup,
handles number prefixes (`0x`, leading `0` for octal), and raises a diagnostic with a
`(line, col)` location on unknown characters.

### `src/Parser.cpp`
`parseProgram()` → `parseDeclaration()` → `parseStatement()` → `parseExpression()`
(precedence climbing). Every parse error is reported with a token location and returns
`nullptr`, so `main.cpp` can exit with a diagnostic instead of crashing.

### `src/SemanticAnalyzer.cpp`
The core check: `analyze()` runs the two passes above and appends errors to a
`Diagnostics` collection. `main.cpp` stops before codegen if any are present.

### `src/CodeGen.cpp`
`CodeGen::run()` builds the `llvm::Module`, declares all functions first, then lowers each
function body with a fresh `IRBuilder`. Return types, parameter types, and array GEPs are
all taken from the symbol-table-validated AST, so the IR never contains invalid types.

### `src/main.cpp`
Parses CLI flags, runs the selected stages, and drives the optimizer + `TargetMachine`.
It is also where the raw output streams are managed — the backend stream is flushed by its
destructor rather than an explicit `close()`.

### `tools/cfgviz.cpp`
Reads an `.o`/`.ll` file, walks each function with `llvm::DominatorTree`-based block
iterators (via the LLVM CFG API), and writes a Graphviz DOT file with one node per basic
block and edges for terminators.

## Key Concepts

### Token
A `(kind, lexeme, line, column)` triple. The lexer's whole job is to turn text into
tokens; nothing after the lexer ever looks at raw characters again.

### Abstract Syntax Tree (AST)
A C++ class hierarchy (`Expr`, `Stmt`, `Decl`, …) representing the *meaning* of the
program, not its text. `Stmt` subclasses include `CompoundStmt`, `IfStmt`, `WhileStmt`,
`ReturnStmt`; `Expr` subclasses include `BinaryExpr`, `UnaryExpr`, `CallExpr`,
`IdentExpr`, `LiteralExpr`, `AssignExpr`, `IndexExpr`.

### Symbol Table
Maps identifier names to information (kind: function/local/param/array; type). The
semantic analyzer maintains one global function table and a stack of scoped local tables.

### LLVM IR
A typed, SSA intermediate representation. Sample lowering of `n < 2`:

```llvm
%0 = load i32, ptr %n1, align 4
%1 = icmp slt i32 %0, 2
%2 = zext i1 %1 to i32
%3 = icmp ne i32 %2, 0
br i1 %3, label %then, label %else
```

### Assembly
The final human-readable form, emitted by the LLVM backend with Mach-O symbol mangling
(`_fib`, `_main`) so it links on macOS:

```asm
_fib:
	stp	x20, x19, [sp, #-32]!
	cmp	w0, #2
	b.ge	LBB0_2
	...
_main:
	mov	w0, #10
	b	_fib
```

## Interview Cheat Sheet

**Why not ANTLR/parser generators?** A hand-written lexer and recursive-descent parser are
deterministic, easier to debug, have predictable performance, and produce precise error
messages with source locations — and they show a deeper understanding of compilation.

**Why LLVM C++ API instead of clang subprocess?** The whole pipeline stays in one process:
parse → analyze → IR → optimize → emit, all through the LLVM libraries. No fragile
string-based handoff to `clang -emit-llvm`.

**How is ARM64 assembly produced?** `TargetRegistry::lookupTarget` + `TargetMachine` for the
host triple; the module's data layout is set from the target; a `legacy::PassManager` runs
`addPassesToEmitFile` into a `raw_fd_ostream`.

**How is the IR optimized?** The new pass manager: `PassBuilder` with the `O2` level,
creating a module + function analysis managers and running `buildPerModuleDefaultPipeline`.

**How do arrays work?** Arrays are `[N x i32]` types — zero-initialized globals for
global arrays, entry-block allocas for locals — and indexing lowers to `getelementptr` +
`load`/`store`.

**How is `void` handled?** `void` is only legal for functions and `void` params; declaring
a `void` variable is a semantic error. Void functions may omit `return`.

## Execution Flow Summary

```
$ minic --optir examples/fibonacci.c
lexer      → 28 tokens (INT, IDENT 'fib', …, RETURN, IDENT 'fib', …)
parser     → Program(FunctionDecl(fib), FunctionDecl(main))
semantics  → 2 functions, 1 param, 0 errors
codegen    → define i32 @fib(i32 %n) { … }, define i32 @main() { … }
optimize   → O2 folds the recursion into a loop; `@fib(i32 10)` tail-called from main
backend    → .s / .o for arm64-apple-darwin
run        → clang link, exit code 55 (fib(10))
```

## Everything You Need to Know

- One-directional, five-stage pipeline in a single C++ binary.
- Every stage is independently invocable from the CLI (`--tokens/--ast/--ir/--optir/--asm/--obj/--cfg`).
- Errors are semantic and source-located; invalid programs never reach codegen.
- Backend is a real LLVM `TargetMachine`, not a subprocess.
- 42 automated tests including end-to-end link + execute.
