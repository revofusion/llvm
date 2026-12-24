// RUN: %clang_cc1 -std=gnu11 -triple x86_64-unknown-linux-gnu -w -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s

// Without a prototype, a call of a known function can still be indirect in CIR.
long long before();
// CHECK-LABEL: @calls(
// CHECK: cir.call %{{.*}}ast_call_expr = #cir.call.expr.ast
int calls(void) { return before() < 0; }
long long before() { return -5; }
