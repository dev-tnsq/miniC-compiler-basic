#ifndef MINIC_SEMANTIC_ANALYZER_H
#define MINIC_SEMANTIC_ANALYZER_H

#include <map>
#include <string>
#include <vector>

#include "minic/AST.h"
#include "minic/Diagnostics.h"

namespace minic {

struct VarSymbol {
  TypeKind type = TypeKind::Int;
  bool isArray = false;
  long long arraySize = 0;
  int line = 0;
};

struct FuncSymbol {
  TypeKind returnType = TypeKind::Int;
  std::vector<Param> params;
  bool defined = false;
  int line = 0;
};

/// Semantic analysis pass: builds symbol tables for global variables and
/// functions, checks declaration/definition consistency, argument counts,
/// index/assignment validity and return-path correctness.
class SemanticAnalyzer {
 public:
  SemanticAnalyzer(Program &program, Diagnostics &diags)
      : program_(program), diags_(diags) {}

  /// Runs the full analysis. Returns true if no errors were reported.
  bool analyze();

 private:
  // -- declarations --
  void collectGlobalDecls();
  void declareGlobal(const GlobalVarDecl *decl);
  void declareFunction(const FunctionDecl *decl);
  void checkFunction(const FunctionDecl *decl);

  // -- statements --
  void checkStmt(const Stmt *stmt);
  bool stmtAlwaysReturns(const Stmt *stmt) const;

  // -- expressions --
  void checkExpr(const Expr *expr);

  // -- helpers --
  const VarSymbol *lookupVar(const std::string &name) const;
  const FuncSymbol *lookupFunc(const std::string &name) const;
  bool isArrayVariable(const std::string &name) const;
  bool isParameterArray(const FuncSymbol *fn, size_t index) const;
  bool isWholeArrayReference(const Expr *expr) const;

  Program &program_;
  Diagnostics &diags_;

  std::map<std::string, VarSymbol> globals_;
  std::map<std::string, FuncSymbol> functions_;

  // State for the function currently being checked.
  const FuncSymbol *currentFunction_ = nullptr;
  std::map<std::string, VarSymbol> locals_;
};

}  // namespace minic

#endif  // MINIC_SEMANTIC_ANALYZER_H
