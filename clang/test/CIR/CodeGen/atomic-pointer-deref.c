// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c17 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c17 -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c17 -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

struct s { int a, b; };
_Atomic(int *) p;
_Atomic(struct s *) q;

int deref(void) { return *p; }
// CIR-LABEL: cir.func{{.*}} @deref
// CIR:         %[[P:.*]] = cir.load {{.*}}align(8) atomic(seq_cst)
// CIR:         cir.load {{.*}}align(4) %[[P]] :
// LLVM-LABEL: @deref
// LLVM:         %[[P:.*]] = load atomic ptr, ptr @p seq_cst, align 8
// LLVM:         load i32, ptr %[[P]], align 4

void store(int i) { p[i] = 1; }
// CIR-LABEL: cir.func{{.*}} @store
// CIR:         cir.load {{.*}}align(8) atomic(seq_cst)
// LLVM-LABEL: @store
// LLVM:         load atomic ptr, ptr @p seq_cst, align 8

int member(void) { return q->b; }
// CIR-LABEL: cir.func{{.*}} @member
// CIR:         cir.load {{.*}}align(8) atomic(seq_cst)
// LLVM-LABEL: @member
// LLVM:         load atomic ptr, ptr @q seq_cst, align 8
