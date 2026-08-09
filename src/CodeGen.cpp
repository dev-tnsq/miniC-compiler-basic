#include "minic/CodeGen.h"

#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Verifier.h"

namespace minic {

// ===========================================================================
// CodeGenContext helpers
// ===========================================================================

void CodeGenContext::resetIfDead() {
  if (!unreachable) return;
  llvm::BasicBlock *bb = llvm::BasicBlock::Create(ctx, "dead", currentFunction);
  builder.SetInsertPoint(bb);
  unreachable = false;
}

llvm::Value *CodeGenContext::lookupPtr(const std::string &name) const {
  auto it = vars.find(name);
  if (it == vars.end()) return nullptr;
  return it->second.ptr;
}

llvm::Value *CodeGenContext::loadScalar(llvm::Value *ptr) {
  return builder.CreateLoad(int32Ty(), ptr);
}

llvm::Value *CodeGenContext::toBool(llvm::Value *value) {
  if (value->getType()->isIntegerTy(1)) return value;
  return builder.CreateICmpNE(value, int32Const(0));
}

llvm::Value *CodeGenContext::arrayElementPtr(const std::string &name,
                                             llvm::Value *index) {
  auto it = vars.find(name);
  if (it == vars.end()) {
    diags.error("undefined variable '" + name + "'");
    return nullptr;
  }
  const VarInfo &vi = it->second;
  if (!vi.isArray) {
    diags.error("variable '" + name + "' is not an array");
    return nullptr;
  }
  if (vi.isArrayParam) {
    // ptr is an alloca of i32*; load the passed pointer, then index it.
    llvm::Value *pp = builder.CreateLoad(builder.getPtrTy(), vi.ptr);
    return builder.CreateGEP(int32Ty(), pp, {index});
  }
  llvm::Value *zero = int32Const(0);
  return builder.CreateGEP(vi.elementTy, vi.ptr, {zero, index});
}

llvm::Value *CodeGenContext::arrayDecay(const std::string &name) {
  auto it = vars.find(name);
  if (it == vars.end()) {
    diags.error("undefined variable '" + name + "'");
    return nullptr;
  }
  const VarInfo &vi = it->second;
  if (vi.isArrayParam) {
    return builder.CreateLoad(builder.getPtrTy(), vi.ptr);
  }
  llvm::Value *zero = int32Const(0);
  return builder.CreateGEP(vi.elementTy, vi.ptr, {zero, zero});
}

llvm::AllocaInst *CodeGenContext::createEntryAlloca(llvm::Type *ty,
                                                    const std::string &name) {
  llvm::IRBuilder<>::InsertPoint save = builder.saveIP();
  llvm::BasicBlock &entry = currentFunction->getEntryBlock();
  if (llvm::Instruction *term = entry.getTerminator()) {
    builder.SetInsertPoint(term);
  } else {
    builder.SetInsertPoint(&entry);
  }
  llvm::AllocaInst *alloca = builder.CreateAlloca(ty, nullptr, name);
  builder.restoreIP(save);
  return alloca;
}

// ===========================================================================
// Declarations
// ===========================================================================

void GlobalVarDecl::codegen(CodeGenContext &cg) const {
  llvm::Type *ty = cg.int32Ty();
  if (isArray) {
    ty = llvm::ArrayType::get(cg.int32Ty(), static_cast<uint64_t>(arraySize));
  }
  llvm::Constant *init = isArray
                             ? llvm::ConstantAggregateZero::get(ty)
                             : cg.int32Const(hasInit ? initValue : 0);
  auto *g = new llvm::GlobalVariable(cg.module, ty, /*isConstant=*/false,
                                     llvm::GlobalValue::ExternalLinkage, init,
                                     name);
  CodeGenContext::VarInfo vi;
  vi.ptr = g;
  vi.isArray = isArray;
  vi.isGlobal = true;
  vi.elementTy = ty;
  cg.vars[name] = vi;
}

void FunctionDecl::codegen(CodeGenContext &cg) const {
  llvm::Type *retTy =
      type.kind == TypeKind::Void ? cg.builder.getVoidTy() : cg.int32Ty();
  std::vector<llvm::Type *> paramTys;
  std::vector<bool> paramIsArray;
  for (const auto &p : params) {
    paramIsArray.push_back(p.isArray);
    if (p.isArray) {
      paramTys.push_back(cg.builder.getPtrTy());
    } else {
      paramTys.push_back(cg.int32Ty());
    }
  }
  llvm::FunctionType *ft = llvm::FunctionType::get(retTy, paramTys, false);
  llvm::Function *F = llvm::Function::Create(
      ft, llvm::GlobalValue::ExternalLinkage, name, &cg.module);

  size_t i = 0;
  for (auto &arg : F->args()) {
    if (i < params.size()) arg.setName(params[i].name);
    ++i;
  }

  CodeGenContext::FunctionInfo info;
  info.f = F;
  info.paramsIsArray = paramIsArray;
  cg.functions[name] = info;
  cg.currentFunction = F;
  cg.currentReturnType = type.kind;
  cg.unreachable = false;

  llvm::BasicBlock *entry = llvm::BasicBlock::Create(cg.ctx, "entry", F);
  cg.entryBlock = entry;
  cg.builder.SetInsertPoint(entry);

  std::vector<llvm::Value *> args;
  for (auto &arg : F->args()) args.push_back(&arg);

  for (size_t j = 0; j < params.size(); ++j) {
    const Param &p = params[j];
    CodeGenContext::VarInfo vi;
    if (p.isArray) {
      // Store the incoming i32* into an alloca so the parameter can be
      // reassigned the same way locals are.
      llvm::AllocaInst *slot = cg.createEntryAlloca(cg.builder.getPtrTy(),
                                                    p.name);
      cg.builder.CreateStore(args[j], slot);
      vi.ptr = slot;
      vi.isArray = true;
      vi.isArrayParam = true;
      vi.elementTy = cg.int32Ty();
    } else {
      llvm::AllocaInst *slot = cg.createEntryAlloca(cg.int32Ty(), p.name);
      cg.builder.CreateStore(args[j], slot);
      vi.ptr = slot;
      vi.isArray = false;
      vi.elementTy = cg.int32Ty();
    }
    cg.vars[p.name] = vi;
  }

  if (body) body->codegen(cg);

  if (!cg.builder.GetInsertBlock()->getTerminator()) {
    if (type.kind == TypeKind::Void) {
      cg.builder.CreateRetVoid();
    } else {
      cg.builder.CreateRet(cg.int32Const(0));
    }
  }
}

llvm::Value *Program::codegen(CodeGenContext &cg) const {
  for (const auto &decl : decls) {
    decl->codegen(cg);
  }
  return nullptr;
}

// ===========================================================================
// Statements
// ===========================================================================

void ExprStmt::codegen(CodeGenContext &cg) const {
  cg.resetIfDead();
  if (expr) expr->codegen(cg);
}

void CompoundStmt::codegen(CodeGenContext &cg) const {
  for (const auto &stmt : stmts) {
    cg.resetIfDead();
    stmt->codegen(cg);
  }
}

void LocalDeclStmt::codegen(CodeGenContext &cg) const {
  cg.resetIfDead();
  CodeGenContext::VarInfo vi;
  if (isArray) {
    llvm::Type *arrTy = llvm::ArrayType::get(cg.int32Ty(),
                                             static_cast<uint64_t>(arraySize));
    llvm::AllocaInst *alloca = cg.createEntryAlloca(arrTy, name);
    vi.ptr = alloca;
    vi.isArray = true;
    vi.elementTy = arrTy;
  } else {
    llvm::AllocaInst *alloca = cg.createEntryAlloca(cg.int32Ty(), name);
    if (hasInit) cg.builder.CreateStore(cg.int32Const(initValue), alloca);
    vi.ptr = alloca;
    vi.isArray = false;
    vi.elementTy = cg.int32Ty();
  }
  cg.vars[name] = vi;
}

void IfStmt::codegen(CodeGenContext &cg) const {
  cg.resetIfDead();
  llvm::Value *condV = cond->codegen(cg);
  llvm::Value *condI1 = cg.toBool(condV);

  llvm::Function *F = cg.currentFunction;
  llvm::BasicBlock *thenBB = llvm::BasicBlock::Create(cg.ctx, "then", F);
  llvm::BasicBlock *elseBB = llvm::BasicBlock::Create(cg.ctx, "else", F);
  llvm::BasicBlock *mergeBB = llvm::BasicBlock::Create(cg.ctx, "ifend", F);

  cg.builder.CreateCondBr(condI1, thenBB, elseBB);

  cg.builder.SetInsertPoint(thenBB);
  cg.unreachable = false;
  if (thenStmt) thenStmt->codegen(cg);
  if (!cg.builder.GetInsertBlock()->getTerminator()) {
    cg.builder.CreateBr(mergeBB);
  }

  cg.builder.SetInsertPoint(elseBB);
  cg.unreachable = false;
  if (elseStmt) elseStmt->codegen(cg);
  if (!cg.builder.GetInsertBlock()->getTerminator()) {
    cg.builder.CreateBr(mergeBB);
  }

  cg.builder.SetInsertPoint(mergeBB);
  cg.unreachable = false;
}

void WhileStmt::codegen(CodeGenContext &cg) const {
  cg.resetIfDead();
  llvm::Function *F = cg.currentFunction;
  llvm::BasicBlock *condBB = llvm::BasicBlock::Create(cg.ctx, "while.cond", F);
  llvm::BasicBlock *bodyBB = llvm::BasicBlock::Create(cg.ctx, "while.body", F);
  llvm::BasicBlock *endBB = llvm::BasicBlock::Create(cg.ctx, "while.end", F);

  cg.builder.CreateBr(condBB);

  cg.builder.SetInsertPoint(condBB);
  cg.unreachable = false;
  llvm::Value *condV = cond->codegen(cg);
  cg.builder.CreateCondBr(cg.toBool(condV), bodyBB, endBB);

  cg.builder.SetInsertPoint(bodyBB);
  cg.unreachable = false;
  if (body) body->codegen(cg);
  if (!cg.builder.GetInsertBlock()->getTerminator()) {
    cg.builder.CreateBr(condBB);
  }

  cg.builder.SetInsertPoint(endBB);
  cg.unreachable = false;
}

void ReturnStmt::codegen(CodeGenContext &cg) const {
  cg.resetIfDead();
  if (!value) {
    if (cg.currentReturnType == TypeKind::Void) {
      cg.builder.CreateRetVoid();
    } else {
      cg.builder.CreateRet(cg.int32Const(0));
    }
  } else {
    cg.builder.CreateRet(value->codegen(cg));
  }
  cg.unreachable = true;
}

// ===========================================================================
// Expressions
// ===========================================================================

llvm::Value *LiteralExpr::codegen(CodeGenContext &cg) const {
  return cg.int32Const(static_cast<int>(value));
}

llvm::Value *IdentExpr::codegen(CodeGenContext &cg) const {
  llvm::Value *ptr = cg.lookupPtr(name);
  if (!ptr) {
    cg.diags.error("undefined variable '" + name + "'");
    return cg.int32Const(0);
  }
  auto it = cg.vars.find(name);
  if (it->second.isArray) {
    cg.diags.error("array '" + name + "' used as a scalar value");
    return cg.int32Const(0);
  }
  return cg.loadScalar(ptr);
}

llvm::Value *ArrayExpr::codegen(CodeGenContext &cg) const {
  llvm::Value *idx = index->codegen(cg);
  llvm::Value *el = cg.arrayElementPtr(name, idx);
  if (!el) return cg.int32Const(0);
  return cg.loadScalar(el);
}

llvm::Value *CallExpr::codegen(CodeGenContext &cg) const {
  auto fit = cg.functions.find(callee);
  if (fit == cg.functions.end()) {
    cg.diags.error("call to undefined function '" + callee + "'");
    return cg.int32Const(0);
  }
  const CodeGenContext::FunctionInfo &info = fit->second;
  std::vector<llvm::Value *> argVals;
  for (size_t i = 0; i < args.size(); ++i) {
    if (i < info.paramsIsArray.size() && info.paramsIsArray[i] &&
        args[i]->kind == NodeKind::IdentExpr) {
      argVals.push_back(
          cg.arrayDecay(static_cast<const IdentExpr *>(args[i].get())->name));
    } else {
      argVals.push_back(args[i]->codegen(cg));
    }
  }
  return cg.builder.CreateCall(info.f, argVals);
}

llvm::Value *UnaryExpr::codegen(CodeGenContext &cg) const {
  llvm::Value *v = operand->codegen(cg);

  if (op == "+") return v;
  if (op == "-") return cg.builder.CreateNeg(v);
  if (op == "!") {
    llvm::Value *b = cg.toBool(v);
    llvm::Value *notb = cg.builder.CreateNot(b);
    return cg.builder.CreateZExt(notb, cg.int32Ty());
  }
  if (op == "++" || op == "--") {
    if (operand->kind != NodeKind::IdentExpr) {
      cg.diags.error("'" + op + "' requires a variable operand");
      return v;
    }
    std::string name = static_cast<const IdentExpr *>(operand.get())->name;
    llvm::Value *ptr = cg.lookupPtr(name);
    if (!ptr) {
      cg.diags.error("undefined variable '" + name + "'");
      return v;
    }
    llvm::Value *cur = cg.loadScalar(ptr);
    llvm::Value *next = (op == "++")
                            ? cg.builder.CreateAdd(cur, cg.int32Const(1))
                            : cg.builder.CreateSub(cur, cg.int32Const(1));
    cg.builder.CreateStore(next, ptr);
    return cur;  // post-increment: result is the old value
  }
  return v;
}

llvm::Value *BinaryExpr::codegen(CodeGenContext &cg) const {
  llvm::Value *l = lhs->codegen(cg);
  llvm::Value *r = rhs->codegen(cg);

  if (op == "+") return cg.builder.CreateAdd(l, r);
  if (op == "-") return cg.builder.CreateSub(l, r);
  if (op == "*") return cg.builder.CreateMul(l, r);
  if (op == "/") return cg.builder.CreateSDiv(l, r);
  if (op == "%") return cg.builder.CreateSRem(l, r);
  if (op == "and") return cg.builder.CreateAnd(l, r);
  if (op == "or") return cg.builder.CreateOr(l, r);

  llvm::CmpInst::Predicate pred;
  if (op == ">") pred = llvm::CmpInst::ICMP_SGT;
  else if (op == ">=") pred = llvm::CmpInst::ICMP_SGE;
  else if (op == "<") pred = llvm::CmpInst::ICMP_SLT;
  else if (op == "<=") pred = llvm::CmpInst::ICMP_SLE;
  else if (op == "==") pred = llvm::CmpInst::ICMP_EQ;
  else if (op == "!=") pred = llvm::CmpInst::ICMP_NE;
  else return cg.int32Const(0);

  llvm::Value *c = cg.builder.CreateICmp(pred, l, r);
  return cg.builder.CreateZExt(c, cg.int32Ty());
}

llvm::Value *AssignExpr::codegen(CodeGenContext &cg) const {
  llvm::Value *ptr = cg.lookupPtr(name);
  if (!ptr) {
    cg.diags.error("undefined variable '" + name + "'");
    return cg.int32Const(0);
  }
  llvm::Value *v = value->codegen(cg);
  cg.builder.CreateStore(v, ptr);
  return v;
}

llvm::Value *ArrayAssignExpr::codegen(CodeGenContext &cg) const {
  llvm::Value *idx = index->codegen(cg);
  llvm::Value *el = cg.arrayElementPtr(name, idx);
  if (!el) return cg.int32Const(0);
  llvm::Value *v = value->codegen(cg);
  cg.builder.CreateStore(v, el);
  return v;
}

// ===========================================================================
// CodeGen driver
// ===========================================================================

CodeGen::CodeGen(llvm::LLVMContext &ctx, llvm::Module &module,
                 Diagnostics &diags)
    : ctx_(ctx), module_(module), diags_(diags), builder_(ctx),
      cg_(ctx_, module_, builder_, diags_) {}

llvm::Module *CodeGen::generate(Program &program) {
  for (const auto &decl : program.decls) {
    decl->codegen(cg_);
  }
  return &module_;
}

}  // namespace minic
