#include "minic/SemanticAnalyzer.h"

namespace minic {

// ---------------------------------------------------------------------------
// Driver
// ---------------------------------------------------------------------------

bool SemanticAnalyzer::analyze() {
  collectGlobalDecls();

  for (const auto &decl : program_.decls) {
    if (decl->kind == NodeKind::FunctionDecl) {
      checkFunction(static_cast<const FunctionDecl *>(decl.get()));
    }
  }

  return !diags_.hasErrors();
}

// ---------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------

void SemanticAnalyzer::collectGlobalDecls() {
  for (const auto &decl : program_.decls) {
    switch (decl->kind) {
      case NodeKind::GlobalVarDecl:
        declareGlobal(static_cast<const GlobalVarDecl *>(decl.get()));
        break;
      case NodeKind::FunctionDecl:
        declareFunction(static_cast<const FunctionDecl *>(decl.get()));
        break;
      default:
        break;
    }
  }
}

void SemanticAnalyzer::declareGlobal(const GlobalVarDecl *decl) {
  if (decl->type.kind == TypeKind::Void) {
    diags_.error("variable '" + decl->name + "' cannot have type 'void'",
                 decl->line, decl->col);
    return;
  }
  if (globals_.count(decl->name) || functions_.count(decl->name)) {
    diags_.error("redefinition of variable '" + decl->name + "'", decl->line,
                 decl->col);
    return;
  }
  VarSymbol sym;
  sym.type = decl->type.kind;
  sym.isArray = decl->isArray;
  sym.arraySize = decl->arraySize;
  sym.line = decl->line;
  if (decl->isArray && decl->arraySize <= 0) {
    diags_.error("array '" + decl->name + "' must have a positive size",
                 decl->line, decl->col);
  }
  globals_[decl->name] = sym;
}

void SemanticAnalyzer::declareFunction(const FunctionDecl *decl) {
  if (globals_.count(decl->name) || functions_.count(decl->name)) {
    diags_.error("redefinition of function '" + decl->name + "'", decl->line,
                 decl->col);
    return;
  }
  FuncSymbol sym;
  sym.returnType = decl->type.kind;
  sym.params = decl->params;
  sym.defined = true;
  sym.line = decl->line;
  for (const auto &p : decl->params) {
    if (p.type.kind == TypeKind::Void) {
      diags_.error("parameter '" + p.name + "' of '" + decl->name +
                       "' cannot have type 'void'",
                   decl->line, decl->col);
    }
  }
  functions_[decl->name] = sym;
}

void SemanticAnalyzer::checkFunction(const FunctionDecl *decl) {
  currentFunction_ = &functions_.at(decl->name);
  locals_.clear();

  for (const auto &p : decl->params) {
    VarSymbol sym;
    sym.type = p.type.kind;
    sym.isArray = p.isArray;
    sym.line = decl->line;
    if (locals_.count(p.name)) {
      diags_.error("duplicate parameter '" + p.name + "' in function '" +
                       decl->name + "'",
                   decl->line, decl->col);
    }
    locals_[p.name] = sym;
  }

  if (decl->body) {
    checkStmt(decl->body.get());
    if (currentFunction_->returnType != TypeKind::Void &&
        !stmtAlwaysReturns(decl->body.get())) {
      diags_.warning("function '" + decl->name +
                         "' may reach the end of its body without returning a "
                         "value",
                     decl->line, decl->col);
    }
  }

  currentFunction_ = nullptr;
}

// ---------------------------------------------------------------------------
// Statements
// ---------------------------------------------------------------------------

void SemanticAnalyzer::checkStmt(const Stmt *stmt) {
  switch (stmt->kind) {
    case NodeKind::CompoundStmt: {
      const auto *block = static_cast<const CompoundStmt *>(stmt);
      for (const auto &s : block->stmts) checkStmt(s.get());
      const_cast<CompoundStmt *>(block)->alwaysReturns =
          stmtAlwaysReturns(block);
      break;
    }
    case NodeKind::LocalDeclStmt: {
      const auto *d = static_cast<const LocalDeclStmt *>(stmt);
      if (d->type.kind == TypeKind::Void) {
        diags_.error("variable '" + d->name + "' cannot have type 'void'",
                     d->line, d->col);
        break;
      }
      if (locals_.count(d->name) || globals_.count(d->name)) {
        diags_.error("redefinition of variable '" + d->name + "'", d->line,
                     d->col);
        break;
      }
      VarSymbol sym;
      sym.type = d->type.kind;
      sym.isArray = d->isArray;
      sym.arraySize = d->arraySize;
      sym.line = d->line;
      if (d->isArray && d->arraySize <= 0) {
        diags_.error("array '" + d->name + "' must have a positive size",
                     d->line, d->col);
      }
      locals_[d->name] = sym;
      break;
    }
    case NodeKind::ExprStmt:
      if (static_cast<const ExprStmt *>(stmt)->expr) {
        checkExpr(static_cast<const ExprStmt *>(stmt)->expr.get());
      }
      break;
    case NodeKind::IfStmt: {
      const auto *ifStmt = static_cast<const IfStmt *>(stmt);
      checkExpr(ifStmt->cond.get());
      if (ifStmt->thenStmt) checkStmt(ifStmt->thenStmt.get());
      if (ifStmt->elseStmt) checkStmt(ifStmt->elseStmt.get());
      break;
    }
    case NodeKind::WhileStmt: {
      const auto *whileStmt = static_cast<const WhileStmt *>(stmt);
      checkExpr(whileStmt->cond.get());
      if (whileStmt->body) checkStmt(whileStmt->body.get());
      break;
    }
    case NodeKind::ReturnStmt: {
      const auto *ret = static_cast<const ReturnStmt *>(stmt);
      if (currentFunction_ == nullptr) {
        diags_.error("'return' outside of a function", ret->line, ret->col);
        break;
      }
      if (currentFunction_->returnType == TypeKind::Void) {
        if (ret->value) {
          diags_.error("void function cannot return a value", ret->line,
                       ret->col);
        }
      } else {
        if (!ret->value) {
          diags_.error("function must return a value of type 'int'", ret->line,
                       ret->col);
        } else {
          checkExpr(ret->value.get());
        }
      }
      break;
    }
    default:
      break;
  }
}

bool SemanticAnalyzer::stmtAlwaysReturns(const Stmt *stmt) const {
  if (!stmt) return false;
  switch (stmt->kind) {
    case NodeKind::ReturnStmt:
      return true;
    case NodeKind::CompoundStmt: {
      const auto *block = static_cast<const CompoundStmt *>(stmt);
      if (block->stmts.empty()) return false;
      return stmtAlwaysReturns(block->stmts.back().get());
    }
    case NodeKind::IfStmt: {
      const auto *ifStmt = static_cast<const IfStmt *>(stmt);
      return ifStmt->thenStmt && ifStmt->elseStmt &&
             stmtAlwaysReturns(ifStmt->thenStmt.get()) &&
             stmtAlwaysReturns(ifStmt->elseStmt.get());
    }
    default:
      return false;
  }
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

void SemanticAnalyzer::checkExpr(const Expr *expr) {
  if (!expr) return;
  switch (expr->kind) {
    case NodeKind::LiteralExpr:
      break;

    case NodeKind::IdentExpr: {
      const auto *id = static_cast<const IdentExpr *>(expr);
      const VarSymbol *var = lookupVar(id->name);
      if (!var) {
        diags_.error("undefined variable '" + id->name + "'", id->line,
                     id->col);
        break;
      }
      if (var->isArray) {
        diags_.error("array '" + id->name +
                         "' used as a scalar value (use an index)",
                     id->line, id->col);
      }
      break;
    }

    case NodeKind::ArrayExpr: {
      const auto *arr = static_cast<const ArrayExpr *>(expr);
      const VarSymbol *var = lookupVar(arr->name);
      if (!var) {
        diags_.error("undefined variable '" + arr->name + "'", arr->line,
                     arr->col);
        break;
      }
      if (!var->isArray) {
        diags_.error("variable '" + arr->name + "' is not an array", arr->line,
                     arr->col);
      }
      checkExpr(arr->index.get());
      break;
    }

    case NodeKind::ArrayAssignExpr: {
      const auto *arr = static_cast<const ArrayAssignExpr *>(expr);
      const VarSymbol *var = lookupVar(arr->name);
      if (!var) {
        diags_.error("undefined variable '" + arr->name + "'", arr->line,
                     arr->col);
        break;
      }
      if (!var->isArray) {
        diags_.error("variable '" + arr->name + "' is not an array", arr->line,
                     arr->col);
      }
      checkExpr(arr->index.get());
      checkExpr(arr->value.get());
      break;
    }

    case NodeKind::AssignExpr: {
      const auto *assign = static_cast<const AssignExpr *>(expr);
      const VarSymbol *var = lookupVar(assign->name);
      if (!var) {
        diags_.error("undefined variable '" + assign->name + "'", assign->line,
                     assign->col);
        break;
      }
      if (var->isArray) {
        diags_.error("cannot assign to array '" + assign->name +
                         "' (use an element assignment)",
                     assign->line, assign->col);
      }
      checkExpr(assign->value.get());
      break;
    }

    case NodeKind::CallExpr: {
      const auto *call = static_cast<const CallExpr *>(expr);
      const FuncSymbol *fn = lookupFunc(call->callee);
      if (!fn) {
        diags_.error("call to undefined function '" + call->callee + "'",
                     call->line, call->col);
        break;
      }
      if (call->args.size() != fn->params.size()) {
        diags_.error("function '" + call->callee + "' expects " +
                         std::to_string(fn->params.size()) +
                         " argument(s), got " +
                         std::to_string(call->args.size()),
                     call->line, call->col);
        break;
      }
      for (size_t i = 0; i < call->args.size(); ++i) {
        if (fn->params[i].isArray) {
          if (!isWholeArrayReference(call->args[i].get())) {
            diags_.error("argument " + std::to_string(i + 1) +
                             " to '" + call->callee +
                             "' must be an array name",
                         call->line, call->col);
          }
        } else {
          checkExpr(call->args[i].get());
        }
      }
      break;
    }

    case NodeKind::UnaryExpr: {
      const auto *unary = static_cast<const UnaryExpr *>(expr);
      if ((unary->op == "++" || unary->op == "--") &&
          unary->operand->kind != NodeKind::IdentExpr) {
        diags_.error("'" + unary->op + "' requires a variable operand",
                     unary->line, unary->col);
      }
      checkExpr(unary->operand.get());
      break;
    }

    case NodeKind::BinaryExpr: {
      const auto *binary = static_cast<const BinaryExpr *>(expr);
      checkExpr(binary->lhs.get());
      checkExpr(binary->rhs.get());
      break;
    }

    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

const VarSymbol *SemanticAnalyzer::lookupVar(const std::string &name) const {
  auto local = locals_.find(name);
  if (local != locals_.end()) return &local->second;
  auto global = globals_.find(name);
  if (global != globals_.end()) return &global->second;
  return nullptr;
}

const FuncSymbol *SemanticAnalyzer::lookupFunc(const std::string &name) const {
  auto it = functions_.find(name);
  if (it != functions_.end()) return &it->second;
  return nullptr;
}

bool SemanticAnalyzer::isArrayVariable(const std::string &name) const {
  const VarSymbol *var = lookupVar(name);
  return var && var->isArray;
}

bool SemanticAnalyzer::isWholeArrayReference(const Expr *expr) const {
  if (expr->kind != NodeKind::IdentExpr) return false;
  const auto *id = static_cast<const IdentExpr *>(expr);
  return isArrayVariable(id->name);
}

}  // namespace minic
