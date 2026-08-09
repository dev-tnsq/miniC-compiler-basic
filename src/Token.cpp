#include "minic/Token.h"

namespace minic {

const char *tokenKindName(TokenKind k) {
  switch (k) {
    case TokenKind::KW_VOID: return "VOID";
    case TokenKind::KW_INT: return "INT";
    case TokenKind::KW_WHILE: return "WHILE";
    case TokenKind::KW_IF: return "IF";
    case TokenKind::KW_ELSE: return "ELSE";
    case TokenKind::KW_RETURN: return "RETURN";
    case TokenKind::KW_OR: return "OR";
    case TokenKind::KW_AND: return "AND";
    case TokenKind::SEMI: return "';'";
    case TokenKind::ASSIGN: return "'='";
    case TokenKind::LBRACKET: return "'['";
    case TokenKind::RBRACKET: return "']'";
    case TokenKind::LPAREN: return "'('";
    case TokenKind::RPAREN: return "')'";
    case TokenKind::COMMA: return "','";
    case TokenKind::LBRACE: return "'{'";
    case TokenKind::RBRACE: return "'}'";
    case TokenKind::MINUS: return "'-'";
    case TokenKind::PLUS: return "'+'";
    case TokenKind::MINUSMINUS: return "'--'";
    case TokenKind::PLUSPLUS: return "'++'";
    case TokenKind::STAR: return "'*'";
    case TokenKind::SLASH: return "'/'";
    case TokenKind::PERCENT: return "'%'";
    case TokenKind::LT: return "'<'";
    case TokenKind::GT: return "'>'";
    case TokenKind::LE: return "'<='";
    case TokenKind::GE: return "'>='";
    case TokenKind::EQ: return "'=='";
    case TokenKind::NE: return "'!='";
    case TokenKind::BANG: return "'!'";
    case TokenKind::IDENT: return "IDENT";
    case TokenKind::LITERAL: return "LITERAL";
    case TokenKind::END_OF_FILE: return "EOF";
    case TokenKind::UNKNOWN: return "UNKNOWN";
  }
  return "?";
}

}  // namespace minic
