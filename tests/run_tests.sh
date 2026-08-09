#!/usr/bin/env bash
# Test suite for the MiniC compiler.
#
# Usage: run_tests.sh <path-to-minic> <path-to-cfgviz> <fixtures-dir>
set -u

MINIC="$1"
CFGVIZ="$2"
FIXTURES="$3"
EXAMPLES="$4"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

PASS=0
FAIL=0

pass() { PASS=$((PASS + 1)); echo "PASS: $1"; }
fail() { FAIL=$((FAIL + 1)); echo "FAIL: $1"; }

# check_contains <desc> <haystack-file> <needle> [needle...]
check_contains() {
  local desc="$1" file="$2"
  shift 2
  local ok=1 missing=""
  for n in "$@"; do
    if ! grep -qF -- "$n" "$file"; then ok=0; missing="$n"; fi
  done
  if [ "$ok" -eq 1 ]; then
    pass "$desc"
  else
    fail "$desc (missing pattern: $missing)"
  fi
}

# expect_exit <desc> <want-exitcode> <cmd...>
expect_exit() {
  local desc="$1" want="$2"
  shift 2
  "$@" >"$TMP/out" 2>"$TMP/err"
  local got=$?
  if [ "$got" -eq "$want" ]; then
    pass "$desc"
  else
    fail "$desc (expected exit $want, got $got)"
  fi
}

# run_program <desc> <src.c> <expected-exit>
run_program() {
  local desc="$1" src="$2" want="$3"
  "$MINIC" --obj -o "$TMP/prog.o" "$src" >"$TMP/out" 2>"$TMP/err"
  if [ $? -eq 0 ]; then
    pass "$desc: compile"
  else
    fail "$desc: compile"; return
  fi
  clang "$TMP/prog.o" -o "$TMP/prog" 2>"$TMP/lderr"
  if [ $? -ne 0 ]; then fail "$desc: link"; return; fi
  "$TMP/prog" >/dev/null 2>&1
  local got=$?
  if [ "$got" -eq "$want" ]; then
    pass "$desc: run"
  else
    fail "$desc: run (expected exit $want, got $got)"
  fi
}

echo "=== Stage 1: lexer ==="
"$MINIC" --tokens "$FIXTURES/arith.c" >"$TMP/tokens.txt" 2>&1
check_contains "tokens: identifiers/keywords" "$TMP/tokens.txt" \
  "IDENT 'add'" "INT 'int'" "RETURN 'return'"
"$MINIC" --tokens "$FIXTURES/array.c" >"$TMP/tokens2.txt" 2>&1
check_contains "tokens: arrays/while" "$TMP/tokens2.txt" \
  "IDENT 'k'" "WHILE 'while'" "'['"

echo "=== Stage 2: parser / AST ==="
"$MINIC" --ast "$FIXTURES/arith.c" >"$TMP/ast.txt" 2>&1
check_contains "ast: function decl" "$TMP/ast.txt" "FunctionDecl(int add(int a, int b))"
check_contains "ast: binary expr" "$TMP/ast.txt" "BinaryExpr(+)" "BinaryExpr(*)"
expect_exit "ast: clean parse" 0 "$MINIC" --ast "$FIXTURES/fib.c"

echo "=== Stage 3: semantic analysis (positive) ==="
expect_exit "semantic: arith ok" 0 "$MINIC" --ir "$FIXTURES/arith.c"
expect_exit "semantic: fib ok" 0 "$MINIC" --ir "$FIXTURES/fib.c"
expect_exit "semantic: array ok" 0 "$MINIC" --ir "$FIXTURES/array.c"
expect_exit "semantic: voidfn ok" 0 "$MINIC" --ir "$FIXTURES/voidfn.c"

echo "=== Stage 3: semantic analysis (negative) ==="
"$MINIC" "$FIXTURES/error_undefined.c" >"$TMP/o1" 2>"$TMP/e1"
if [ $? -eq 0 ]; then
  fail "semantic: undefined variable rejected"
else
  check_contains "semantic: undefined variable" "$TMP/e1" "undefined variable 'x'"
