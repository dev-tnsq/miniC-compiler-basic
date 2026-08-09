#ifndef MINIC_AST_H
#define MINIC_AST_H

#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace llvm {
class Value;
}

namespace minic {

struct CodeGenContext;
class Expr;
class Stmt;
class CompoundStmt;

enum class NodeKind {
  Program,
  GlobalVarDecl,
  FunctionDecl,
  CompoundStmt,
  LocalDeclStmt,
  ExprStmt,
  IfStmt,
  WhileStmt,
  ReturnStmt,
  LiteralExpr,
  IdentExpr,
  ArrayExpr,
  CallExpr,
  UnaryExpr,
  BinaryExpr,
  AssignExpr,
  ArrayAssignExpr
};

enum class TypeKind { Int, Void };

struct TypeSpec {
  TypeKind kind = TypeKind::Int;
  std::string name() const {
    return kind == TypeKind::Int ? "int" : "void";
  }
};

/// A function parameter: `int n` or `int arr[]`.
struct Param {
  TypeSpec type;
  std::string name;
  bool isArray = false;
};

// ---------------------------------------------------------------------------
// Base AST node. Every node knows its kind, source location and can dump
// itself and (polymorphically) lower itself to LLVM IR.
// ---------------------------------------------------------------------------
class ASTNode {
 public:
  explicit ASTNode(NodeKind k) : kind(k) {}
  virtual ~ASTNode() = default;

  NodeKind kind;
  int line = 0;
  int col = 0;

  virtual void dump(std::ostream &os, int depth) const = 0;
};

// ---------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------
class Decl : public ASTNode {
 public:
  Decl(NodeKind k, TypeSpec type, std::string name)
      : ASTNode(k), type(type), name(std::move(name)) {}
  TypeSpec type;
  std::string name;
  virtual void codegen(CodeGenContext &ctx) const = 0;
};

class GlobalVarDecl : public Decl {
 public:
  GlobalVarDecl(TypeSpec type, std::string name, bool isArray = false,
                long long arraySize = 0, bool hasInit = false,
                long long initValue = 0)
      : Decl(NodeKind::GlobalVarDecl, type, std::move(name)),
        isArray(isArray),
        arraySize(arraySize),
        hasInit(hasInit),
        initValue(initValue) {}

