//===- ParameterIdentityTest.cpp - CIRGen parameter identity tests ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "clang/AST/ASTConsumer.h"
#include "clang/AST/Decl.h"
#include "clang/CIR/FrontendAction/CIRGenAction.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/MultiplexConsumer.h"
#include "clang/Frontend/TextDiagnosticBuffer.h"
#include "clang/Tooling/Tooling.h"
#include "gtest/gtest.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace clang;

namespace {

// Source cannot express duplicate prototype coordinates. Corrupt the parsed
// declaration immediately before the real CIRGen consumer sees it, exercising
// the production guard without adding a production injection mechanism.
class DuplicateParameterConsumer : public ASTConsumer {
  bool &Mutated;

public:
  explicit DuplicateParameterConsumer(bool &Mutated) : Mutated(Mutated) {}

  bool HandleTopLevelDecl(DeclGroupRef Group) override {
    for (Decl *D : Group) {
      auto *FD = dyn_cast<FunctionDecl>(D);
      if (!FD || FD->getName() != "duplicate_parameters")
        continue;
      EXPECT_EQ(FD->getNumParams(), 2u);
      if (FD->getNumParams() != 2)
        continue;
      ParmVarDecl *First = FD->getParamDecl(0);
      ParmVarDecl *Second = FD->getParamDecl(1);
      EXPECT_EQ(First->getFunctionScopeIndex(), 0u);
      EXPECT_EQ(Second->getFunctionScopeIndex(), 1u);
      Second->setScopeInfo(First->getFunctionScopeDepth(),
                           First->getFunctionScopeIndex());
      Mutated = true;
    }
    return true;
  }
};

class DuplicateParameterAction : public cir::EmitCIRAction {
  TextDiagnosticBuffer &Diagnostics;
  bool &Mutated;

public:
  DuplicateParameterAction(TextDiagnosticBuffer &Diagnostics, bool &Mutated)
      : Diagnostics(Diagnostics), Mutated(Mutated) {}

protected:
  std::unique_ptr<ASTConsumer>
  CreateASTConsumer(CompilerInstance &CI, llvm::StringRef InFile) override {
    CI.getDiagnostics().setClient(&Diagnostics, /*ShouldOwnClient=*/false);
    std::vector<std::unique_ptr<ASTConsumer>> Consumers;
    Consumers.push_back(std::make_unique<DuplicateParameterConsumer>(Mutated));
    Consumers.push_back(cir::CIRGenAction::CreateASTConsumer(CI, InFile));
    return std::make_unique<MultiplexConsumer>(std::move(Consumers));
  }
};

TEST(ParameterIdentityTest, RejectsDuplicateDeclarationCoordinates) {
  TextDiagnosticBuffer Diagnostics;
  bool Mutated = false;
  EXPECT_FALSE(tooling::runToolOnCodeWithArgs(
      std::make_unique<DuplicateParameterAction>(Diagnostics, Mutated),
      "int duplicate_parameters(int first, int second) { return first + second; }",
      {"-target", "x86_64-unknown-linux-gnu", "-std=c++17", "-fclangir",
       "-o", "/dev/null"},
      "parameter-identity.cpp"));
  EXPECT_TRUE(Mutated);
  bool SawDuplicateIdentity = false;
  for (auto I = Diagnostics.err_begin(), E = Diagnostics.err_end(); I != E; ++I)
    if (I->second.find("duplicate parameter declaration identity") !=
        std::string::npos)
      SawDuplicateIdentity = true;
  EXPECT_TRUE(SawDuplicateIdentity);
}

} // namespace
