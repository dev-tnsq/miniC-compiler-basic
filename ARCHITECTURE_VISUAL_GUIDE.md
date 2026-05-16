# 🎨 VISUAL ARCHITECTURE & QUICK REFERENCE

## 📊 ARCHITECTURE DIAGRAM

```
┌─────────────────────────────────────────────────────────────────┐
│                      YOUR C SOURCE CODE                          │
│                      examples/fibonacci.c                        │
│                                                                   │
│  int fib(int n) { if (n < 2) return n; ... }                   │
└──────────────────────────┬──────────────────────────────────────┘
                           │ (raw characters)
                           ▼
┌──────────────────────────────────────────────────────────────────┐
│  1️⃣ LEXER (compiler/lexer.py)                                     │
│  ────────────────────────────────                                 │
│  • Scans character by character                                  │
│  • Recognizes patterns (keywords, numbers, operators)           │
│  • Generates: TOKENS                                            │
│                                                                   │
│  Example: "int fib" → [INT, IDENT(fib)]                         │
└──────────────────────────┬──────────────────────────────────────┘
                           │ (token stream)
                           ▼
┌──────────────────────────────────────────────────────────────────┐
│  2️⃣ PARSER (compiler/parser.py)                                   │
│  ─────────────────────────────                                    │
│  • Uses ANTLR grammar (grammar/language.g4)                      │
│  • Matches tokens against grammar rules                          │
│  • Generates: PARSE TREE                                         │
│                                                                   │
│  Example: program → fun_decl → compound_stmt → if_stmt          │
└──────────────────────────┬──────────────────────────────────────┘
                           │ (parse tree)
                           ▼
┌──────────────────────────────────────────────────────────────────┐
│  3️⃣ LISTENER (compiler/listener.py)                              │
│  ──────────────────────────────────                               │
│  • Walks the parse tree                                          │
│  • Builds SYMBOL TABLE (variable/function info)                 │
│  • Type checking and semantic validation                         │
│  • Calls AST.codeGenerate() for each node                        │
│  • Generates: LLVM IR                                            │
│                                                                   │
│  Creates: output.ll (LLVM intermediate representation)           │
└──────────────────────────┬──────────────────────────────────────┘
                           │ (LLVM IR)
                           ▼
┌──────────────────────────────────────────────────────────────────┐
│  4️⃣ OPTIMIZER (Clang -O3)                                         │
│  ──────────────────────                                           │
│  • Dead code elimination                                         │
│  • Constant folding                                              │
│  • Register allocation                                           │
│  • Generates: OPTIMIZED ASSEMBLY                                 │
│                                                                   │
│  Creates: output_opt.ll (optimized IR)                           │
└──────────────────────────┬──────────────────────────────────────┘
                           │ (optimized IR)
                           ▼
┌──────────────────────────────────────────────────────────────────┐
│  5️⃣ CODE GENERATOR (Clang backend)                                │
│  ─────────────────────────────────                                │
│  • Compiles LLVM IR to ARM64 assembly                            │
│  • Target: arm64-apple-darwin23.5.0 (macOS)                      │
│  • Generates: NATIVE ASSEMBLY                                    │
│                                                                   │
│  Creates: output.asm (executable ARM64 code)                     │
└──────────────────────────┬──────────────────────────────────────┘
                           │ (native assembly)
                           ▼
┌──────────────────────────────────────────────────────────────────┐
│                      EXECUTABLE CODE                              │
│              Runs directly on Apple Silicon Mac                   │
│                                                                   │
│  _fib:                   ; Function label                         │
│      sub     sp, sp, #32 ; Allocate stack                        │
│      ...                 ; Function code                         │
│      ret                 ; Return                                │
└──────────────────────────────────────────────────────────────────┘
```

---

## 📁 FILE STRUCTURE & RESPONSIBILITIES

