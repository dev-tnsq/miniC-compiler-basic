#ifndef MINIC_DIAGNOSTICS_H
#define MINIC_DIAGNOSTICS_H

#include <iostream>
#include <string>
#include <vector>

namespace minic {

enum class Severity { Info, Warning, Error };

struct Diagnostic {
  Severity severity;
  std::string message;
  int line = 0;
  int column = 0;
};

/// Collects errors/warnings produced across the whole pipeline.
/// The CLI aggregates them and reports them uniformly.
class Diagnostics {
 public:
  void error(const std::string &msg, int line = 0, int column = 0) {
    diagnostics_.push_back({Severity::Error, msg, line, column});
  }
  void warning(const std::string &msg, int line = 0, int column = 0) {
    diagnostics_.push_back({Severity::Warning, msg, line, column});
  }
  void info(const std::string &msg, int line = 0, int column = 0) {
    diagnostics_.push_back({Severity::Info, msg, line, column});
  }

  bool hasErrors() const {
    for (const auto &d : diagnostics_)
      if (d.severity == Severity::Error) return true;
    return false;
  }

  size_t errorCount() const {
    size_t n = 0;
    for (const auto &d : diagnostics_)
      if (d.severity == Severity::Error) ++n;
    return n;
  }

  size_t warningCount() const {
    size_t n = 0;
    for (const auto &d : diagnostics_)
      if (d.severity == Severity::Warning) ++n;
    return n;
  }

  const std::vector<Diagnostic> &all() const { return diagnostics_; }

  template <typename Stream>
  void printAll(Stream &os) const {
    for (const auto &d : diagnostics_) {
      os << "[";
      switch (d.severity) {
        case Severity::Error: os << "error"; break;
        case Severity::Warning: os << "warning"; break;
        case Severity::Info: os << "info"; break;
      }
      os << "]";
      if (d.line > 0) os << " line " << d.line << ", col " << d.column;
      os << ": " << d.message << "\n";
    }
  }

 private:
  std::vector<Diagnostic> diagnostics_;
};

}  // namespace minic

#endif  // MINIC_DIAGNOSTICS_H
