#ifndef MINIC_CFG_DUMP_H
#define MINIC_CFG_DUMP_H

#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"

namespace minic {

/// Emit a Graphviz DOT control-flow graph for every function in the module.
void dumpCfgDot(llvm::Module &module, llvm::raw_ostream &os);

}  // namespace minic

#endif  // MINIC_CFG_DUMP_H
