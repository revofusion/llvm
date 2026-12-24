// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// The code after `continue` is still in the scope of the object. A goto can
// reach it.

struct D { ~D(); };
void before();
void after();

void f(int n) {
  while (n--) {
    D d;
    if (n & 1)
      goto next;
    before();
    continue;
  next:
    after();
  }
}
// CHECK-LABEL: cir.func{{.*}} @_Z1fi(
// CHECK: cir.while
// CHECK: cir.cleanup.scope {
// CHECK-NOT: } cleanup
// CHECK: cir.call @_Z6beforev(
// CHECK-NOT: } cleanup
// CHECK: cir.continue
// CHECK-NOT: } cleanup
// CHECK: cir.call @_Z5afterv(
// CHECK: } cleanup
// CHECK-NOT: cir.cleanup.scope
// CHECK: cir.return
