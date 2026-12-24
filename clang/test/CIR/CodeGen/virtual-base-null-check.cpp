// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s -check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s -check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s -check-prefix=OGCG

struct A {
  int a;
};
struct B : virtual A {
  int b;
};

// The offset of A is in the vtable of the object, so a null pointer has none.
A *pointer(B *b) { return b; }

// CIR-LABEL: cir.func{{.*}} @_Z7pointerP1B
// CIR: %[[B:.*]] = cir.load{{.*}} : !cir.ptr<!cir.ptr<!rec_B>>, !cir.ptr<!rec_B>
// CIR: %[[NULL:.*]] = cir.const #cir.ptr<null> : !cir.ptr<!rec_B>
// CIR: %[[IS_NULL:.*]] = cir.cmp eq %[[B]], %[[NULL]]
// CIR: %[[A:.*]] = cir.ternary(%[[IS_NULL]], true {
// CIR:   %[[NULL_A:.*]] = cir.const #cir.ptr<null> : !cir.ptr<!rec_B>
// CIR:   cir.yield %[[NULL_A]] : !cir.ptr<!rec_B>
// CIR: }, false {
// CIR:   cir.vtable.get_vptr %[[B]]
// CIR:   cir.yield %{{.*}} : !cir.ptr<!rec_B>
// CIR: })
// CIR: cir.cast bitcast %[[A]] : !cir.ptr<!rec_B> -> !cir.ptr<!rec_A>

// LLVM-LABEL: define{{.*}} ptr @_Z7pointerP1B(
// LLVM: %[[B:.*]] = load ptr, ptr %{{.*}}
// LLVM: %[[IS_NULL:.*]] = icmp eq ptr %[[B]], null
// LLVM: br i1 %[[IS_NULL]], label %[[NULL:.*]], label %[[NOT_NULL:.*]]
// LLVM: [[NULL]]:
// LLVM: br label %[[END:.*]]
// LLVM: [[NOT_NULL]]:
// LLVM: load ptr, ptr %[[B]]
// LLVM: br label %[[END]]
// LLVM: [[END]]:
// LLVM: phi ptr

// OGCG-LABEL: define{{.*}} ptr @_Z7pointerP1B(
// OGCG: %[[B:.*]] = load ptr, ptr %{{.*}}
// OGCG: %[[IS_NULL:.*]] = icmp eq ptr %[[B]], null
// OGCG: br i1 %[[IS_NULL]], label %[[END:.*]], label %[[NOT_NULL:.*]]
// OGCG: [[NOT_NULL]]:
// OGCG: load ptr, ptr %[[B]]
// OGCG: [[END]]:
// OGCG: phi ptr

// A reference is never null.
int member(B &b) { return b.a; }

// CIR-LABEL: cir.func{{.*}} @_Z6memberR1B
// CIR-NOT: cir.ternary
// CIR: cir.return

// LLVM-LABEL: define{{.*}} i32 @_Z6memberR1B(
// LLVM-NOT: icmp eq
// LLVM: ret i32

// OGCG-LABEL: define{{.*}} i32 @_Z6memberR1B(
// OGCG-NOT: icmp eq
// OGCG: ret i32
