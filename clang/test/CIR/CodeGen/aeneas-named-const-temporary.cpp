// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=META
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN --implicit-check-not=ast_names_const_object

struct B {
  int x;
};
struct V : B {
  V();
  ~V();
};
struct P {
  int a, b;
};
void see(const B &b);

void bound() { const V &v = V(); see(v); }
// The constructor and the destructor get the plain address.
// META-LABEL: cir.func{{.*}} @_Z5boundv
// META: %[[V:.*]] = cir.alloca "ref.tmp0"
// META: cir.call @_ZN1VC1Ev(%[[V]])
// META: %[[NAMED:.*]] = cir.cast bitcast %[[V]] {{.*}}ast_names_const_object
// META: cir.store {{.*}}%[[NAMED]]
// META: cir.call @_ZN1VD1Ev(%[[V]])

// The whole temporary is const, not only its base class.
void base() { see(V()); }
// META-LABEL: cir.func{{.*}} @_Z4basev
// META: %[[V:.*]] = cir.alloca "ref.tmp0"
// META: %[[NAMED:.*]] = cir.cast bitcast %[[V]] {{.*}}ast_names_const_object
// META: cir.base_class_addr %[[NAMED]]
// META: cir.call @_ZN1VD1Ev(%[[V]])

int scalar() { const int &r = 1; return r; }
// META-LABEL: cir.func{{.*}} @_Z6scalarv
// META: ast_names_const_object

// A reference to a member doesn't make the temporary const, and an rvalue
// reference doesn't either.
int member() { const int &r = P{1, 2}.a; return r; }
int writable() { P &&r = P{1, 2}; r.a = 3; return r.a; }
// META-LABEL: cir.func{{.*}} @_Z6memberv
// META-NOT: ast_names_const_object
// META: cir.func{{.*}} @_Z8writablev
// META-NOT: ast_names_const_object

// PLAIN: cir.func{{.*}} @_Z5boundv
