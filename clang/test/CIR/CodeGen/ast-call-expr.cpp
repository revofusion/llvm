// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -fclangir-aeneas-metadata -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s
// RUN: cir-opt %t.cir -o - | FileCheck %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -fclangir-aeneas-metadata -emit-cir-flat %s -o - | FileCheck %s --check-prefix=FLAT
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=OFF
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -fclangir-aeneas-metadata -emit-llvm %s -o - | FileCheck %s --check-prefix=LLVM

// An indirect call carries the expression it comes from. Consumers read the
// source type of the callee there, which CIR types don't preserve.
// OFF-NOT: ast_call_expr
// LLVM-NOT: ast_call_expr

typedef int (*Fn)(int);
struct S {
  int method(int);
  virtual int dispatched(int);
};
Fn next(int);

extern "C" {
// CHECK-LABEL: @pointer(
// CHECK: cir.call %{{.*}}ast_call_expr = #cir.call.expr.ast
int pointer(Fn f) { return f(1); }

// The first call names its callee, the second one calls the result.
// CHECK-LABEL: @chained(
// CHECK: cir.call @_Z4nexti(
// CHECK-NOT: ast_call_expr
// CHECK: cir.call %{{.*}}ast_call_expr = #cir.call.expr.ast
int chained() { return next(1)(2); }

// CHECK-LABEL: @member(
// CHECK: cir.call %{{.*}}ast_call_expr = #cir.call.expr.ast
int member(S &s, int (S::*m)(int)) { return (s.*m)(1); }

// CHECK-LABEL: @virtual_call(
// CHECK: cir.call %{{.*}}ast_call_expr = #cir.call.expr.ast
int virtual_call(S &s) { return s.dispatched(1); }

// CHECK-LABEL: @tail(
// CHECK: cir.call %{{.*}}ast_call_expr = #cir.call.expr.ast
// CHECK: cir.return
int tail(Fn f, int x) { [[clang::musttail]] return f(x); }
}

struct Guard {
  Fn f;
  ~Guard() noexcept(false) { f(1); }
};

// Lowering of exceptions replaces a call that can unwind into a cleanup.
// FLAT-LABEL: @unwinds(
// FLAT: cir.try_call %{{.*}}ast_call_expr = #cir.call.expr.ast
extern "C" int unwinds(Fn f) { Guard g{f}; return f(2); }
