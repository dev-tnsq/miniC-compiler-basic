# 📚 COMPLETE COMPILER CODEBASE WALKTHROUGH

## 🎯 HIGH-LEVEL FLOW

```
Your C Source Code (fibonacci.c)
        ↓
    [LEXER] → Tokens
        ↓
    [PARSER] → Parse Tree
        ↓
    [LISTENER] → AST + Symbol Table
        ↓
    [AST MODEL] → LLVM IR
        ↓
    [CLANG] → ARM64 Assembly
        ↓
    Native Code (Executable)
```

---

## 📂 FILE-BY-FILE BREAKDOWN

### **1️⃣ ENTRY POINT: `compiler/cli.py`** (42 lines)

**What it does:** Main program that orchestrates the entire compilation

**File location:** `/Users/tanishqmaheshwari/code/MiniC-With-LLVM/compiler/cli.py`

**Code flow:**

```python
# Step 1: Read the input C source file
input_stream = FileStream(sys.argv[1])
# If you run: python3 compiler/cli.py examples/fibonacci.c
# This reads fibonacci.c and creates a stream of characters

# Step 2: Create the LEXER
lexer = MiniCLexer(input_stream)
# MiniCLexer (generated from grammar) breaks characters into tokens

# Step 3: Create TOKEN STREAM
stream = CommonTokenStream(lexer)
# Collects all tokens from lexer in a stream

# Step 4: Create the PARSER
parser = MiniCParser(stream)
# Parser (generated from grammar) reads tokens and builds parse tree

# Step 5: Get the PARSE TREE
tree = parser.program()
# "program" is the entry rule from grammar
# This returns the root of the parse tree

# Step 6: Create LISTENER and WALK the tree
listener = MiniCListener()
ParseTreeWalker().walk(listener, tree)
# Walker visits every node in the tree
# Listener performs semantic analysis and IR generation
```

**Input:** `examples/fibonacci.c` (raw C source text)  
**Output:** `output.ll`, `output.asm`, `output_opt.ll` (LLVM IR and assembly files)

---

### **2️⃣ LEXER: `compiler/lexer.py`** (173 lines)

**What it does:** Converts source code characters into tokens

**Generated from:** `grammar/language.g4`

**Example transformation:**

```
INPUT:  "int fib(int n) {"
OUTPUT: 
  Token(INT, "int")
  Token(IDENT, "fib")
  Token(LPAREN, "(")
  Token(INT, "int")
  Token(IDENT, "n")
  Token(RPAREN, ")")
  Token(LBRACE, "{")
```

**How it works:**

```python
# The lexer has "modes" that recognize patterns
# These are defined in the grammar:

VOID        : 'void';          # Matches keyword "void"
INT         : 'int';           # Matches keyword "int"
IF          : 'if';            # Matches keyword "if"
ELSE        : 'else';          # Matches keyword "else"
IDENT       : [a-zA-Z_][a-zA-Z0-9_]*;  # Matches identifiers: x, fib, result
NUM         : [0-9]+;          # Matches numbers: 42, 0, 100
PLUS        : '+';             # Matches +
MINUS       : '-';             # Matches -
...
```

**Key concepts:**

- **Longest match:** `int` is INT (keyword), not ID (identifier)
- **Skip whitespace:** Spaces, tabs, newlines are ignored
- **Error handling:** Unrecognized characters cause lexer error

**Token types used:**

```
Keywords: INT, VOID, IF, ELSE, WHILE, RETURN
Operators: PLUS, MINUS, STAR, DIV, MOD, AND, OR, EQ, NEQ, LT, GT, ASSIGN
Identifiers: IDENT (any variable/function name)
Numbers: NUM (integer literals)
Delimiters: LPAREN, RPAREN, LBRACE, RBRACE, SEMICOLON, COMMA
```

---

### **3️⃣ PARSER: `compiler/parser.py`** (1645 lines)

**What it does:** Validates syntax using grammar rules and builds parse tree

**Generated from:** `grammar/language.g4`

**Grammar rules (simplified):**

