// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c17 -fclangir -emit-cir %s -o - | FileCheck %s

// A compound literal belongs to the enclosing block (C17 6.5.2.5p5), not to the
// operand that contains it.
int conditional(int c) {
  int *p = c ? &(int){1} : &(int){2};
  return *p;
}
// CHECK-LABEL: cir.func{{.*}} @conditional
// CHECK-DAG: cir.alloca ".compoundliteral"
// CHECK-DAG: cir.alloca ".compoundliteral"
// CHECK: cir.ternary
// CHECK-NOT: cir.alloca
// CHECK: cir.return

int logical(int c, int d) {
  int *p = 0;
  c && (d || (p = &(int){1}));
  return p ? *p : 0;
}
// CHECK-LABEL: cir.func{{.*}} @logical
// CHECK: cir.alloca ".compoundliteral"
// CHECK: cir.ternary
// CHECK-NOT: cir.alloca
// CHECK: cir.return

// The blocks of a loop body and of a statement expression end theirs.
int blocks(int c) {
  int s = 0;
  while (c--) {
    int *p = c ? &(int){3} : &s;
    s += *p + (c ? ({ int *q = &(int){4}; *q; }) : 0);
  }
  return s;
}
// CHECK-LABEL: cir.func{{.*}} @blocks
// CHECK-NOT: ".compoundliteral"
// CHECK: cir.while
// CHECK: } do {
// CHECK: cir.scope
// CHECK: cir.alloca ".compoundliteral"
// CHECK: cir.ternary
// CHECK: cir.ternary
// CHECK: cir.scope
// CHECK: cir.alloca ".compoundliteral"
