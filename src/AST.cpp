#include "minic/AST.h"

namespace minic {

namespace {

void indent(std::ostream &os, int depth) {
  for (int i = 0; i < depth; ++i) os << "  ";
}

}  // namespace

// ---------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------

void GlobalVarDecl::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "GlobalVarDecl(" << type.name() << " " << name;
  if (isArray) os << "[" << arraySize << "]";
  if (hasInit) os << " = " << initValue;
  os << ")\n";
}

void FunctionDecl::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "FunctionDecl(" << type.name() << " " << name << "(";
  for (size_t i = 0; i < params.size(); ++i) {
    if (i > 0) os << ", ";
    os << params[i].type.name() << " " << params[i].name;
    if (params[i].isArray) os << "[]";
  }
  os << "))\n";
  if (body) body->dump(os, depth + 1);
}

void Program::dump(std::ostream &os, int depth) const {
  os << "Program\n";
  for (const auto &decl : decls) decl->dump(os, depth + 1);
}

// ---------------------------------------------------------------------------
// Statements
// ---------------------------------------------------------------------------

void ExprStmt::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "ExprStmt\n";
  if (expr) expr->dump(os, depth + 1);
}

void CompoundStmt::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "CompoundStmt\n";
  for (const auto &stmt : stmts) stmt->dump(os, depth + 1);
}

void LocalDeclStmt::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "LocalDeclStmt(" << type.name() << " " << name;
  if (isArray) os << "[" << arraySize << "]";
  if (hasInit) os << " = " << initValue;
  os << ")\n";
}

void IfStmt::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "IfStmt\n";
  cond->dump(os, depth + 1);
  indent(os, depth);
  os << "  then:\n";
  if (thenStmt) thenStmt->dump(os, depth + 1);
  if (elseStmt) {
    indent(os, depth);
    os << "  else:\n";
    elseStmt->dump(os, depth + 1);
  }
}

void WhileStmt::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "WhileStmt\n";
  cond->dump(os, depth + 1);
  if (body) body->dump(os, depth + 1);
}

void ReturnStmt::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "ReturnStmt";
  if (!value) {
    os << "\n";
    return;
  }
  os << "\n";
  value->dump(os, depth + 1);
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

void LiteralExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "LiteralExpr(" << value << ")\n";
}

void IdentExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "IdentExpr(" << name << ")\n";
}

void ArrayExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "ArrayExpr(" << name << ")\n";
  index->dump(os, depth + 1);
}

void CallExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "CallExpr(" << callee << ")\n";
  for (const auto &arg : args) arg->dump(os, depth + 1);
}

void UnaryExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "UnaryExpr(" << op << ")\n";
  operand->dump(os, depth + 1);
}

void BinaryExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "BinaryExpr(" << op << ")\n";
  lhs->dump(os, depth + 1);
  rhs->dump(os, depth + 1);
}

void AssignExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "AssignExpr(" << name << ")\n";
  value->dump(os, depth + 1);
}

void ArrayAssignExpr::dump(std::ostream &os, int depth) const {
  indent(os, depth);
  os << "ArrayAssignExpr(" << name << ")\n";
  index->dump(os, depth + 1);
  value->dump(os, depth + 1);
}

}  // namespace minic