```
program         : decl*;           # Program = zero or more declarations
decl            : var_decl | fun_decl;
fun_decl        : INT IDENT LPAREN params RPAREN LBRACE stmt* RBRACE;
                                   # Function = type name (params) { statements }
var_decl        : INT IDENT SEMICOLON;
                                   # Variable = type name ;
stmt            : expr SEMICOLON
                | IF LPAREN expr RPAREN stmt ELSE stmt
                | RETURN expr SEMICOLON;
expr            : expr PLUS expr    # Binary operation
                | expr MINUS expr
                | NUM               # Number literal
                | IDENT              # Variable reference
                | IDENT LPAREN exprs RPAREN;  # Function call
```

**Example parse tree for `int fib(int n) { if (n < 2) return n; }`:**

```
program
  └── fun_decl
      ├── INT (keyword)
      ├── IDENT (fib)
      ├── LPAREN
      ├── params
      │   └── INT IDENT (n)
      ├── RPAREN
      ├── LBRACE
      ├── stmt
      │   └── if_stmt
      │       ├── IF
      │       ├── LPAREN
      │       ├── expr (n < 2)
      │       ├── RPAREN
      │       └── return_stmt
      │           ├── RETURN
      │           ├── expr (n)
      │           └── SEMICOLON
      └── RBRACE
```

**What happens if syntax is wrong:**

```c
int fib(int n {  // Missing closing paren
```

**Parser error:**
```
line 1:16: mismatched input '{' expecting ')'
```

---

### **4️⃣ LISTENER: `compiler/listener.py`** (407 lines)

**What it does:** Walks the parse tree and performs semantic analysis + LLVM IR generation

**File location:** `/Users/tanishqmaheshwari/code/MiniC-With-LLVM/compiler/listener.py`

**Key methods:**

#### **A) `exitProgram()` - Main entry for code generation**

```python
def exitProgram(self, ctx):
    # This is called when parser finishes the "program" rule
    # All declarations have been processed by this point
    
    # 1. Create LLVM module
    self.llvm_module = ir.Module(name="")
    self.llvm_module.triple = "arm64-apple-darwin23.5.0"
    
    # 2. Generate IR for each function
    # (Functions were already collected by exitFunDecl)
    for func in function_set:
        func.codeGenerate(self.llvm_module)
    
    # 3. Print LLVM IR
    print("=== Generated IR code ===")
    print(str(self.llvm_module))
    
    # 4. Save to file
    with open('output.ll', 'w') as f:
        f.write(str(self.llvm_module))
    
    # 5. Optimize with Clang (optional)
    if optimize:
        subprocess.run(['clang', '-O3', 'output.ll', '-o', 'output_opt.ll'])
    
    # 6. Generate assembly
    # Uses llvmlite's binding to compile LLVM IR to ARM64
```

#### **B) `exitFunDecl()` - Process function declarations**

```python
def exitFunDecl(self, ctx):
    # This is called when parser exits a function declaration rule
    # e.g., "int fib(int n) { ... }"
    
    # 1. Extract function name
    func_name = ctx.IDENT().getText()  # Get "fib"
    
    # 2. Get parameter types
    param_types = []
    for param in ctx.params().param():
        param_types.append(ir.IntType(32))  # All params are int
    
    # 3. Get return type
    return_type = ir.IntType(32)  # int returns i32
    
    # 4. Create function object
    func_type = ir.FunctionType(return_type, param_types)
    func = ir.Function(self.llvm_module, func_type, name=func_name)
    
    # 5. Store for later code generation
    function_set.append(func)
```

#### **C) `exitVarDecl()` - Process variable declarations**

```python
def exitVarDecl(self, ctx):
    # Called when parsing: "int x = 5;"
    
    var_name = ctx.IDENT().getText()  # Get "x"
    
    # 1. Check if array declaration
    if ctx.NUM():
        array_size = int(ctx.NUM().getText())
        var_type = ir.ArrayType(ir.IntType(32), array_size)
    else:
        var_type = ir.IntType(32)
    
    # 2. Add to symbol table
    symbol_table[var_name] = {
        'type': var_type,
        'scope': 'local' or 'global',
        'llvm_value': None
    }
```

#### **D) `exitExpr()` - Process expressions (THE HARD PART)**

