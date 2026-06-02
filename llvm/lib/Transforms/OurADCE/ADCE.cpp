#include "llvm/ADT/Statistic.h"
#include "llvm/IR/Function.h"
#include "llvm/Pass.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include <unordered_map>
#include <vector>

using namespace llvm;

namespace {

    struct ADCE : public FunctionPass {
        static char ID;
        ADCE() : FunctionPass(ID) {}

        bool runOnFunction(Function &F) override {
            std::unordered_map<Value *, bool> Variables; // koje su promenljive koriste a koje ne
            std::unordered_map<Value *, Value *> VariablesMap; // mapira load instrukcije
            std::vector<Instruction *> InstructionsToRemove;
            std::vector<Instruction *> Worklist; // koje instrukcije treba da se obrade
            bool Modified = false;
            bool Changed;

            // Mapiranje Load instrukcija (povezivanje load-a sa njegovim pointerom)
            for (BasicBlock &BB : F) {
                for (Instruction &I : BB) {
                    if (isa<LoadInst>(&I)) {
                        VariablesMap[&I] = I.getOperand(0); // %x = load i32, i32* %a | %x -> %a
                    }
                }
            }


            do {
                Changed = false;

                // pronalaženje roots instrukcija + oživljavanje Store-ova
                for (BasicBlock &BB : F) {
                    for (Instruction &I : BB) {
                        // Ako je instrukcija već procesuirana i živa, preskačemo je
                        if (Variables[&I]) continue;

                        // Instrukcije sa sporednim efektima (pozivi funkcija, return, terminatori) se ne uklanjaju
                        if (isa<CallInst>(&I) || isa<ReturnInst>(&I) || I.isTerminator()) {
                            Variables[&I] = true;
                            Worklist.push_back(&I);
                            Changed = true;
                        }

                        // store i32 10, i32* %a
                        // ako se %a koristi onda se store instrukcija ne uklanja
                        if (isa<StoreInst>(&I)) {
                            Value *PtrOp = I.getOperand(1);
                            if (Variables[PtrOp]) {
                                Variables[&I] = true;
                                Worklist.push_back(&I);
                                Changed = true;
                            }
                        }
                    }
                }

                // Propagacija živosti unazad kroz Worklist
                while (!Worklist.empty()) {
                    Instruction *I = Worklist.back();
                    Worklist.pop_back();

                    // Specifičan tretman za StoreInst (oživljava i vrednost i lokaciju/pointer)
                    if (isa<StoreInst>(I)) {
                        Value *ValOp = I->getOperand(0);
                        Value *PtrOp = I->getOperand(1);

                        // ako je vrednost koja se dodeljuje store instrukcijom isto neka instrukcija onda je i ona korisna
                        // %x = add i32 1, 2
                        // store i32 %x, i32* %a
                        if (Instruction *OpIns = dyn_cast<Instruction>(ValOp)) {
                            if (!Variables[OpIns]) {
                                Variables[OpIns] = true;
                                Worklist.push_back(OpIns);
                                Changed = true;
                            }
                        }
                        // proverava se da li je i sam pointer/ ono gde smestamo dobijeno nekom instrukcijom i ako jeste onda je i on koristan
                        if (Instruction *OpIns = dyn_cast<Instruction>(PtrOp)) {
                            if (!Variables[OpIns]) {
                                Variables[OpIns] = true;
                                Worklist.push_back(OpIns);
                                Changed = true;
                            }
                        }
                    }
                    // Tretman za sve ostale instrukcije i njihove operande
                    else {
                        for (size_t i = 0; i < I->getNumOperands(); i++) {
                            Value *Operand = I->getOperand(i);
                            // proverava se za svaki operand da li je dobijen kao rezultat neke instrukcije, ako jeste te instrukcije su nam korisne
                            if (Instruction *OpIns = dyn_cast<Instruction>(Operand)) {
                                if (!Variables[OpIns]) {
                                    Variables[OpIns] = true;
                                    Worklist.push_back(OpIns);
                                    Changed = true;
                                }
                            }

                            // Proveravamo da li je operand load instrukcija (odnosno da li postoji u VariablesMap).
                            //Ako jeste, preko mape pronalazimo pointer iz kog taj load čita.
                            //Zatim proveravamo da li je taj pointer rezultat neke druge instrukcije. Ako jeste, označavamo i tu instrukciju kao živu
                            if (VariablesMap.find(Operand) != VariablesMap.end()) {
                                if (Instruction *OpIns = dyn_cast<Instruction>(VariablesMap[Operand])) {
                                    if (!Variables[OpIns]) {
                                        Variables[OpIns] = true;
                                        Worklist.push_back(OpIns);
                                        Changed = true;
                                    }
                                }
                            }
                        }
                    }
                }

            } while (Changed); // Ponavljaj sve dok pronalazimo nove žive instrukcije

            // Identifikacija instrukcija za brisanje (sve što nije označeno kao živo)
            for (BasicBlock &BB : F) {
                for (Instruction &I : BB) {
                    // Preskačemo terminatore i pozive funkcija da ne oštetimo strukturu koda
                    // Takođe preskačemo AllocaInst (alokacije na steku) radi očuvanja memorijskog prostora
                    if (!Variables[&I] && !I.isTerminator() && !isa<CallInst>(&I) && !isa<AllocaInst>(&I)) {
                        InstructionsToRemove.push_back(&I);
                    }
                }
            }

            // uklanjanje mrtvih instrukcija iz LLVM IR-a
            if (!InstructionsToRemove.empty()) {
                Modified = true;
            }

            for (Instruction *Instr : InstructionsToRemove) {
                Instr->eraseFromParent();
            }

            // Vraćamo true ako je napravljena bilo kakva izmena u funkciji, inače false
            return Modified;
        }
    };
}

char ADCE::ID = 0;
static RegisterPass<ADCE> X("adce-pass", "Agressive dead code elimination",
                             false /* Only looks at CFG */,
                             false /* Analysis Pass */);