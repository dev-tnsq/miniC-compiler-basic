#include "minic/CfgDump.h"

#include <string>

#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"

namespace minic {

namespace {

std::string escape(const std::string &s) {
  std::string out;
  for (char c : s) {
    if (c == '"') {
      out += "\\\"";
    } else if (c == '\\') {
      out += "\\\\";
    } else if (c == '\n') {
      out += "\\n";
    } else {
      out += c;
    }
  }
  return out;
}

std::string blockName(const llvm::BasicBlock &bb) {
  std::string name = bb.getName().str();
  if (name.empty()) name = "bb";
  return name;
}

void dumpFunction(llvm::Function &F, llvm::raw_ostream &os) {
  if (F.isDeclaration()) return;

  os << "  subgraph cluster_" << escape(F.getName().str()) << " {\n";
  os << "    label = \"" << escape(F.getName().str()) << "\";\n";
  os << "    style = \"rounded,filled\";\n";
  os << "    color = \"#e0e0e0\";\n";

  // Nodes: one per basic block, label is the instruction listing.
  for (auto &BB : F) {
    std::string label = blockName(BB);
    for (auto &I : BB) {
      std::string inst;
      llvm::raw_string_ostream ios(inst);
      I.print(ios);
      label += "\\n" + escape(inst);
    }
    os << "    \"" << escape(F.getName().str()) << "\"."
       << escape(blockName(BB)) << " [shape=box, label=\""
       << escape(label) << "\"];\n";
  }

  // Edges: control flow between blocks.
  for (auto &BB : F) {
    const llvm::Instruction *term = BB.getTerminator();
    if (!term) continue;
    for (unsigned i = 0; i < term->getNumSuccessors(); ++i) {
      llvm::BasicBlock *succ = term->getSuccessor(i);
      os << "    \"" << escape(F.getName().str()) << "\"."
         << escape(blockName(BB)) << " -> \"" << escape(F.getName().str())
         << "\"." << escape(blockName(*succ)) << ";\n";
    }
  }

  os << "  }\n";
}

}  // namespace

void dumpCfgDot(llvm::Module &module, llvm::raw_ostream &os) {
  os << "digraph CFG {\n";
  os << "  rankdir = \"TB\";\n";
  os << "  node [fontname = \"Menlo\"];\n";
  for (auto &F : module) {
    dumpFunction(F, os);
  }
  os << "}\n";
}

}  // namespace minic
