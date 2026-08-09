#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"

#include "minic/CfgDump.h"
#include "minic/CodeGen.h"
#include "minic/Diagnostics.h"
#include "minic/Lexer.h"
#include "minic/Parser.h"
#include "minic/SemanticAnalyzer.h"
#include "minic/Token.h"

namespace {

void printUsage(const char *prog) {
  llvm::errs()
      << "Usage: " << prog << " [options] <input.c>\n"
      << "A mini C compiler that lowers MiniC source to LLVM IR and ARM64\n"
      << "assembly.\n\n"
      << "Options:\n"
      << "  --tokens       print the token stream\n"
      << "  --ast          print the AST dump\n"
      << "  --ir           print LLVM IR to stdout (default)\n"
      << "  --optir        print LLVM IR after the O2 optimization pipeline\n"
      << "  --asm          emit ARM64 assembly\n"
      << "  --obj          emit an ARM64 object file\n"
      << "  --cfg          emit a Graphviz DOT control-flow graph\n"
      << "  -o <file>      output file for --asm / --obj / --cfg\n"
      << "  --help         show this help\n";
}

bool readFile(const std::string &path, std::string &out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    llvm::errs() << "minic: cannot open file '" << path << "'\n";
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  out = ss.str();
  return true;
}

std::string stemOf(const std::string &path) {
  size_t slash = path.find_last_of("/\\");
  std::string base =
      slash == std::string::npos ? path : path.substr(slash + 1);
  size_t dot = base.find_last_of('.');
  return dot == std::string::npos ? base : base.substr(0, dot);
}

llvm::ModulePassManager buildOptimizingPasses(llvm::PassBuilder &pb,
                                              llvm::ModuleAnalysisManager &mam) {
  return pb.buildPerModuleDefaultPipeline(llvm::OptimizationLevel::O2);
}

}  // namespace

