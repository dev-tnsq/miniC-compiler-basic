# Complete Compiler Codebase Walkthrough

A file-by-file guide to the C++/LLVM MiniC compiler. Read this top to bottom and you will
understand what every file does, how the stages connect, and what happens when you run
`minic examples/fibonacci.c`.

## High-Level Flow

```
source text ──► Tokens ──► AST ──► validated AST ──► LLVM IR ──► optimized IR / ARM64
                 Lexer        Parser     Semantic        CodeGen     PassBuilder /
                                              Analyzer              TargetMachine
```

Each arrow is a well-defined interface:

- `Lexer::next()` → `Token` (`include/minic/Lexer.h`)
- `Parser::parseProgram()` → `Program*` (`include/minic/Parser.h`)
- `SemanticAnalyzer::analyze(Program*)` → `bool` + `Diagnostics` (`include/minic/SemanticAnalyzer.h`)
- `CodeGen::run(Program*)` → `llvm::Module*` (`include/minic/CodeGen.h`)
- `main.cpp` → optimized IR, `.s`, or `.o`

## File-by-File Breakdown

### 1. Entry Point: `src/main.cpp`

The CLI driver. It:

1. Parses flags: `--tokens`, `--ast`, `--ir`, `--optir`, `--asm`, `--obj`, `--cfg`, `-o`.
2. Reads the source file into a string.
3. Runs the selected pipeline stages in order.
4. For `--asm`/`--obj`, initializes the target, builds a `TargetMachine` for the host
   triple, sets the module's data layout, and emits via `addPassesToEmitFile`.
5. Prints a human-friendly status line (e.g. `minic: wrote assembly to 'fib.s'`).

### 2. Lexer: `include/minic/Lexer.h` + `src/Lexer.cpp`

A hand-written scanner. `Lexer` holds the source text and a read cursor; `next()` skips
whitespace and `//`/`/* */` comments, then dispatches on the next character:

- letters/`_` → read an identifier, look it up in the keyword table (`if` → `KW_IF`, …)
- digits → read a number literal (`0x` → hex, leading `0` → octal, else decimal)
- `+`, `-`, `*`, `/`, `%`, `(`, `)`, `{`, `}`, `[`, `]`, `;`, `,`, `=`, `<`, `>`, `!`, `&&`, `||`, `==`, `!=`
- anything else → a diagnostic `unexpected character '…' at line X, column Y`

Every `Token` carries `kind`, `lexeme`, `line`, `column` — locations matter all the way down
to semantic errors.

### 3. Token Table: `include/minic/Token.h` + `src/Token.cpp`

Defines `enum class TokenKind` and `tokenKindName(kind)` — the string used by `--tokens`
(e.g. `INT`, `IDENT`, `LITERAL`, `IF`, `RETURN`). The lexer and parser both include this
header; it is the contract between stage 1 and stage 2.

### 4. AST: `include/minic/AST.h` + `src/AST.cpp`

An OOP class hierarchy:

```
Node
 ├── Program            (list of declarations)
 ├── Decl
 │    ├── FunctionDecl  (return type, name, params, body)
 │    └── VarDecl       (global variable / array)
 ├── Stmt
 │    ├── CompoundStmt  ({ var_decl* stmt* })
 │    ├── ExprStmt
 │    ├── IfStmt        (cond, then, else?)
 │    ├── WhileStmt
 │    ├── ReturnStmt
 │    ├── LocalDeclStmt (local variable / array declaration)
 │    └── EmptyStmt
 └── Expr
      ├── LiteralExpr   (integer literal)
      ├── IdentExpr     (variable read)
      ├── AssignExpr    (x = …)
      ├── BinaryExpr    (arith/logical/comparison)
      ├── UnaryExpr     (-x, !x, ++x, --x)
      ├── CallExpr      (name + args)
      └── IndexExpr     (arr[i])
```

`AST.cpp` implements `print()` for the `--ast` dump and helper predicates used by codegen
(`isArrayType`, function signatures, etc.).

### 5. Parser: `include/minic/Parser.h` + `src/Parser.cpp`

Recursive descent, one method per grammar rule:

```
parseProgram()      → decl*
parseDeclaration()  → int|void IDENT ( '(' params ')' block | '[' NUM ']' ';' | '=' … | ';' )
parseStatement()    → block | if | while | return | expr ';'
parseExpression()   → precedence climbing over binary operators
parseUnary()        → '-' | '!' | '++' | '--' | primary
parsePrimary()      → literal | ident ('(' args ')')? | ident '[' expr ']' | '(' expr ')'
```

