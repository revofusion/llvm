// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -x c++ -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cpp.cir
// RUN: FileCheck --input-file=%t.cpp.cir %s --check-prefix=CIR

struct S { int b : 2; };

// The value is the one the field holds after the store, not the sum.
int add(struct S *s) { return s->b += 2; }

// CIR-LABEL: cir.func{{.*}} @{{.*add.*}}(
// CIR:         %[[SUM:.*]] = cir.add nsw %{{.*}}, %{{.*}} : !s32i
// CIR:         %[[NEW:.*]] = cir.set_bitfield{{.*}}, %[[SUM]] : !s32i){{.*}} -> !s32i
// CIR:         cir.store{{.*}} %[[NEW]],

// LLVM-LABEL: define {{.*}}@add(
// LLVM:         %[[SHL:.*]] = shl i8 %{{.*}}, 6
// LLVM:         ashr i8 %[[SHL]], 6
// LLVM:         store i8
// LLVM:         %[[SHL2:.*]] = shl i8 %{{.*}}, 6
// LLVM:         ashr i8 %[[SHL2]], 6