```python
def exitExpr(self, ctx):
    # This handles:
    # - Binary operations: a + b, x < 2
    # - Unary operations: -x, !flag
    # - Function calls: fib(n-1)
    # - Array access: k[5]
    # - Variables: x, result
    # - Numbers: 42
    
    # Example: n < 2
    if ctx.LT():
        left = self.visit(ctx.expr(0))      # Visit left: n
        right = self.visit(ctx.expr(1))     # Visit right: 2
        return self.builder.icmp_signed('<', left, right)
        # Generates LLVM: icmp slt i32 <n>, 2
    
    # Example: fib(n-1)
    if ctx.LPAREN() and ctx.IDENT():
        func_name = ctx.IDENT().getText()   # Get "fib"
        args = [...]                        # Process arguments
        func = module.declare_intrinsic(func_name)
        return self.builder.call(func, args)
        # Generates LLVM: call i32 @fib(i32 <arg>)
```

**Symbol table management:**

```python
# When entering a function
symbol_table = {
    'n': {'type': i32, 'llvm_var': %n.1},
    'k': {'type': i32, 'llvm_var': %k.2}
}

# When entering a new scope (if block)
symbol_table = new_scope()

# When exiting scope
symbol_table = parent_scope()
```

---

### **5️⃣ AST MODEL: `compiler/ast_model.py`** (373 lines)

**What it does:** Defines AST node classes and their code generation methods

**File location:** `/Users/tanishqmaheshwari/code/MiniC-With-LLVM/compiler/ast_model.py`

**AST Classes:**

```python
class MiniCBaseAST:
    """Base class for all AST nodes"""
    def codeGenerate(self, module):
        pass  # Override in subclasses

class GlobalAST(MiniCBaseAST):
    """Global variable declaration: int x = 5;"""
    def codeGenerate(self, module):
        # Create global variable in LLVM
        var = ir.GlobalVariable(module, ir.IntType(32), name=self.name)
        var.initializer = ir.Constant(ir.IntType(32), self.init_value)

class LocalDeclAST(MiniCBaseAST):
    """Local variable: int x;"""
    def codeGenerate(self, builder):
        # Allocate on stack: %x = alloca i32
        return builder.alloca(ir.IntType(32), name=self.name)

class FunctionAST(MiniCBaseAST):
    """Function definition"""
    def codeGenerate(self, module):
        # Create function in LLVM
        func_type = ir.FunctionType(self.return_type, self.param_types)
        func = ir.Function(module, func_type, name=self.name)
        
        # Create entry block
        block = func.append_basic_block(name="entry")
        builder = ir.IRBuilder(block)
        
        # Generate code for body
        for stmt in self.body:
            stmt.codeGenerate(builder)
        
        return func

class ReturnAST(MiniCBaseAST):
    """Return statement: return x;"""
    def codeGenerate(self, builder):
        value = self.expr.codeGenerate(builder)
        builder.ret(value)  # Generates: ret i32 <value>

class BinaryAST(MiniCBaseAST):
    """Binary operation: a + b, x < 2"""
    def codeGenerate(self, builder):
        left = self.left.codeGenerate(builder)
        right = self.right.codeGenerate(builder)
        
        if self.op == '+':
            return builder.add(left, right)  # add i32 <left>, <right>
        elif self.op == '<':
            return builder.icmp_signed('<', left, right)  # icmp slt
        # ... etc

class FunctionCallAST(MiniCBaseAST):
    """Function call: fib(n-1)"""
    def codeGenerate(self, builder):
        # Get function from module
        func = builder.module.declare_intrinsic(self.name)
        
        # Evaluate arguments
        args = [arg.codeGenerate(builder) for arg in self.args]
        
        # Generate call
        return builder.call(func, args)  # call i32 @fib(i32 <arg>)

class ArrayAccessAST(MiniCBaseAST):
    """Array access: k[5]"""
    def codeGenerate(self, builder):
        # Get array pointer
        array_ptr = symbol_table[self.array_name]['llvm_var']
        
        # Calculate index
        index = self.index.codeGenerate(builder)
        
        # Get element pointer
        elem_ptr = builder.gep(array_ptr, [index])
        
        # Load from pointer
        return builder.load(elem_ptr)  # getelementptr + load
```

**Code generation flow:**

```
AST Node (e.g., BinaryAST for "n + 1")
    ↓
codeGenerate(builder) called
    ↓
1. Generate code for left child (n)
2. Generate code for right child (1)
3. Generate operation (add)
    ↓
Returns LLVM Value (%result.X)
```

---

### **6️⃣ GRAMMAR: `grammar/language.g4`** (102 lines)