Precedence climbing gives `+`/`-` lower binding than `*`/`/`/`%`, comparisons below that,
and `&&`/`||` lowest, matching C. The parser also enforces the prefix-only `++`/`--` rule
(per the language grammar) — `x++` is a syntax error.

On error, the parser records a diagnostic with the offending token's location and bails
out with `nullptr`; `main.cpp` reports it and exits non-zero instead of crashing.

### 6. Semantic Analyzer: `include/minic/SemanticAnalyzer.h` + `src/SemanticAnalyzer.cpp`

Two passes over the AST:

**Pass A — function collection.** Iterate `Program::functions`, record each name → arity.
Duplicate function names are flagged here.

**Pass B — body walk.** Maintain a stack of scopes, each a `std::unordered_map<string, Symbol>`
where `Symbol` carries kind (param/local/global), type (`int`/`void`/array), and size.
Checks performed:

| Check | Fixture |
|-------|---------|
| variable used before declaration / undefined | `error_undefined.c` |
| wrong argument count at call site | `error_argcount.c` |
| `void` used for a variable | `error_voidvar.c` |
| duplicate identifier in a scope | `error_duplicate.c` |
| indexing a non-array (scalar) | `error_index_scalar.c` |
| call to an undeclared function | `error_call_undefined.c` |
| syntax errors (parser-level) | `error_syntax.c` |

`analyze()` appends to `Diagnostics`; `main.cpp` prints them with `file:line:col` context and
exits before codegen if any were found.

### 7. CodeGen: `include/minic/CodeGen.h` + `src/CodeGen.cpp`

`CodeGen::run(Program*)`:

1. Create `llvm::Module`, set its name and target triple.
2. For each function, declare `FunctionType` + `Function` first (so recursive calls resolve).
3. For each function body, create the entry block and an `IRBuilder`:
   - params → `alloca` + `store`
   - locals → `alloca`
   - global arrays → zero-initialized `llvm::ArrayType` globals (`[N x i32]`); local
     arrays → entry-block allocas
   - `BinaryExpr` → `add/sub/mul/sdiv/srem` (+ `&&`/`||`/`==`/… → `and/or/icmp` + `zext`)
   - `IfStmt`/`WhileStmt` → blocks `then`/`else`/`ifend`/`loop`/`done` + `br`
   - `IndexExpr` → `getelementptr` + `load`
   - `CallExpr` → `call`
   - `ReturnStmt` → `ret` (with `i32` or no operand)
4. After the last statement, append a default terminator (`ret`/`unreachable`) so every
   block is terminated — a correctness requirement of the LLVM verifier.

### 8. Diagnostics: `include/minic/Diagnostics.h`

A templated `printAll(Stream&)` that renders errors as

```
file:3:9: error: use of undeclared variable 'n'
```

and works with both `std::ostream` and LLVM `raw_fd_ostream`, so the same diagnostics are
usable by `minic` and `cfgviz`.

### 9. CFG Dump + `tools/cfgviz.cpp`

`CfgDump` walks a `llvm::Function` using the LLVM CFG iterator API and writes Graphviz DOT:

```
digraph CFG { "entry" -> "then" -> "ifend"; "entry" -> "else" -> "ifend"; }
```

`cfgviz` reads a module (`.o`, `.ll`, or `.s`), and emits `cfg.dot` for the requested
functions — handy for `dot -Tpdf cfg.dot -o cfg.pdf`.

### 10. Build System: `CMakeLists.txt`

- Locates LLVM via `find_package(LLVM REQUIRED CONFIG PATHS ${LLVM_DIR})` (LLVM 22 is
  keg-only on Homebrew, so the path is passed with `-DLLVM_DIR=`).
- Builds `minic_core` (the compiler stages), links the LLVM imported target.
- Builds `minic` and `cfgviz`, each linking `minic_core`.
- `enable_testing()` + `tests/CMakeLists.txt` registers `ctest` → `run_tests.sh`.

## Complete Flow Example: `examples/fibonacci.c`

### Input File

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

### Phase 1: Lexing

```
INT 'int' (1:1)    IDENT 'fib' (1:5)    '(' (1:8)    INT (1:9)   IDENT 'n' (1:13)
')' (1:14)         '{' (2:1)            IF (3:3)     '(' (3:6)   IDENT 'n' (3:7)
'<' (3:9)          LITERAL '2' (3:11)   ')' (3:12)   RETURN (4:6) IDENT 'n' (4:13)
';' (4:14)         RETURN (5:3)         IDENT 'fib' (5:10) …
```

### Phase 2: Parsing (AST)

