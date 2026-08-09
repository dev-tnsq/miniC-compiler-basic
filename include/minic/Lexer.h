#ifndef MINIC_LEXER_H
#define MINIC_LEXER_H

#include <string>
#include <vector>

#include "minic/Diagnostics.h"
#include "minic/Token.h"

namespace minic {

/// Hand-written lexical analyzer.
/// Scans raw source text and produces a token stream.
/// Supports:
///   - keywords: void, int, while, if, else, return, or, and
///   - identifiers: [a-zA-Z_][a-zA-Z0-9_]*
///   - literals:  decimal / octal (0[0-7]*) / hex (0[xX][0-9a-fA-F]+)
///   - operators & punctuation
///   - whitespace skipped (channel HIDDEN, like the ANTLR grammar)
class Lexer {
 public:
  Lexer(std::string source, Diagnostics &diags)
      : source_(std::move(source)), diags_(diags) {}

  /// Tokenize the whole source. Returns the token stream (terminated by EOF).
  std::vector<Token> tokenize();

  static std::string readFile(const std::string &path, bool &ok,
                              std::string &error);

 private:
  void scanToken();
  void scanIdentifier();
  void scanNumber();
  char peek(int ahead = 0) const;
  char advance();
  bool atEnd() const;

  std::string source_;
  Diagnostics &diags_;
  size_t pos_ = 0;
  int line_ = 1;
  int column_ = 1;
  std::vector<Token> tokens_;
};

}  // namespace minic

#endif  // MINIC_LEXER_H