**What it does:** Defines the syntax rules for your C-subset language

**File location:** `/Users/tanishqmaheshwari/code/MiniC-With-LLVM/grammar/language.g4`

**Grammar structure:**

```antlr
// Entry rule - top level program
program         : decl*;

// Declaration = function or variable
decl            : var_decl | fun_decl;

// Variable declaration
var_decl        : type_spec IDENT ';'                      // int x;
                | type_spec IDENT '[' NUM ']' ';'          // int arr[10];
                | type_spec IDENT '=' NUM ';'              // int x = 5;
                ;

// Function declaration and definition
fun_decl        : type_spec IDENT '(' params ')' compound_stmt;
                // int fib(int n) { ... }

// Function parameters
params          : param (',' param)* | VOID;
                // (int n, int m) or (void)

// Statements
stmt            : expr_stmt                                // x = 5;
                | compound_stmt                            // { ... }
                | if_stmt                                  // if (x < 2) ...
                | return_stmt                              // return x;
                | while_stmt                               // while (x > 0) ...
                ;

compound_stmt   : '{' var_decl* stmt* '}';

if_stmt         : IF '(' expr ')' stmt (ELSE stmt)?;

return_stmt     : RETURN expr ';';

while_stmt      : WHILE '(' expr ')' stmt;

// Expressions (with operator precedence)
expr            : expr binop expr          // Binary: a + b
                | unop expr                 // Unary: -x
                | expr '[' expr ']'         // Array access: arr[5]
                | IDENT '(' exprs ')'       // Function call: fib(n)
                | '(' expr ')'              // Grouping: (a + b)
                | IDENT                     // Variable: x
                | NUM                       // Number: 42
                ;

// Tokens (lexer rules)
VOID            : 'void';
INT             : 'int';
IF              : 'if';
ELSE            : 'else';
WHILE           : 'while';
RETURN          : 'return';
IDENT           : [a-zA-Z_][a-zA-Z0-9_]*;
NUM             : [0-9]+;
WS              : [ \t\n]+ -> skip;
```

**How parser uses this:**

```
Input: "int fib(int n) { if (n < 2) return n; }"

Parser tries to match "program" rule:
  program → decl*
  Looking for decl...
  
  Tries var_decl: No, this starts with "int" but has "(" not ";"
  Tries fun_decl: Yes! Matches!
    type_spec → INT ✓
    IDENT → fib ✓
    '(' → ( ✓
    params → param
      type_spec → INT ✓
      IDENT → n ✓
    ')' → ) ✓
    compound_stmt → {
      stmt → if_stmt
        IF → if ✓
        '(' → ( ✓
        expr → n < 2
          expr binop expr
            IDENT → n ✓
            LT → < ✓
            NUM → 2 ✓
        ')' → ) ✓
        return_stmt
          RETURN → return ✓
          expr → n
            IDENT → n ✓
          ';' → ; ✓
    '}' → } ✓
```

---

## 🔄 COMPLETE FLOW EXAMPLE: fibonacci.c

Let's trace what happens when you run:
```bash
python3 compiler/cli.py examples/fibonacci.c
```

### **INPUT FILE: examples/fibonacci.c**
```c
int fib(int n) {
  if (n < 2)
     return n;
  return fib(n-1) + fib(n-2);
}

int main() {
  int k = 10;
  int result;
  k = fib(k);
  return k;
}
```

---

### **PHASE 1: LEXING (lexer.py)**

**Input:** Raw text characters  
**Process:** Character-by-character analysis

```
File content as characters:
'i' 'n' 't' ' ' 'f' 'i' 'b' '(' ...

Lexer reads and recognizes:
'i' 'n' 't'     → Token(INT, "int")
' '             → Skip (whitespace)
'f' 'i' 'b'     → Token(IDENT, "fib")
'('             → Token(LPAREN, "(")
'i' 'n' 't'     → Token(INT, "int")
' '             → Skip
'n'             → Token(IDENT, "n")
')'             → Token(RPAREN, ")")
'{'             → Token(LBRACE, "{")
'i' 'f'         → Token(IF, "if")
'('             → Token(LPAREN, "(")
'n'             → Token(IDENT, "n")
'<'             → Token(LT, "<")
'2'             → Token(NUM, "2")
...
```

