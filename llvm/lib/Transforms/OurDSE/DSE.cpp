#include "llvm/Pass.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/IR/Operator.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include <unordered_map>
#include <vector>

using namespace llvm;

namespace {
struct OurDeadStoreEliminationPass : public FunctionPass {


  std::unordered_map<Value *, StoreInst *> TrackedPointers;


  std::vector<Instruction *> InstructionsToRemove;
  bool InstructionRemoved;

  static char ID;
  OurDeadStoreEliminationPass() : FunctionPass(ID) {}


  void handleMemoryRead(Value *Pointer) {

    TrackedPointers.erase(Pointer);
  }

  void eliminateDeadStores(Function &F) {
    InstructionsToRemove.clear();


    for (BasicBlock &BB : F) {
      TrackedPointers.clear();


      for (auto RI = BB.rbegin(), RE = BB.rend(); RI != RE; ++RI) {
        Instruction &I = *RI;


        if (auto *SI = dyn_cast<StoreInst>(&I)) {
          Value *Ptr = SI->getPointerOperand();


          if (TrackedPointers.find(Ptr) != TrackedPointers.end()) {

            InstructionsToRemove.push_back(SI);
          } else {
            TrackedPointers[Ptr] = SI;
          }
        }


        else if (auto *LI = dyn_cast<LoadInst>(&I)) {
          Value *ReadPtr = LI->getPointerOperand();
          handleMemoryRead(ReadPtr);
        }


        else {
          if (I.mayReadFromMemory() || I.mayWriteToMemory()) {

            TrackedPointers.clear();
          }
        }
      }
    }


    if (!InstructionsToRemove.empty()) {
      InstructionRemoved = true;
    }


    for (Instruction *Instr : InstructionsToRemove) {
      Instr->eraseFromParent();
    }
  }

  bool runOnFunction(Function &F) override {

    do {
      InstructionRemoved = false;
      eliminateDeadStores(F);
    } while (InstructionRemoved);


    return InstructionRemoved;
  }
};
}

char OurDeadStoreEliminationPass::ID = 0;
static RegisterPass<OurDeadStoreEliminationPass> X("dse-pass", "Our simple dead store elimination",
                                              false ,
                                              false );