fi
"$MINIC" "$FIXTURES/error_argcount.c" >"$TMP/o2" 2>"$TMP/e2"
if [ $? -eq 0 ]; then
  fail "semantic: wrong arg count rejected"
else
  check_contains "semantic: wrong arg count" "$TMP/e2" "expects 2 argument(s), got 3"
fi
"$MINIC" "$FIXTURES/error_voidvar.c" >"$TMP/o3" 2>"$TMP/e3"
if [ $? -eq 0 ]; then
  fail "semantic: void variable rejected"
else
  check_contains "semantic: void variable" "$TMP/e3" "cannot have type 'void'"
fi
"$MINIC" "$FIXTURES/error_duplicate.c" >"$TMP/o4" 2>"$TMP/e4"
if [ $? -eq 0 ]; then
  fail "semantic: duplicate rejected"
else
  check_contains "semantic: duplicate" "$TMP/e4" "redefinition"
fi
"$MINIC" "$FIXTURES/error_index_scalar.c" >"$TMP/o5" 2>"$TMP/e5"
if [ $? -eq 0 ]; then
  fail "semantic: scalar index rejected"
else
  check_contains "semantic: scalar index" "$TMP/e5" "is not an array"
fi
"$MINIC" "$FIXTURES/error_call_undefined.c" >"$TMP/o6" 2>"$TMP/e6"
if [ $? -eq 0 ]; then
  fail "semantic: undefined call rejected"
else
  check_contains "semantic: undefined call" "$TMP/e6" "undefined function 'foo'"
fi
"$MINIC" "$FIXTURES/error_syntax.c" >"$TMP/o7" 2>"$TMP/e7"
if [ $? -eq 0 ]; then
  fail "parser: syntax error rejected"
else
  check_contains "parser: syntax error" "$TMP/e7" "expected literal"
fi

echo "=== Stage 4: LLVM IR codegen ==="
"$MINIC" --ir "$FIXTURES/arith.c" >"$TMP/ir.txt" 2>&1
check_contains "ir: module emitted" "$TMP/ir.txt" "define i32 @add" "define i32 @main"
check_contains "ir: call emitted" "$TMP/ir.txt" "call i32 @add"
"$MINIC" --ir "$FIXTURES/array.c" >"$TMP/ir2.txt" 2>&1
check_contains "ir: arrays" "$TMP/ir2.txt" "alloca" "getelementptr"
"$MINIC" --ir "$FIXTURES/fib.c" >"$TMP/ir3.txt" 2>&1
check_contains "ir: recursion" "$TMP/ir3.txt" "call i32 @fib"

echo "=== Stage 5: optimization ==="
"$MINIC" --optir "$FIXTURES/fib.c" >"$TMP/opt.txt" 2>&1
check_contains "optir: still a module" "$TMP/opt.txt" "define i32 @fib"
expect_exit "optir: clean" 0 "$MINIC" --optir "$FIXTURES/arith.c"

echo "=== ARM64 backend ==="
"$MINIC" --asm -o "$TMP/prog.s" "$FIXTURES/arith.c"
check_contains "asm: emitted" "$TMP/prog.s" ".section" "ret"
check_contains "asm: has add function" "$TMP/prog.s" "_add" "_main"

echo "=== CFG visualization ==="
"$CFGVIZ" -o "$TMP/cfg.dot" "$FIXTURES/fib.c"
check_contains "cfg: dot header" "$TMP/cfg.dot" "digraph CFG"
check_contains "cfg: edges" "$TMP/cfg.dot" "->"

echo "=== end-to-end: compile, link, execute ==="
run_program "e2e: arith (exit 0)" "$FIXTURES/arith.c" 0
run_program "e2e: array (14)" "$FIXTURES/array.c" 14
run_program "e2e: fib (55)" "$FIXTURES/fib.c" 55
run_program "e2e: logic (5)" "$FIXTURES/logic.c" 5
run_program "e2e: incdec (5)" "$FIXTURES/incdec.c" 5
run_program "e2e: voidfn (7)" "$FIXTURES/voidfn.c" 7
run_program "e2e: example fibonacci (55)" "$EXAMPLES/fibonacci.c" 55
run_program "e2e: example foo (10)" "$EXAMPLES/foo.c" 10

echo
echo "Results: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