**Output: Token Stream**
```
[INT, IDENT(fib), LPAREN, INT, IDENT(n), RPAREN, LBRACE, 
 IF, LPAREN, IDENT(n), LT, NUM(2), RPAREN, RETURN, IDENT(n), SEMICOLON, 
 RETURN, IDENT(fib), LPAREN, IDENT(n), MINUS, NUM(1), RPAREN, ...]
```

---

### **PHASE 2: PARSING (parser.py)**

**Input:** Token stream from lexer  
**Process:** Match tokens against grammar rules

```
Tokens: INT IDENT(fib) LPAREN INT IDENT(n) RPAREN LBRACE IF ...

Parser rule: program → decl*
  Try decl:
    Try var_decl: No (doesn't match pattern)
    Try fun_decl: Yes!
      type_spec → INT ✓
      IDENT → fib ✓
      LPAREN → ( ✓
      params → INT IDENT(n) ✓
      RPAREN → ) ✓
      compound_stmt → LBRACE ... RBRACE ✓
```

**Output: Parse Tree**
```
program
└── fun_decl "fib"
    ├── type: INT
    ├── params: [INT n]
    └── body: compound_stmt
        ├── if_stmt
        │   ├── condition: expr (n < 2)
        │   └── then_stmt: return_stmt (n)
        └── return_stmt (fib(n-1) + fib(n-2))
```

---

### **PHASE 3: SEMANTIC ANALYSIS (listener.py)**

**Input:** Parse tree from parser  
**Process:** Walk tree and build symbol table, type check

```
Visit program node:
  enterProgram()

Visit fun_decl node (fib):
  exitFunDecl():
    - Extract name: "fib"
    - Extract params: [int n]
    - Create function: define i32 @fib(i32 %n)
    - Add to function_set

Visit compound_stmt node:
  enterCompound_stmt():
    - Create new scope in symbol_table

  Visit if_stmt node:
    exitExpr() for condition (n < 2):
      - Look up "n" in symbol_table → found
      - Get value of n
      - Load constant 2
      - Generate: icmp slt i32 %n.loaded, 2
      - Creates new basic block: fib.if, fib.endif

  exitIf_stmt():
    - branch on condition to two blocks

  Visit return_stmt in if block:
    exitReturn_stmt():
      - Look up "n" → found
      - Generate: ret i32 %n

  Visit return_stmt for recursion:
    exitExpr() for (fib(n-1) + fib(n-2)):
      - Look up "fib" → found (function)
      - Evaluate n-1: Load n, subtract 1
      - Call fib with n-1: call i32 @fib(i32 %)
      - Evaluate n-2: Load n, subtract 2
      - Call fib with n-2: call i32 @fib(i32 %)
      - Add results: add i32 result1, result2
      - Generate: ret i32 %result

    exitCompound_stmt():
      - Exit scope

Visit fun_decl node (main):
  Similar process...
```

**Symbol Table at each point:**

```
Start of fib:
{
  'fib': {'type': function, 'params': [i32], 'return': i32},
  'main': {'type': function, 'params': [], 'return': i32}
}

Inside fib:
{
  'n': {'type': i32, 'llvm_var': %n.1, 'scope': local}
}

Inside main:
{
  'k': {'type': i32, 'llvm_var': %k.1, 'scope': local},
  'result': {'type': i32, 'llvm_var': %result.2, 'scope': local}
}
```

---

### **PHASE 4: LLVM IR GENERATION (listener.py + ast_model.py)**

**Input:** Symbol table and semantic information  
**Process:** Generate LLVM IR instructions

```python
# For each function in function_set:
for func in [fib_ast, main_ast]:
    func.codeGenerate(module)
    
# FunctionAST.codeGenerate():
#   Create function signature: define i32 @fib(i32 %n)
#   Create entry block: fib:
#   Create IR builder
#   For each statement:
#     stmt.codeGenerate(builder)

# For variable declaration: int n (in params)
#   %n.1 = alloca i32           # Allocate space
#   store i32 %n, i32* %n.1     # Store parameter

# For if condition: n < 2
#   %".4" = load i32, i32* %n.1       # Load n
#   %".5" = icmp slt i32 %".4", 2     # Compare
#   br i1 %".5", label %"fib.if", label %"fib.endif"

# For return in if block: return n
# fib.if:
#   %".7" = load i32, i32* %n.1       # Load n
#   ret i32 %".7"                      # Return

# For recursive calls: fib(n-1) + fib(n-2)
# fib.endif:
#   %".9" = load i32, i32* %n.1           # Load n
#   %".10" = sub i32 %".9", 1             # n - 1
#   %".11" = call i32 @fib(i32 %".10")    # Call fib(n-1)
#   
#   %".12" = load i32, i32* %n.1          # Load n again
#   %".13" = sub i32 %".12", 2            # n - 2
#   %".14" = call i32 @fib(i32 %".13")    # Call fib(n-2)
#   
#   %".15" = add i32 %".11", %".14"       # Add results
#   ret i32 %".15"                        # Return sum
```

