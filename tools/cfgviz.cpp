#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/raw_ostream.h"

#include "minic/CfgDump.h"
#include "minic/CodeGen.h"
#include "minic/Diagnostics.h"
#include "minic/Lexer.h"
#include "minic/Parser.h"
#include "minic/SemanticAnalyzer.h"

namespace {

bool readFile(const std::string &path, std::string &out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  out = ss.str();
  return true;
}

}  // namespace

// Visualizes the control-flow graph of a MiniC program as Graphviz DOT.
//   cfgviz input.c [-o out.dot] [--png]
// Run the resulting DOT through `dot -Tpng` to render it.
int main(int argc, char **argv) {
  llvm::InitLLVM X(argc, argv);

  std::string inputPath;
  std::string outputPath;
  bool toPng = false;

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "-o" && i + 1 < argc) outputPath = argv[++i];
    else if (arg == "--png") toPng = true;
    else inputPath = arg;
  }

  if (inputPath.empty()) {
    llvm::errs() << "Usage: cfgviz input.c [-o out.dot] [--png]\n";
    return 1;
  }

  std::string source;
  if (!readFile(inputPath, source)) {
    llvm::errs() << "cfgviz: cannot open '" << inputPath << "'\n";
    return 1;
  }

  minic::Diagnostics diags;
  minic::Lexer lexer(source, diags);
  std::vector<minic::Token> tokens = lexer.tokenize();
  if (diags.hasErrors()) {
    diags.printAll(llvm::errs());
    return 1;
  }

  minic::Parser parser(tokens, diags);
  auto program = parser.parseProgram();
  if (diags.hasErrors()) {
    diags.printAll(llvm::errs());
    return 1;
  }

  minic::SemanticAnalyzer analyzer(*program, diags);
  analyzer.analyze();
  diags.printAll(llvm::errs());
  if (diags.hasErrors()) return 1;

  llvm::LLVMContext context;
  llvm::Module module("cfg", context);
  minic::CodeGen codegen(context, module, diags);
  codegen.generate(*program);

  if (outputPath.empty()) {
    minic::dumpCfgDot(module, llvm::outs());
    return 0;
  }

  std::error_code ec;
  llvm::raw_fd_ostream out(outputPath, ec, llvm::sys::fs::OF_Text);
  if (ec) {
    llvm::errs() << "cfgviz: cannot write '" << outputPath << "'\n";
    return 1;
  }
  minic::dumpCfgDot(module, out);
  llvm::errs() << "cfgviz: wrote '" << outputPath << "'\n";

  if (toPng) {
    std::string pngPath = outputPath;
    size_t dot = pngPath.find_last_of('.');
    pngPath = dot == std::string::npos ? pngPath + ".png"
                                       : pngPath.substr(0, dot) + ".png";
    int rc = std::system(("dot -Tpng \"" + outputPath + "\" -o \"" + pngPath +
                          "\"")
                             .c_str());
    if (rc == 0) llvm::errs() << "cfgviz: rendered '" << pngPath << "'\n";
  }

  return 0;
}