```
Program
  FunctionDecl(int fib(int n))
    CompoundStmt
      IfStmt
        BinaryExpr(<) { IdentExpr(n), LiteralExpr(2) }
        then: ReturnStmt { IdentExpr(n) }
      ReturnStmt
        BinaryExpr(+)
          CallExpr(fib) { BinaryExpr(-) { IdentExpr(n), LiteralExpr(1) } }
          CallExpr(fib) { BinaryExpr(-) { IdentExpr(n), LiteralExpr(2) } }
  FunctionDecl(int main())
    CompoundStmt
      LocalDeclStmt(int k)
      ExprStmt { AssignExpr(k) = LiteralExpr(10) }
      ExprStmt { AssignExpr(k) = CallExpr(fib) { IdentExpr(k) } }
      ReturnStmt { IdentExpr(k) }
```

### Phase 3: Semantic Analysis

Pass A registers `fib/1` and `main/0`. Pass B walks the bodies: `n` and `k` resolve to
local symbols; both calls to `fib` pass exactly 1 argument; `k = fib(k)` is a valid int
assignment. Result: **0 errors**.

### Phase 4: LLVM IR Generation

```llvm
define i32 @fib(i32 %n) {
entry:
  %n1 = alloca i32, align 4
  store i32 %n, ptr %n1, align 4
  %0 = load i32, ptr %n1, align 4
  %1 = icmp slt i32 %0, 2
  %2 = zext i1 %1 to i32
  %3 = icmp ne i32 %2, 0
  br i1 %3, label %then, label %else
then:
  %4 = load i32, ptr %n1, align 4
  ret i32 %4
else:
  br label %ifend
ifend:
  %5  = load i32, ptr %n1, align 4
  %6  = sub i32 %5, 1
  %7  = call i32 @fib(i32 %6)
  %8  = load i32, ptr %n1, align 4
  %9  = sub i32 %8, 2
  %10 = call i32 @fib(i32 %9)
  %11 = add i32 %7, %10
  ret i32 %11
}
```

### Phase 5: Optimization (O2)

The `PassBuilder` O2 pipeline turns the recursion into an iterative loop and rewrites the
exit path into a `phi`-based return:

```llvm
define i32 @fib(i32 %n) local_unnamed_addr #0 {
entry:
  %0 = icmp slt i32 %n, 2
  br i1 %0, label %common.ret, label %ifend
common.ret:
  %accumulator.ret.tr = add i32 %n.tr.lcssa, %accumulator.tr.lcssa
  ret i32 %accumulator.ret.tr
ifend:
  %1  = add nsw i32 %n.tr6, -1
  %2  = tail call i32 @fib(i32 %1)
  %3  = add nsw i32 %n.tr6, -2
  %4  = add i32 %2, %accumulator.tr5
  %5  = icmp samesign ult i32 %n.tr6, 4
  br i1 %5, label %common.ret, label %ifend
}
```

### Phase 6: Code Generation (ARM64)

```asm
_fib:
	stp	x20, x19, [sp, #-32]!
	stp	x29, x30, [sp, #16]
	cmp	w0, #2
	b.ge	LBB0_2
	mov	w19, #0
	b	LBB0_4
LBB0_3:
	mov	x20, x0
	sub	w0, w0, #1
	bl	_fib
	sub	w0, w20, #2
	add	w19, w8, w19
	cmp	w20, #4
	b.hs	LBB0_3
LBB0_4:
	add	w0, w0, w19
	ldp	x29, x30, [sp, #16]
	ldp	x20, x19, [sp], #32
	ret

_main:
	mov	w0, #10
	b	_fib
```

Note `_main` gets optimized to `mov w0, #10; b _fib` — the callee's return value *is* the
program's exit status, so 55 is the exit code.

## How They All Connect

```
minic --obj -o fib.o examples/fibonacci.c
   │
   ├─ Lexer::next()            ← Token stream (57 tokens)
   ├─ Parser::parseProgram()   ← Program*
   ├─ SemanticAnalyzer::analyze()  ← 0 errors
   ├─ CodeGen::run()           ← llvm::Module
   ├─ PassBuilder O2           ← optimized module
   └─ TargetMachine            ← fib.o  (Mach-O, arm64)
clang fib.o -o fib && ./fib   → exit 55
```

## Key Takeaways

- Each component has exactly one job, and each stage consumes only the previous stage's
  output — no backtracking, no re-reading of the source.
- Diagnostics carry source locations from the lexer all the way through to semantic errors.
- The IR is always verifier-clean (every block terminated, types well-formed), which is why
  the optimizer and backend can always be run on it.
- The backend is a genuine in-process LLVM `TargetMachine`, making the compiler portable to
  any LLVM-supported target with a one-line triple change.