```
compiler/
│
├── 🔧 cli.py (42 lines)
│   ├── ENTRY POINT - main program
│   ├── Reads: examples/fibonacci.c
│   ├── Creates: Lexer → Parser → Listener pipeline
│   ├── Orchestrates: All compilation phases
│   └── Outputs: output.ll, output.asm
│
├── 🔍 lexer.py (173 lines) [GENERATED]
│   ├── Created by: ANTLR4 from language.g4
│   ├── Input: Raw character stream
│   ├── Recognizes: Keywords (int, if, etc), identifiers, operators
│   ├── Output: Token stream
│   └── Example: "int" → Token(INT, "int")
│
├── 📐 parser.py (1645 lines) [GENERATED]
│   ├── Created by: ANTLR4 from language.g4
│   ├── Input: Token stream from lexer
│   ├── Validates: Tokens match grammar rules
│   ├── Output: Parse tree
│   └── Example: Matches fun_decl rule for "int fib(...) {...}"
│
├── 👂 listener.py (407 lines) [CUSTOM CODE]
│   ├── Walks: Parse tree from parser
│   ├── Builds: Symbol table (variables, functions)
│   ├── Validates: Type checking, semantic analysis
│   ├── Generates: LLVM IR via AST.codeGenerate()
│   └── Output: LLVM module (output.ll)
│
├── 🌳 ast_model.py (373 lines) [CUSTOM CODE]
│   ├── Defines: AST node classes
│   ├── Each class: Has codeGenerate(module) method
│   ├── Examples:
│   │   ├── FunctionAST → generates "define i32 @name(...)"
│   │   ├── ReturnAST → generates "ret i32 value"
│   │   ├── BinaryAST → generates "add i32 a, b"
│   │   └── ArrayAccessAST → generates "getelementptr"
│   └── Used by: Listener to emit LLVM IR
│
├── 📋 lexer.tokens & language.tokens
│   ├── Token metadata files
│   ├── Lists: All token types and values
│   └── Auto-generated: By ANTLR4
│
└── 📂 grammar/
    │
    └── 📝 language.g4 (102 lines) [GRAMMAR]
        ├── Defines: Syntax rules for C-subset
        ├── Lexer rules: VOID, INT, IF, keywords, operators
        ├── Parser rules: program, decl, expr, stmt, etc.
        ├── Used by: ANTLR4 to generate lexer.py + parser.py
        └── Grammar enforces: Proper C-subset syntax
```

---

## 🔄 COMPILATION PHASE OVERVIEW

### **PHASE 1: LEXICAL ANALYSIS**
```
Input:     "int fib(int n)"
Lexer:     Character-by-character scan
Output:    [INT] [IDENT(fib)] [LPAREN] [INT] [IDENT(n)] [RPAREN]
File:      lexer.py (generated from grammar)
```

### **PHASE 2: SYNTAX ANALYSIS**
```
Input:     Token stream
Parser:    Matches tokens to grammar rules
Output:    Parse tree with nodes
File:      parser.py (generated from grammar)
           grammar/language.g4 (defines rules)
```

### **PHASE 3: SEMANTIC ANALYSIS**
```
Input:     Parse tree
Listener:  Walks tree, builds symbol table
Output:    Symbol table {fib→func, n→int}
File:      listener.py (custom code)
```

### **PHASE 4: INTERMEDIATE CODE GENERATION**
```
Input:     Parse tree + Symbol table
AST:       Each node generates LLVM IR
Output:    LLVM IR (output.ll)
File:      ast_model.py (defines AST nodes)
           listener.py (calls codeGenerate)
```

### **PHASE 5: OPTIMIZATION**
```
Input:     LLVM IR (output.ll)
Tool:      Clang -O3
Output:    Optimized assembly (output_opt.ll)
Process:   Dead code elimination, constant folding, etc.
```

### **PHASE 6: CODE GENERATION**
```
Input:     Optimized IR
Tool:      Clang backend
Output:    ARM64 native assembly (output.asm)
Target:    arm64-apple-darwin23.5.0
```

---

## 🎯 QUICK REFERENCE: WHAT EACH FILE DOES

### **lexer.py** 
"Splits source code into words"
```
Input:  int fib ( int n ) {
Output: INT IDENT(fib) LPAREN INT IDENT(n) RPAREN LBRACE
```

### **parser.py**
"Checks if words follow grammar rules"
```
Input:  [INT, IDENT(fib), LPAREN, INT, IDENT(n), RPAREN, ...]
Check:  Does this match "fun_decl" rule?
        fun_decl: INT IDENT LPAREN params RPAREN compound_stmt
Output: Yes! Here's the parse tree
```

### **language.g4**
"Dictionary of grammar rules"
```
Defines: How lexer recognizes tokens (INT, IDENT, etc)
Defines: How parser assembles tokens into programs
Used by: ANTLR4 to auto-generate lexer.py and parser.py
```

### **listener.py**
"Walks parse tree and remembers things"
```
Remembers: Variables (int k), Functions (fib), Types (i32)
Checks:    Is variable used before declared?
           Are function arguments the right type?
Calls:     ast_model.codeGenerate() to create LLVM IR
Output:    LLVM IR file (output.ll)
```

