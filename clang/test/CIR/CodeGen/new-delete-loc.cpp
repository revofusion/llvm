// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fcxx-exceptions -fexceptions -fclangir -emit-cir -mmlir --mlir-print-debuginfo -mmlir --mlir-print-local-scope %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// The calls and the first write of a new or delete expression have its place,
// not the place of the declaration around it.

typedef __SIZE_TYPE__ size_t;
void *operator new(size_t, void *p) noexcept;
struct A {
  int a;
  ~A();
};
struct B {
  int b;
  ~B() noexcept(false);
};

void f(int *p, int *q, A *a, B *b) {
  int *n = new int(1);
  int r = *p + (new (q) int(), 1);
  delete p;
  delete a;
  delete b;
}
// CHECK-LABEL: cir.func{{.*}} @_Z1fPiS_P1AP1B
// CHECK: cir.call @_Znwm({{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-7]]:12, "{{.*}}new-delete-loc.cpp":[[@LINE-7]]:21])
// CHECK: cir.store align(4) {{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-7]]:17, "{{.*}}new-delete-loc.cpp":[[@LINE-7]]:29])

// Without a destructor there is nothing to clean up.
// CHECK-NOT: cir.cleanup.scope
// CHECK: cir.call @_ZdlPvm({{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-10]]:3, "{{.*}}new-delete-loc.cpp":[[@LINE-10]]:10])

// CHECK: cir.call @_ZN1AD1Ev(
// CHECK: cir.call @_ZdlPvm({{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-12]]:3, "{{.*}}new-delete-loc.cpp":[[@LINE-12]]:10])

// If the destructor throws, the memory is freed as well.
// CHECK: cir.cleanup.scope {
// CHECK:   cir.call @_ZN1BD1Ev(
// CHECK: } cleanup eh {
// CHECK:   cir.call @_ZdlPvm(
// CHECK: }
// CHECK: cir.call @_ZdlPvm({{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-19]]:3, "{{.*}}new-delete-loc.cpp":[[@LINE-19]]:10])

// The builtins that the standard library uses.
void g(int *p) {
  int r = *p + (__builtin_operator_delete(p), 1);
  p = (int *)__builtin_operator_new(4);
}
// CHECK-LABEL: cir.func{{.*}} @_Z1gPi
// CHECK: cir.call @_ZdlPv({{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-4]]:17, "{{.*}}new-delete-loc.cpp":[[@LINE-4]]:44])
// CHECK: cir.call @_Znwm({{.*}} loc(fused["{{.*}}new-delete-loc.cpp":[[@LINE-4]]:14, "{{.*}}new-delete-loc.cpp":[[@LINE-4]]:38])
