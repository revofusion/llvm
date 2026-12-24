//===- Unsequenced.h - Unsequenced scalar accesses --------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_SEMA_UNSEQUENCED_H
#define LLVM_CLANG_SEMA_UNSEQUENCED_H

#include "llvm/ADT/STLFunctionalExtras.h"

namespace clang {
class Expr;
class Sema;

/// Like CheckUnsequencedOperations, but report pairs independently of diagnostic
/// policy. Only inspect operands evaluated unconditionally with E; a caller
/// emitting code checks conditional operands in their own execution regions.
void forEachUnsequencedAccess(
    Sema &S, const Expr *E,
    llvm::function_ref<void(const Expr *, const Expr *)> Report);
} // namespace clang

#endif
