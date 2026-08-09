#ifndef MINIC_PARSER_H
#define MINIC_PARSER_H

#include <memory>
#include <vector>

#include "minic/AST.h"
#include "minic/Diagnostics.h"
#include "minic/Token.h"

namespace minic {

/// Hand-written recursive-descent parser.
/// Builds an AST directly from the token stream using precedence climbing
/// for expressions (faithful to the MiniC grammar's precedence levels).
class Parser {
 public:
  Parser(const std::vector<Token> &tokens, Diagnostics &diags)
      : tokens_(tokens), diags_(diags) {}

  std::unique_ptr<Program> parseProgram();

 private:
  // -- token stream helpers --
  const Token &peek(int ahead = 0) const;
  const Token &advance();
  bool check(TokenKind k) const;
  bool match(TokenKind k);
  const Token &consume(TokenKind k, const std::string &what);
  bool atEnd() const;
  void synchronize();  // basic error recovery

  // -- grammar rules --
  TypeSpec parseTypeSpec();
  std::unique_ptr<Decl> parseDecl();
  std::unique_ptr<Decl> parseVarDecl(TypeSpec ts, const std::string &name);
  std::vector<Param> parseParams();
  Param parseParam();

  std::unique_ptr<Stmt> parseStmt();
  std::unique_ptr<CompoundStmt> parseCompoundStmt();
  std::unique_ptr<Stmt> parseLocalDecl();
  std::unique_ptr<Stmt> parseIfStmt();
  std::unique_ptr<Stmt> parseWhileStmt();
  std::unique_ptr<Stmt> parseReturnStmt();
  std::unique_ptr<Stmt> parseExprStmt();

  std::unique_ptr<Expr> parseExpr();
  std::unique_ptr<Expr> parseBinary(int minPrec);
  std::unique_ptr<Expr> parseUnary();
  std::unique_ptr<Expr> parsePrimary();
  std::vector<std::unique_ptr<Expr>> parseArgs();

  bool isTypeStart() const;
  int binPrecedence(TokenKind k) const;
  bool lookaheadIsArrayAssign() const;

  const std::vector<Token> &tokens_;
  Diagnostics &diags_;
  size_t pos_ = 0;
};

}  // namespace minic

#endif  // MINIC_PARSER_H