  bool isArray;
  long long arraySize;
  bool hasInit;
  long long initValue;

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class FunctionDecl : public Decl {
 public:
  FunctionDecl(TypeSpec type, std::string name, std::vector<Param> params,
               std::unique_ptr<CompoundStmt> body)
      : Decl(NodeKind::FunctionDecl, type, std::move(name)),
        params(std::move(params)),
        body(std::move(body)) {}

  std::vector<Param> params;
  std::unique_ptr<CompoundStmt> body;

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class Program : public ASTNode {
 public:
  Program() : ASTNode(NodeKind::Program) {}
  std::vector<std::unique_ptr<Decl>> decls;

  void dump(std::ostream &os, int depth) const override;
  /// Generate a full LLVM module for the program.
  llvm::Value *codegen(CodeGenContext &ctx) const;
};

// ---------------------------------------------------------------------------
// Statements
// ---------------------------------------------------------------------------
class Stmt : public ASTNode {
 public:
  using ASTNode::ASTNode;
  virtual void codegen(CodeGenContext &ctx) const = 0;
};

class ExprStmt : public Stmt {
 public:
  explicit ExprStmt(std::unique_ptr<Expr> expr)
      : Stmt(NodeKind::ExprStmt), expr(std::move(expr)) {}
  std::unique_ptr<Expr> expr;
  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class CompoundStmt : public Stmt {
 public:
  CompoundStmt() : Stmt(NodeKind::CompoundStmt) {}
  std::vector<std::unique_ptr<Stmt>> stmts;
  /// Set by the semantic analyzer: whether every control path ends in a
  /// return statement.
  bool alwaysReturns = false;

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class LocalDeclStmt : public Stmt {
 public:
  LocalDeclStmt(TypeSpec type, std::string name, bool isArray = false,
                long long arraySize = 0, bool hasInit = false,
                long long initValue = 0)
      : Stmt(NodeKind::LocalDeclStmt),
        type(type),
        name(std::move(name)),
        isArray(isArray),
        arraySize(arraySize),
        hasInit(hasInit),
        initValue(initValue) {}

  TypeSpec type;
  std::string name;
  bool isArray;
  long long arraySize;
  bool hasInit;
  long long initValue;

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class IfStmt : public Stmt {
 public:
  IfStmt(std::unique_ptr<Expr> cond, std::unique_ptr<Stmt> thenStmt,
         std::unique_ptr<Stmt> elseStmt)
      : Stmt(NodeKind::IfStmt),
        cond(std::move(cond)),
        thenStmt(std::move(thenStmt)),
        elseStmt(std::move(elseStmt)) {}

  std::unique_ptr<Expr> cond;
  std::unique_ptr<Stmt> thenStmt;
  std::unique_ptr<Stmt> elseStmt;  // may be null

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class WhileStmt : public Stmt {
 public:
  WhileStmt(std::unique_ptr<Expr> cond, std::unique_ptr<Stmt> body)
      : Stmt(NodeKind::WhileStmt),
        cond(std::move(cond)),
        body(std::move(body)) {}

  std::unique_ptr<Expr> cond;
  std::unique_ptr<Stmt> body;

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

class ReturnStmt : public Stmt {
 public:
  explicit ReturnStmt(std::unique_ptr<Expr> value)
      : Stmt(NodeKind::ReturnStmt), value(std::move(value)) {}
  std::unique_ptr<Expr> value;  // may be null for `return;`

  void dump(std::ostream &os, int depth) const override;
  void codegen(CodeGenContext &ctx) const override;
};

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------
class Expr : public ASTNode {
 public:
  using ASTNode::ASTNode;
  virtual llvm::Value *codegen(CodeGenContext &ctx) const = 0;
};

class LiteralExpr : public Expr {
 public:
  explicit LiteralExpr(long long value)
      : Expr(NodeKind::LiteralExpr), value(value) {}
  long long value;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class IdentExpr : public Expr {
 public:
  explicit IdentExpr(std::string name)
      : Expr(NodeKind::IdentExpr), name(std::move(name)) {}
  std::string name;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class ArrayExpr : public Expr {
 public:
  ArrayExpr(std::string name, std::unique_ptr<Expr> index)
      : Expr(NodeKind::ArrayExpr), name(std::move(name)),
        index(std::move(index)) {}
  std::string name;
  std::unique_ptr<Expr> index;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class CallExpr : public Expr {
 public:
  CallExpr(std::string callee, std::vector<std::unique_ptr<Expr>> args)
      : Expr(NodeKind::CallExpr), callee(std::move(callee)),
        args(std::move(args)) {}
  std::string callee;
  std::vector<std::unique_ptr<Expr>> args;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class UnaryExpr : public Expr {
 public:
  UnaryExpr(std::string op, std::unique_ptr<Expr> operand)
      : Expr(NodeKind::UnaryExpr), op(std::move(op)),
        operand(std::move(operand)) {}
  std::string op;  // "+", "-", "!", "++", "--"
  std::unique_ptr<Expr> operand;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class BinaryExpr : public Expr {
 public:
  BinaryExpr(std::string op, std::unique_ptr<Expr> lhs,
             std::unique_ptr<Expr> rhs)
      : Expr(NodeKind::BinaryExpr), op(std::move(op)), lhs(std::move(lhs)),
        rhs(std::move(rhs)) {}
  std::string op;  // "+", "-", "*", "/", "%", "<", ">", "<=", ">=", "==",
                   // "!=", "and", "or"
  std::unique_ptr<Expr> lhs;
  std::unique_ptr<Expr> rhs;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class AssignExpr : public Expr {
 public:
  AssignExpr(std::string name, std::unique_ptr<Expr> value)
      : Expr(NodeKind::AssignExpr), name(std::move(name)),
        value(std::move(value)) {}
  std::string name;
  std::unique_ptr<Expr> value;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

class ArrayAssignExpr : public Expr {
 public:
  ArrayAssignExpr(std::string name, std::unique_ptr<Expr> index,
                  std::unique_ptr<Expr> value)
      : Expr(NodeKind::ArrayAssignExpr), name(std::move(name)),
        index(std::move(index)), value(std::move(value)) {}
  std::string name;
  std::unique_ptr<Expr> index;
  std::unique_ptr<Expr> value;
  void dump(std::ostream &os, int depth) const override;
  llvm::Value *codegen(CodeGenContext &ctx) const override;
};

// Forward declarations used above (CompoundStmt used in FunctionDecl).

}  // namespace minic

#endif  // MINIC_AST_H