### **ast_model.py**
"Classes that know how to generate LLVM code"
```
FunctionAST:     Knows how to generate "define i32 @name(...)"
ReturnAST:       Knows how to generate "ret i32 value"
BinaryAST:       Knows how to generate "add i32 a, b"
ArrayAccessAST:  Knows how to generate "getelementptr"
```

### **cli.py**
"The boss that coordinates everything"
```
1. Create Lexer
2. Create Parser
3. Walk parse tree with Listener
4. Print IR (output.ll)
5. Optimize with Clang
6. Generate assembly
```

---

## 🔑 KEY CONCEPTS

### **Token**
A meaningful unit of source code
```
Examples: INT keyword, IDENT name, PLUS operator
Created by: Lexer
Used by: Parser
```

### **Parse Tree**
Tree structure showing how source code matches grammar
```
     program
       |
    fun_decl
   /  |  | \
INT IDENT ( params )
    fib   int n
```

### **Symbol Table**
Database of variables and functions
```
{
  'fib':    {type: function, params: [i32], return: i32},
  'n':      {type: i32, scope: local},
  'k':      {type: i32, scope: local}
}
```

### **LLVM IR**
Human-readable intermediate representation
```
define i32 @fib(i32 %n) {
  %result = add i32 1, 2
  ret i32 %result
}
```

### **Assembly**
CPU-specific machine code
```
_fib:
  sub     sp, sp, #32     ; Allocate stack
  bl      _fib             ; Call function
  ret                      ; Return
```

---

## 💡 INTERVIEW CHEAT SHEET

**Q: Walk me through what happens when I compile fibonacci.c**

A: "5 phases:
1. **Lexer** scans 'int fib' → produces tokens
2. **Parser** matches tokens to grammar rules → produces parse tree
3. **Listener** walks tree, builds symbol table, calls codeGenerate
4. **AST** generates LLVM IR (intermediate representation)
5. **Clang** compiles IR to ARM64 native assembly"

---

**Q: What's in output.ll?**

A: "LLVM Intermediate Representation - a machine-independent, human-readable form of code. Shows functions, basic blocks, operations. Optimizable but not yet runnable."

---

**Q: What's in output.asm?**

A: "ARM64 native assembly - CPU-specific instructions that run directly on the Mac's Apple Silicon processor."

---

**Q: How do you handle recursion?**

A: "LLVM IR has a 'call' instruction that handles function calls naturally. Each call gets its own stack frame via 'alloca'. Works automatically - recursion just falls out."

---

**Q: How do arrays work?**

A: "Arrays are allocated as blocks of memory using 'alloca'. Indexing uses 'getelementptr' to calculate the address (base + index*element_size), then load/store."

---

**Q: What's the symbol table for?**

A: "Tracks variable and function definitions. When I see 'x = 5', I check if 'x' is declared. When I see 'fib(k)', I check if 'fib' is declared and if argument types match."

---

## 📊 EXECUTION FLOW SUMMARY

```
cli.py
  ├─→ Reads: examples/fibonacci.c
  │
  ├─→ Creates: Lexer
  │   ├─ Uses: lexer.py (from grammar/language.g4)
  │   └─ Produces: Token stream
  │
  ├─→ Creates: Parser
  │   ├─ Uses: parser.py (from grammar/language.g4)
  │   ├─ Uses: Token stream from Lexer
  │   └─ Produces: Parse tree
  │
  ├─→ Creates: Listener
  │   ├─ Uses: ParseTreeWalker
  │   ├─ Walks: Parse tree
  │   ├─ Calls: ast_model.codeGenerate() for each node
  │   └─ Produces: LLVM IR module
  │
  ├─→ Saves: output.ll (LLVM IR)
  │
  ├─→ Optimizes: Clang -O3
  │   ├─ Input: output.ll
  │   └─ Output: Optimized assembly
  │
  └─→ Compiles: Clang backend
      ├─ Input: Optimized IR
      └─ Output: output.asm (ARM64 assembly)
```

---

## ✅ EVERYTHING YOU NEED TO KNOW

| Concept | File | Purpose |
|---------|------|---------|
| Tokenization | lexer.py | Split code into tokens |
| Grammar | language.g4 | Define syntax rules |
| Parsing | parser.py | Build parse tree |
| Symbol Table | listener.py | Track vars/functions |
| Type Checking | listener.py | Validate types |
| IR Generation | ast_model.py | Generate LLVM code |
| Optimization | Clang | Optimize IR |
| Code Gen | Clang | Compile to ARM64 |

**That's it! Master these 8 things and you understand the whole compiler!** 🚀