**Output: LLVM IR (output.ll)**

```llvm
; ModuleID = ""
target triple = "arm64-apple-darwin23.5.0"
target datalayout = ""

define i32 @"fib"(i32 %"n") {
fib:
  %"n.1" = alloca i32
  store i32 %"n", i32* %"n.1"
  %".4" = load i32, i32* %"n.1"
  %".5" = icmp slt i32 %".4", 2
  br i1 %".5", label %"fib.if", label %"fib.endif"
fib.if:
  %".7" = load i32, i32* %"n.1"
  ret i32 %".7"
fib.endif:
  %".9" = load i32, i32* %"n.1"
  %".10" = sub i32 %".9", 1
  %".11" = call i32 @"fib"(i32 %".10")
  %".12" = load i32, i32* %"n.1"
  %".13" = sub i32 %".12", 2
  %".14" = call i32 @"fib"(i32 %".13")
  %".15" = add i32 %".11", %".14"
  ret i32 %".15"
}

define i32 @"main"() {
main:
  %"k" = alloca i32
  store i32 10, i32* %"k"
  %"result" = alloca i32
  %".3" = load i32, i32* %"k"
  %".4" = call i32 @"fib"(i32 %".3")
  store i32 %".4", i32* %"k"
  %".6" = load i32, i32* %"k"
  ret i32 %".6"
}
```

---

### **PHASE 5: OPTIMIZATION (listener.py)**

**Input:** LLVM IR  
**Process:** Apply Clang -O3 optimizations

```bash
clang -O3 output.ll -o output_opt.ll
```

**Optimizations applied:**

1. **Dead Store Elimination:** Remove redundant stores
2. **Constant Folding:** Evaluate constants at compile-time
3. **Loop Invariant Code Motion:** Move invariants outside loops
4. **Tail Call Optimization:** Turn recursive calls into jumps
5. **Register Allocation:** Use fewer registers

**Before optimization (32 lines):**
```llvm
define i32 @fib(i32 %n) {
  ...lots of load/store operations...
}
```

**After optimization (16 lines):**
```asm
define i32 @fib(i32 %n) {
  cmp w0, #2
  b.ge loop
  mov w0, w0          ; Return n directly
  ret
loop:
  ; Optimized recursive case
  sub w0, w0, #1
  bl _fib
  ; ... more optimized code ...
}
```

---

### **PHASE 6: CODE GENERATION (listener.py)**

**Input:** Optimized LLVM IR  
**Process:** Compile to ARM64 native assembly using Clang

```bash
# Clang compiles LLVM IR to native code
clang output.ll -o output.asm
```

**Output: ARM64 Assembly (output.asm)**

