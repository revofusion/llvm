// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

// A cast can be the only place that names a variable array type. It has to
// compute the length of a row.

int row(int n, void *q) { return ((int (*)[n])q)[1][0]; }

// CIR-LABEL: cir.func {{.*}} @row
// CIR:         %[[N:.*]] = cir.load {{.*}} : !cir.ptr<!s32i>, !s32i
// CIR:         %[[LEN:.*]] = cir.cast integral %[[N]] : !s32i -> !u64i
// CIR:         cir.mul {{.*}}%[[LEN]]

// LLVM-LABEL: define {{.*}} i32 @row(
// LLVM:         %[[N:.*]] = load i32, ptr
// LLVM:         %[[LEN:.*]] = {{[sz]}}ext i32 %[[N]] to i64
// LLVM:         mul nsw i64 {{.*}}%[[LEN]]

int *start(int n, void *q) { return *(int (*)[n])q; }

// CIR-LABEL: cir.func {{.*}} @start
// CIR:         %[[N2:.*]] = cir.load {{.*}} : !cir.ptr<!s32i>, !s32i
// CIR:         cir.cast integral %[[N2]] : !s32i -> !u64i
// LLVM-LABEL: define {{.*}} ptr @start(
