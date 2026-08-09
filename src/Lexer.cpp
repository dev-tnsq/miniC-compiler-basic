#include "minic/Lexer.h"

#include <cctype>
#include <fstream>
#include <sstream>

namespace minic {

namespace {

bool isAlpha(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isOctalDigit(char c) { return c >= '0' && c <= '7'; }

bool isHexDigit(char c) {
  return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

TokenKind keywordKind(const std::string &s) {
  if (s == "void") return TokenKind::KW_VOID;
  if (s == "int") return TokenKind::KW_INT;
  if (s == "while") return TokenKind::KW_WHILE;
  if (s == "if") return TokenKind::KW_IF;
  if (s == "else") return TokenKind::KW_ELSE;
  if (s == "return") return TokenKind::KW_RETURN;
  if (s == "or") return TokenKind::KW_OR;
  if (s == "and") return TokenKind::KW_AND;
  return TokenKind::IDENT;
}

}  // namespace

std::string Lexer::readFile(const std::string &path, bool &ok,
                            std::string &error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    ok = false;
    error = "cannot open file: " + path;
    return "";
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  ok = true;
  return ss.str();
}

char Lexer::peek(int ahead) const {
  size_t idx = pos_ + static_cast<size_t>(ahead);
  if (idx >= source_.size()) return '\0';
  return source_[idx];
}

char Lexer::advance() {
  char c = source_[pos_++];
  if (c == '\n') {
    ++line_;
    column_ = 1;
  } else {
    ++column_;
  }
  return c;
}

bool Lexer::atEnd() const { return pos_ >= source_.size(); }

std::vector<Token> Lexer::tokenize() {
  while (!atEnd()) {
    scanToken();
  }
  tokens_.push_back({TokenKind::END_OF_FILE, "<eof>", line_, column_, 0});
  return tokens_;
}

void Lexer::scanToken() {
  int startLine = line_;
  int startCol = column_;
  size_t startPos = pos_;
  char c = peek();

  // Whitespace is hidden (matches WS -> channel(HIDDEN) in the grammar).
  while (!atEnd() && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
    advance();
    c = peek();
  }
  if (atEnd()) return;
  startLine = line_;
  startCol = column_;
  startPos = pos_;
  c = peek();

  auto makeTok = [&](TokenKind k) {
    Token t;
    t.kind = k;
    t.line = startLine;
    t.column = startCol;
    return t;
  };

  // Identifiers & keywords
  if (isAlpha(c)) {
    scanIdentifier();
    return;
  }
  // Numeric literals: 0x/0X hex, 0[0-7]* octal, [1-9][0-9]* decimal
  if (isDigit(c)) {
    scanNumber();
    return;
  }

  Token t = makeTok(TokenKind::UNKNOWN);
  switch (c) {
    case ';': advance(); t.kind = TokenKind::SEMI; break;
    case '=':
      advance();
      if (peek() == '=') {
        advance();
        t.kind = TokenKind::EQ;
      } else {
        t.kind = TokenKind::ASSIGN;
      }
      break;
    case '[': advance(); t.kind = TokenKind::LBRACKET; break;
    case ']': advance(); t.kind = TokenKind::RBRACKET; break;
    case '(': advance(); t.kind = TokenKind::LPAREN; break;
    case ')': advance(); t.kind = TokenKind::RPAREN; break;
    case ',': advance(); t.kind = TokenKind::COMMA; break;
    case '{': advance(); t.kind = TokenKind::LBRACE; break;
    case '}': advance(); t.kind = TokenKind::RBRACE; break;
    case '-':
      advance();
      if (peek() == '-') {
        advance();
        t.kind = TokenKind::MINUSMINUS;
      } else {
        t.kind = TokenKind::MINUS;
      }
      break;
    case '+':
      advance();
      if (peek() == '+') {
        advance();
        t.kind = TokenKind::PLUSPLUS;
      } else {
        t.kind = TokenKind::PLUS;
      }
      break;
    case '*': advance(); t.kind = TokenKind::STAR; break;
    case '/': advance(); t.kind = TokenKind::SLASH; break;
    case '%': advance(); t.kind = TokenKind::PERCENT; break;
    case '<':
      advance();
      if (peek() == '=') {
        advance();
        t.kind = TokenKind::LE;
      } else {
        t.kind = TokenKind::LT;
      }
      break;
    case '>':
      advance();
      if (peek() == '=') {
        advance();
        t.kind = TokenKind::GE;
      } else {
        t.kind = TokenKind::GT;
      }
      break;
    case '!':
      advance();
      if (peek() == '=') {
        advance();
        t.kind = TokenKind::NE;
      } else {
        t.kind = TokenKind::BANG;
      }
      break;
    default:
      advance();
      diags_.error("unexpected character '" + std::string(1, c) + "'",
                   startLine, startCol);
      break;
  }
  t.lexeme = source_.substr(startPos, pos_ - startPos);
  tokens_.push_back(t);
}

void Lexer::scanIdentifier() {
  int startLine = line_;
  int startCol = column_;
  size_t start = pos_;
  while (!atEnd() && (isAlpha(peek()) || isDigit(peek()))) advance();
  std::string text = source_.substr(start, pos_ - start);
  Token t;
  t.kind = keywordKind(text);
  t.lexeme = text;
  t.line = startLine;
  t.column = startCol;
  tokens_.push_back(t);
}

void Lexer::scanNumber() {
  int startLine = line_;
  int startCol = column_;
  size_t start = pos_;
  long long value = 0;

  if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X')) {
    // Hexadecimal: 0[xX][0-9a-fA-F]+
    advance();
    advance();
    if (!isHexDigit(peek())) {
      diags_.error("expected hexadecimal digit after '0x'", line_, column_);
    }
    while (!atEnd() && isHexDigit(peek())) {
      char c = advance();
      value = value * 16 + (isDigit(c) ? c - '0' : std::tolower(c) - 'a' + 10);
    }
  } else if (peek() == '0' && isOctalDigit(peek(1))) {
    // Octal: 0[0-7]+  (a lone "0" is the decimal constant zero)
    while (!atEnd() && isOctalDigit(peek())) {
      value = value * 8 + (advance() - '0');
    }
    if (!atEnd() && isDigit(peek())) {
      diags_.error("invalid digit '" + std::string(1, peek()) +
                       "' in octal literal",
                   line_, column_);
    }
  } else {
    // Decimal: 0 | [1-9][0-9]*
    while (!atEnd() && isDigit(peek())) {
      value = value * 10 + (advance() - '0');
    }
  }

  Token t;
  t.kind = TokenKind::LITERAL;
  t.lexeme = source_.substr(start, pos_ - start);
  t.line = startLine;
  t.column = startCol;
  t.intValue = value;
  tokens_.push_back(t);
}

}  // namespace minic