```asm
        .section        __TEXT,__text,regular,pure_instructions
        .build_version macos, 14, 0
        
        .globl  _fib
        .p2align        2
_fib:
        .cfi_startproc
        sub     sp, sp, #32             ; Allocate 32 bytes on stack
        stp     x29, x30, [sp, #16]     ; Save frame pointer and link register
        
        str     w0, [sp, #12]           ; Store parameter n at sp+12
        ldr     w8, [sp, #12]           ; Load n into w8
        subs    w8, w8, #2              ; Subtract 2, set flags
        cset    w8, ge                  ; If >= 0, w8 = 1 else 0
        tbnz    w8, #0, LBB0_2          ; Test bit and branch if non-zero
        
        b       LBB0_1                  ; Unconditional branch to base case
        
LBB0_1:                                 ; Base case: n < 2
        ldr     w0, [sp, #12]           ; Load n into return register w0
        ldp     x29, x30, [sp, #16]     ; Restore frame pointer
        add     sp, sp, #32             ; Deallocate stack
        ret                             ; Return
        
LBB0_2:                                 ; Recursive case: n >= 2
        ldr     w8, [sp, #12]           ; Load n
        subs    w0, w8, #1              ; w0 = n - 1 (argument to fib)
        bl      _fib                    ; Call fib(n-1)
        str     w0, [sp, #8]            ; Save result
        
        ldr     w8, [sp, #12]           ; Load n again
        subs    w0, w8, #2              ; w0 = n - 2 (argument to fib)
        bl      _fib                    ; Call fib(n-2)
        mov     x8, x0                  ; Save result in x8
        
        ldr     w0, [sp, #8]            ; Load first result
        add     w0, w0, w8              ; Add results: w0 = result1 + result2
        
        ldp     x29, x30, [sp, #16]     ; Restore frame pointer
        add     sp, sp, #32             ; Deallocate stack
        ret                             ; Return
        .cfi_endproc
        
        .globl  _main
        .p2align        2
_main:
        .cfi_startproc
        sub     sp, sp, #32             ; Allocate stack
        stp     x29, x30, [sp, #16]
        
        mov     w8, #10                 ; w8 = 10
        str     w8, [sp, #12]           ; k = 10
        
        ldr     w0, [sp, #12]           ; Load k into w0 (argument)
        bl      _fib                    ; Call fib(k)
        str     w0, [sp, #12]           ; k = result
        
        ldr     w0, [sp, #12]           ; Load k into return register
        ldp     x29, x30, [sp, #16]
        add     sp, sp, #32
        ret
        .cfi_endproc
        
        .subsections_via_symbols
```

**ARM64 Register meaning:**

```
w0-w7      : Argument/return registers (32-bit)
x0-x7      : Argument/return registers (64-bit)
x29        : Frame pointer
x30        : Link register (return address)
sp         : Stack pointer
```

---

## 🎯 HOW THEY ALL CONNECT

```
CLI
 ├── Calls: Lexer
 │   ├── Input: File path
 │   ├── Output: Token stream
 │   └── Used by: Parser
 │
 ├── Calls: Parser
 │   ├── Input: Token stream
 │   ├── Uses: Grammar rules
 │   ├── Output: Parse tree
 │   └── Used by: Listener
 │
 ├── Calls: Listener (ParseTreeWalker.walk)
 │   ├── Input: Parse tree
 │   ├── Creates: Symbol table
 │   ├── Calls: AST.codeGenerate() for each node
 │   ├── Output: LLVM IR module
 │   └── Saves: output.ll
 │
 ├── Calls: Clang optimizer
 │   ├── Input: output.ll
 │   ├── Process: -O3 optimization
 │   └── Output: Optimized assembly
 │
 └── Calls: Clang code generator
     ├── Input: Optimized assembly / LLVM IR
     ├── Process: ARM64 compilation
     └── Output: output.asm (native code)
```

---

## 💾 DATA FLOW SUMMARY

```
fibonacci.c (raw text)
    ↓ [Lexer]
Token Stream [INT, IDENT(fib), LPAREN, ...]
    ↓ [Parser]
Parse Tree (concrete syntax tree)
    ↓ [Listener]
Symbol Table {fib: func, n: i32, ...}
    ↓ [AST CodeGen]
LLVM IR (intermediate representation)
    ↓ [Clang -O3]
Optimized Assembly (ARM64)
    ↓ [Clang backend]
Native Code (executable on M2 Mac)
```

---

## 🔑 KEY TAKEAWAYS

### **Each component has one job:**

| Component | Input | Job | Output |
|-----------|-------|-----|--------|
| Lexer | Chars | Tokenize | Tokens |
| Parser | Tokens | Validate syntax | Parse tree |
| Listener | Parse tree | Semantic analysis | Symbol table + IR |
| AST | Nodes | Code generation | LLVM IR |
| Clang | LLVM IR | Optimize & compile | Native assembly |

### **Information flows one direction:**

```
Lexer → Parser → Listener → AST → Clang → Assembly
```

Each stage processes the output of the previous stage.

### **No backtracking:**

If an error is found, compilation stops:
- Lexer error → Parser never runs
- Parser error → Listener never runs
- Type error → Code generation doesn't happen

This is **one-pass compilation** - efficient and simple!