int main(int argc, char **argv) {
  llvm::InitLLVM X(argc, argv);

  bool showTokens = false;
  bool showAst = false;
  bool showIr = false;
  bool showOptIr = false;
  bool emitAsm = false;
  bool emitObj = false;
  bool emitCfg = false;
  std::string outputPath;
  std::string inputPath;

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--tokens") showTokens = true;
    else if (arg == "--ast") showAst = true;
    else if (arg == "--ir") showIr = true;
    else if (arg == "--optir") showOptIr = true;
    else if (arg == "--asm") emitAsm = true;
    else if (arg == "--obj") emitObj = true;
    else if (arg == "--cfg") emitCfg = true;
    else if (arg == "-o") {
      if (i + 1 < argc) outputPath = argv[++i];
    } else if (arg == "--help" || arg == "-h") {
      printUsage(argv[0]);
      return 0;
    } else if (!arg.empty() && arg[0] == '-') {
      llvm::errs() << "minic: unknown option '" << arg << "'\n";
      printUsage(argv[0]);
      return 1;
    } else {
      inputPath = arg;
    }
  }

  if (inputPath.empty()) {
    printUsage(argv[0]);
    return 1;
  }
  if (!showTokens && !showAst && !showIr && !showOptIr && !emitAsm &&
      !emitObj && !emitCfg) {
    showIr = true;  // default behavior
  }

  std::string source;
  if (!readFile(inputPath, source)) return 1;

  minic::Diagnostics diags;

  // --- Stage 1: lex ---
  minic::Lexer lexer(source, diags);
  std::vector<minic::Token> tokens = lexer.tokenize();
  if (showTokens) {
    for (const auto &t : tokens) {
      llvm::outs() << minic::tokenKindName(t.kind) << " '" << t.lexeme
                   << "' (" << t.line << ":" << t.column << ")\n";
    }
  }
  if (diags.hasErrors()) {
    diags.printAll(llvm::errs());
    return 1;
  }

  // --- Stage 2: parse ---
  minic::Parser parser(tokens, diags);
  auto program = parser.parseProgram();
  if (showAst) {
    program->dump(std::cout, 0);
  }
  if (diags.hasErrors()) {
    diags.printAll(llvm::errs());
    return 1;
  }

  // --- Stage 3: semantic analysis ---
  minic::SemanticAnalyzer analyzer(*program, diags);
  analyzer.analyze();
  diags.printAll(llvm::errs());
  if (diags.hasErrors()) return 1;

  // --- Stage 4: LLVM IR code generation ---
  llvm::LLVMContext context;
  llvm::Module module(stemOf(inputPath), context);
  minic::CodeGen codegen(context, module, diags);
  codegen.generate(*program);

  std::string verifyErr;
  if (llvm::verifyModule(module, &llvm::errs())) {
    llvm::errs() << "minic: internal error: LLVM IR failed verification\n";
    return 1;
  }

  if (showIr) module.print(llvm::outs(), nullptr);

  // --- Stage 5: optimization ---
  if (showOptIr || emitAsm || emitObj) {
    llvm::LoopAnalysisManager LAM;
    llvm::FunctionAnalysisManager FAM;
    llvm::CGSCCAnalysisManager CGAM;
    llvm::ModuleAnalysisManager MAM;

    llvm::PassBuilder PB;
    PB.registerModuleAnalyses(MAM);
    PB.registerCGSCCAnalyses(CGAM);
    PB.registerFunctionAnalyses(FAM);
    PB.registerLoopAnalyses(LAM);
    PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);

    llvm::ModulePassManager MPM = buildOptimizingPasses(PB, MAM);
    MPM.run(module, MAM);

    if (showOptIr) module.print(llvm::outs(), nullptr);
  }

  // --- CFG visualization ---
  if (emitCfg) {
    std::error_code ec;
    std::string path = outputPath.empty() ? (stemOf(inputPath) + ".dot")
                                          : outputPath;
    llvm::raw_fd_ostream out(path, ec, llvm::sys::fs::OF_Text);
    if (ec) {
      llvm::errs() << "minic: cannot open output file '" << path << "'\n";
      return 1;
    }
    minic::dumpCfgDot(module, out);
    llvm::errs() << "minic: wrote CFG to '" << path << "'\n";
  }

  // --- ARM64 backend via the LLVM target machine ---
  if (emitAsm || emitObj) {
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    std::string triple = llvm::sys::getDefaultTargetTriple();
    llvm::Triple tripleObj(triple);
    std::string err;
    const llvm::Target *target =
        llvm::TargetRegistry::lookupTarget(tripleObj, err);
    if (!target) {
      llvm::errs() << "minic: " << err << "\n";
      return 1;
    }

    llvm::TargetOptions targetOptions;
    std::unique_ptr<llvm::TargetMachine> tm(
        target->createTargetMachine(tripleObj, llvm::sys::getHostCPUName(), "",
                                    targetOptions, std::nullopt, std::nullopt,
                                    llvm::CodeGenOptLevel::Default));

    // Give the module a real data layout so Darwin symbol mangling
    // (the `_` prefix) is applied when emitting machine code.
    module.setTargetTriple(tripleObj);
    module.setDataLayout(tm->createDataLayout());

    std::string path = outputPath;
    if (path.empty()) {
      path = stemOf(inputPath) + (emitAsm ? ".s" : ".o");
    }
    std::error_code ec;
    llvm::raw_fd_ostream out(path, ec, llvm::sys::fs::OF_Text);
    if (ec) {
      llvm::errs() << "minic: cannot open output file '" << path << "'\n";
      return 1;
    }

    llvm::CodeGenFileType fileType =
        emitAsm ? llvm::CodeGenFileType::AssemblyFile
                : llvm::CodeGenFileType::ObjectFile;
    llvm::legacy::PassManager PM;
    if (tm->addPassesToEmitFile(PM, out, nullptr, fileType)) {
      llvm::errs() << "minic: target machine cannot emit this file type\n";
      return 1;
    }

    PM.run(module);

    llvm::errs() << "minic: wrote " << (emitAsm ? "assembly" : "object")
                 << " to '" << path << "'\n";
  }

  return 0;
}
