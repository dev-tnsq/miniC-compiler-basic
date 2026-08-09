#include "minic/Parser.h"

#include <string>

namespace minic {

namespace {

// Maps a token kind to a precedence level. Higher binds tighter.
// Faithful to the MiniC.g4 grammar precedence ordering.
int precedence(TokenKind k) {
  switch (k) {
    case TokenKind::KW_OR:
      return 4;
    case TokenKind::KW_AND:
      return 5;
    case TokenKind::GT:
      return 6;
    case TokenKind::GE:
      return 7;
    case TokenKind::LT:
      return 8;
    case TokenKind::LE:
      return 9;
    case TokenKind::NE:
      return 10;
    case TokenKind::EQ:
      return 11;
    case TokenKind::MINUS:
      return 12;
    case TokenKind::PLUS:
      return 13;
    case TokenKind::PERCENT:
      return 14;
    case TokenKind::SLASH:
      return 15;
    case TokenKind::STAR:
      return 16;
    default:
      return -1;
  }
}

std::string opString(TokenKind k) {
  switch (k) {
    case TokenKind::KW_OR:
      return "or";
    case TokenKind::KW_AND:
      return "and";
    case TokenKind::GT:
      return ">";
    case TokenKind::GE:
      return ">=";
    case TokenKind::LT:
      return "<";
    case TokenKind::LE:
      return "<=";
    case TokenKind::NE:
      return "!=";
    case TokenKind::EQ:
      return "==";
    case TokenKind::MINUS:
      return "-";
    case TokenKind::PLUS:
      return "+";
    case TokenKind::PERCENT:
      return "%";
    case TokenKind::SLASH:
      return "/";
    case TokenKind::STAR:
      return "*";
    default:
      return "?";
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// Token stream helpers
// ---------------------------------------------------------------------------

const Token &Parser::peek(int ahead) const {
  size_t i = pos_ + static_cast<size_t>(ahead);
  if (i >= tokens_.size()) return tokens_.back();
  return tokens_[i];
}

const Token &Parser::advance() {
  const Token &t = peek();
  if (pos_ < tokens_.size()) ++pos_;
  return t;
}

bool Parser::check(TokenKind k) const { return peek().kind == k; }

bool Parser::match(TokenKind k) {
  if (!check(k)) return false;
  advance();
  return true;
}

const Token &Parser::consume(TokenKind k, const std::string &what) {
  if (check(k)) return advance();
  diags_.error("expected " + what, peek().line, peek().column);
  return peek();
}

bool Parser::atEnd() const { return peek().kind == TokenKind::END_OF_FILE; }

void Parser::synchronize() {
  while (!atEnd()) {
    if (check(TokenKind::SEMI)) {
      advance();
      return;
    }
    if (check(TokenKind::RBRACE)) return;
    advance();
  }
}

// ---------------------------------------------------------------------------
// Grammar rules
// ---------------------------------------------------------------------------

bool Parser::isTypeStart() const {
  return check(TokenKind::KW_INT) || check(TokenKind::KW_VOID);
}

TypeSpec Parser::parseTypeSpec() {
  if (match(TokenKind::KW_VOID)) return TypeSpec{TypeKind::Void};
  consume(TokenKind::KW_INT, "'int'");
  return TypeSpec{TypeKind::Int};
}

std::unique_ptr<Program> Parser::parseProgram() {
  auto program = std::make_unique<Program>();
  while (isTypeStart()) {
    auto decl = parseDecl();
    if (decl) program->decls.push_back(std::move(decl));
    else synchronize();
  }
  if (!atEnd()) {
    diags_.error("unexpected token '" + peek().lexeme + "'", peek().line,
                 peek().column);
  }
  return program;
}

std::unique_ptr<Decl> Parser::parseDecl() {
  TypeSpec ts = parseTypeSpec();
  const Token &nameTok = consume(TokenKind::IDENT, "identifier");
  std::string name = nameTok.lexeme;

  if (check(TokenKind::LPAREN)) {
    advance();
    std::vector<Param> params = parseParams();
    auto body = parseCompoundStmt();
    return std::make_unique<FunctionDecl>(ts, name, std::move(params),
                                          std::move(body));
  }
  return parseVarDecl(ts, name);
}

std::unique_ptr<Decl> Parser::parseVarDecl(TypeSpec ts, const std::string &name) {
  bool isArray = false;
  long long size = 0;
  if (match(TokenKind::LBRACKET)) {
    const Token &sizeTok = consume(TokenKind::LITERAL, "array size");
    size = sizeTok.intValue;
    consume(TokenKind::RBRACKET, "']'");
    isArray = true;
  }

  bool hasInit = false;
  long long init = 0;
  if (match(TokenKind::ASSIGN)) {
    const Token &initTok = consume(TokenKind::LITERAL, "literal");
    init = initTok.intValue;
    hasInit = true;
  }

  consume(TokenKind::SEMI, "';'");
  return std::make_unique<GlobalVarDecl>(ts, name, isArray, size, hasInit, init);
}

std::vector<Param> Parser::parseParams() {
  std::vector<Param> params;
  if (match(TokenKind::RPAREN)) return params;
  if (check(TokenKind::KW_VOID) &&
      peek(1).kind == TokenKind::RPAREN) {
    advance();
    advance();
    return params;
  }
  params.push_back(parseParam());
  while (match(TokenKind::COMMA)) {
    params.push_back(parseParam());
  }
  consume(TokenKind::RPAREN, "')'");
  return params;
}

Param Parser::parseParam() {
  TypeSpec ts = parseTypeSpec();
  const Token &nameTok = consume(TokenKind::IDENT, "parameter name");
  Param p;
  p.type = ts;
  p.name = nameTok.lexeme;
  if (match(TokenKind::LBRACKET)) {
    consume(TokenKind::RBRACKET, "']'");
    p.isArray = true;
  }
  return p;
}

std::unique_ptr<Stmt> Parser::parseStmt() {
  switch (peek().kind) {
    case TokenKind::LBRACE:
      return parseCompoundStmt();
    case TokenKind::KW_IF:
      return parseIfStmt();
    case TokenKind::KW_WHILE:
      return parseWhileStmt();
    case TokenKind::KW_RETURN:
      return parseReturnStmt();
    default:
      return parseExprStmt();
  }
}

std::unique_ptr<CompoundStmt> Parser::parseCompoundStmt() {
  auto block = std::make_unique<CompoundStmt>();
  consume(TokenKind::LBRACE, "'{'");
  while (isTypeStart()) {
    auto decl = parseLocalDecl();
    if (decl) block->stmts.push_back(std::move(decl));
    else synchronize();
  }
  while (!check(TokenKind::RBRACE) && !atEnd()) {
    auto stmt = parseStmt();
    if (stmt) block->stmts.push_back(std::move(stmt));
    else synchronize();
  }
  consume(TokenKind::RBRACE, "'}'");
  return block;
}

std::unique_ptr<Stmt> Parser::parseLocalDecl() {
  TypeSpec ts = parseTypeSpec();
  const Token &nameTok = consume(TokenKind::IDENT, "identifier");
  std::string name = nameTok.lexeme;
  bool isArray = false;
  long long size = 0;
  if (match(TokenKind::LBRACKET)) {
    const Token &sizeTok = consume(TokenKind::LITERAL, "array size");
    size = sizeTok.intValue;
    consume(TokenKind::RBRACKET, "']'");
    isArray = true;
  }
  bool hasInit = false;
  long long init = 0;
  if (match(TokenKind::ASSIGN)) {
    const Token &initTok = consume(TokenKind::LITERAL, "literal");
    init = initTok.intValue;
    hasInit = true;
  }
  consume(TokenKind::SEMI, "';'");
  return std::make_unique<LocalDeclStmt>(ts, name, isArray, size, hasInit, init);
}

std::unique_ptr<Stmt> Parser::parseIfStmt() {
  advance();  // 'if'
  consume(TokenKind::LPAREN, "'('");
  auto cond = parseExpr();
  consume(TokenKind::RPAREN, "')'");
  auto thenStmt = parseStmt();
  std::unique_ptr<Stmt> elseStmt;
  if (match(TokenKind::KW_ELSE)) {
    elseStmt = parseStmt();
  }
  return std::make_unique<IfStmt>(std::move(cond), std::move(thenStmt),
                                  std::move(elseStmt));
}

std::unique_ptr<Stmt> Parser::parseWhileStmt() {
  advance();  // 'while'
  consume(TokenKind::LPAREN, "'('");
  auto cond = parseExpr();
  consume(TokenKind::RPAREN, "')'");
  auto body = parseStmt();
  return std::make_unique<WhileStmt>(std::move(cond), std::move(body));
}

std::unique_ptr<Stmt> Parser::parseReturnStmt() {
  advance();  // 'return'
  if (match(TokenKind::SEMI)) {
    return std::make_unique<ReturnStmt>(nullptr);
  }
  auto value = parseExpr();
  consume(TokenKind::SEMI, "';'");
  return std::make_unique<ReturnStmt>(std::move(value));
}

std::unique_ptr<Stmt> Parser::parseExprStmt() {
  auto expr = parseExpr();
  consume(TokenKind::SEMI, "';'");
  return std::make_unique<ExprStmt>(std::move(expr));
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

std::unique_ptr<Expr> Parser::parseExpr() {
  // Assignment (right-associative): handled at the top level only.
  if (check(TokenKind::IDENT)) {
    if (peek(1).kind == TokenKind::ASSIGN) {
      std::string name = advance().lexeme;
      advance();  // '='
      auto value = parseExpr();
      return std::make_unique<AssignExpr>(name, std::move(value));
    }
    if (peek(1).kind == TokenKind::LBRACKET && lookaheadIsArrayAssign()) {
      std::string name = advance().lexeme;
      advance();  // '['
      auto index = parseExpr();
      consume(TokenKind::RBRACKET, "']'");
      advance();  // '='
      auto value = parseExpr();
      return std::make_unique<ArrayAssignExpr>(name, std::move(index),
                                               std::move(value));
    }
  }
  return parseBinary(0);
}

std::unique_ptr<Expr> Parser::parseBinary(int minPrec) {
  auto left = parseUnary();
  while (true) {
    TokenKind op = peek().kind;
    int p = precedence(op);
    if (p < minPrec) break;
    advance();
    auto right = parseBinary(p + 1);
    left = std::make_unique<BinaryExpr>(opString(op), std::move(left),
                                        std::move(right));
  }
  return left;
}

std::unique_ptr<Expr> Parser::parseUnary() {
  switch (peek().kind) {
    case TokenKind::MINUS:
    case TokenKind::PLUS:
    case TokenKind::BANG:
    case TokenKind::MINUSMINUS:
    case TokenKind::PLUSPLUS: {
      std::string op = advance().lexeme;
      auto operand = parseUnary();
      return std::make_unique<UnaryExpr>(op, std::move(operand));
    }
    default:
      return parsePrimary();
  }
}

std::unique_ptr<Expr> Parser::parsePrimary() {
  switch (peek().kind) {
    case TokenKind::LITERAL: {
      const Token &t = advance();
      return std::make_unique<LiteralExpr>(t.intValue);
    }
    case TokenKind::LPAREN: {
      advance();
      auto e = parseExpr();
      consume(TokenKind::RPAREN, "')'");
      return e;
    }
    case TokenKind::IDENT: {
      std::string name = advance().lexeme;
      if (match(TokenKind::LPAREN)) {
        auto args = parseArgs();
        consume(TokenKind::RPAREN, "')'");
        return std::make_unique<CallExpr>(name, std::move(args));
      }
      if (match(TokenKind::LBRACKET)) {
        auto index = parseExpr();
        consume(TokenKind::RBRACKET, "']'");
        return std::make_unique<ArrayExpr>(name, std::move(index));
      }
      return std::make_unique<IdentExpr>(name);
    }
    default:
      diags_.error("unexpected token '" + peek().lexeme + "' in expression",
                   peek().line, peek().column);
      advance();
      return std::make_unique<LiteralExpr>(0);
  }
}

std::vector<std::unique_ptr<Expr>> Parser::parseArgs() {
  std::vector<std::unique_ptr<Expr>> args;
  if (check(TokenKind::RPAREN)) return args;
  args.push_back(parseExpr());
  while (match(TokenKind::COMMA)) {
    args.push_back(parseExpr());
  }
  return args;
}

bool Parser::lookaheadIsArrayAssign() const {
  // Starting at a '[' token, scan forward counting brackets until the
  // matching ']'. Return true if the next token after it is '='.
  size_t i = pos_ + 1;  // skip '[' (peek(1))
  int depth = 0;
  while (i < tokens_.size()) {
    TokenKind k = tokens_[i].kind;
    if (k == TokenKind::LBRACKET) {
      ++depth;
    } else if (k == TokenKind::RBRACKET) {
      --depth;
      if (depth == 0) {
        if (i + 1 < tokens_.size() &&
            tokens_[i + 1].kind == TokenKind::ASSIGN) {
          return true;
        }
        return false;
      }
    } else if (k == TokenKind::END_OF_FILE) {
      return false;
    }
    ++i;
  }
  return false;
}

}  // namespace minic
