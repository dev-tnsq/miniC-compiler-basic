#ifndef MINIC_CODEGEN_H
#define MINIC_CODEGEN_H

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Type.h"

#include "minic/AST.h"
#include "minic/Diagnostics.h"

namespace minic {

/// Runtime state shared by every AST `codegen` method.
struct CodeGenContext {
  llvm::LLVMContext &ctx;
  llvm::Module &module;
  llvm::IRBuilder<> &builder;
  Diagnostics &diags;

  struct VarInfo {
    llvm::Value *ptr = nullptr;  // AllocaInst* or GlobalVariable*
    llvm::Type *elementTy = nullptr;  // pointee type: i32 or [N x i32]
    bool isArray = false;
    bool isArrayParam = false;  // array passed by pointer: ptr is i32** alloca
    bool isGlobal = false;
  };

  struct FunctionInfo {
    llvm::Function *f = nullptr;
    std::vector<bool> paramsIsArray;
  };

  std::map<std::string, VarInfo> vars;
  std::map<std::string, FunctionInfo> functions;

  llvm::Function *currentFunction = nullptr;
  llvm::BasicBlock *entryBlock = nullptr;
  TypeKind currentReturnType = TypeKind::Int;
  bool unreachable = false;  // a terminator was emitted; new code is dead

  CodeGenContext(llvm::LLVMContext &ctx, llvm::Module &module,
                 llvm::IRBuilder<> &builder, Diagnostics &diags)
      : ctx(ctx), module(module), builder(builder), diags(diags) {}

  /// If we are inside dead code after a `ret`, start a fresh (unreachable)
  /// block so the IR stays well-formed.
  void resetIfDead();

  /// Allocate in the function's entry block so the IR stays SSA-friendly.
  llvm::AllocaInst *createEntryAlloca(llvm::Type *ty,
                                      const std::string &name);

  /// A pointer to the variable (scalar i32* or array [N x i32]* / i32*).
  llvm::Value *lookupPtr(const std::string &name) const;
  /// Load an i32 scalar from a pointer.
  llvm::Value *loadScalar(llvm::Value *ptr);
  /// Coerce an i32 (or i1) value into an i1 condition.
  llvm::Value *toBool(llvm::Value *value);
  /// The address of array element `index` for the named array variable.
  llvm::Value *arrayElementPtr(const std::string &name, llvm::Value *index);
  /// Decay an array variable to a pointer to its first element (i32*).
  llvm::Value *arrayDecay(const std::string &name);

  llvm::Type *int32Ty() { return llvm::Type::getInt32Ty(ctx); }
  llvm::Constant *int32Const(int v) {
    return llvm::ConstantInt::get(int32Ty(), v);
  }
};

/// Top-level code generation driver: walks the AST and lowers it to an LLVM
/// module.
class CodeGen {
 public:
  CodeGen(llvm::LLVMContext &ctx, llvm::Module &module, Diagnostics &diags);
  /// Generate all declarations; returns the module (for chaining).
  llvm::Module *generate(Program &program);

 private:
  llvm::LLVMContext &ctx_;
  llvm::Module &module_;
  Diagnostics &diags_;
  llvm::IRBuilder<> builder_;
  CodeGenContext cg_;
};

}  // namespace minic

#endif  // MINIC_CODEGEN_H
