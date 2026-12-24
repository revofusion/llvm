// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -mmlir --mlir-print-ir-before=cir-lowering-prepare %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=BEFORE
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o - | FileCheck %s --check-prefixes=LLVM,CIRLLVM
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o - | FileCheck %s --check-prefix=LLVM

// The destructor of a temporary that a static local extends is registered when
// the variable is initialized.

struct T {
  int x;
  T(int v);
  ~T();
};
struct Two {
  const T &a, &b;
};
struct Own {
  const T &a;
  ~Own();
};
int value();

int reference() {
  static const T &t = T(value());
  return t.x;
}
// BEFORE-LABEL: cir.func{{.*}} @_Z9referencev
// BEFORE: cir.local_init static_local @_ZZ9referencevE1t ctor {
// BEFORE:   cir.call @_ZN1TC1Ei
// BEFORE: } dtor {
// BEFORE:   %[[T:.*]] = cir.get_global @_ZGRZ9referencevE1t_
// BEFORE:   cir.call @_ZN1TD1Ev(%[[T]])
// BEFORE: }
// LLVM-LABEL: define {{.*}}@_Z9referencev
// LLVM: call {{.*}}@__cxa_atexit(ptr {{.*}}@_ZN1TD1Ev, ptr {{.*}}@_ZGRZ9referencevE1t_,

int thread() {
  static thread_local const T &t = T(value());
  return t.x;
}
// LLVM-LABEL: define {{.*}}@_Z6threadv
// LLVM: call {{.*}}@__cxa_thread_atexit(ptr {{.*}}@_ZN1TD1Ev, ptr {{.*}}@_ZGRZ6threadvE1t_,

int array() {
  static const T (&t)[2] = {T(1), T(2)};
  return t[1].x;
}
// CIRLLVM-LABEL: define {{.*}}@_Z5arrayv
// CIRLLVM: call {{.*}}@__cxa_atexit(ptr {{.*}}@__cxx_global_array_dtor{{.*}}, ptr {{.*}}@_ZGRZ5arrayvE1t_,

// What is destroyed first is registered last.
int two() {
  static Two t{T(1), T(2)};
  return t.b.x;
}
// LLVM-LABEL: define {{.*}}@_Z3twov
// LLVM: call {{.*}}@__cxa_atexit(ptr {{.*}}@_ZN1TD1Ev, ptr {{.*}}@_ZGRZ3twovE1t_,
// LLVM: call {{.*}}@__cxa_atexit(ptr {{.*}}@_ZN1TD1Ev, ptr {{.*}}@_ZGRZ3twovE1t0_,

int own() {
  static Own t{T(1)};
  return t.a.x;
}
// LLVM-LABEL: define {{.*}}@_Z3ownv
// LLVM: call {{.*}}@__cxa_atexit(ptr {{.*}}@_ZN1TD1Ev, ptr {{.*}}@_ZGRZ3ownvE1t_,
// LLVM: call {{.*}}@__cxa_atexit(ptr {{.*}}@_ZN3OwnD1Ev, ptr {{.*}}@_ZZ3ownvE1t,
