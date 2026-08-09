#ifndef MINIC_TOKEN_H
#define MINIC_TOKEN_H

#include <string>

namespace minic {

enum class TokenKind {
  // Keywords
  KW_VOID,
  KW_INT,
  KW_WHILE,
  KW_IF,
  KW_ELSE,
  KW_RETURN,
  KW_OR,
  KW_AND,

  // Punctuation & operators
  SEMI,        // ;
  ASSIGN,      // =
  LBRACKET,    // [
  RBRACKET,    // ]
  LPAREN,      // (
  RPAREN,      // )
  COMMA,       // ,
  LBRACE,      // {
  RBRACE,      // }
  MINUS,       // -
  PLUS,        // +
  MINUSMINUS,  // --
  PLUSPLUS,    // ++
  STAR,        // *
  SLASH,       // /
  PERCENT,     // %
  LT,          // <
  GT,          // >
  LE,          // <=
  GE,          // >=
  EQ,          // ==
  NE,          // !=
  BANG,        // !

  IDENT,
  LITERAL,

  END_OF_FILE,
  UNKNOWN
};

struct Token {
  TokenKind kind = TokenKind::UNKNOWN;
  std::string lexeme;
  int line = 0;
  int column = 0;
  long long intValue = 0;  // parsed numeric value for LITERAL tokens

  bool is(TokenKind k) const { return kind == k; }
  bool isOneOf(TokenKind k1, TokenKind k2) const {
    return kind == k1 || kind == k2;
  }
};

const char *tokenKindName(TokenKind k);

}  // namespace minic

#endif  // MINIC_TOKEN_H
