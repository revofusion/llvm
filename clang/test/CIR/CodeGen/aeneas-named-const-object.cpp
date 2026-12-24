// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=META
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN --implicit-check-not=ast_names_const_object

struct K {
  const int k;
  int j;
};
struct V {
  int x;
  V();
  ~V();
};

int member(int v) {
  K s{v, 2};
  return s.k;
}
// Only the expression that names the member is marked, not its initialization.
// META-LABEL: cir.func{{.*}} @_Z6memberi
// META: cir.get_member %[[S:.*]][0]
// META-NOT: ast_names_const_object
// META: cir.get_member %[[S]][1]
// META-NOT: ast_names_const_object
// META: cir.get_member %[[S]][0] {{.*}}ast_names_const_object

int record() {
  const V v;
  return v.x;
}
// The constructor and the destructor get the plain address.
// META-LABEL: cir.func{{.*}} @_Z6recordv
// META: %[[V:.*]] = cir.alloca "v"
// META: cir.call @_ZN1VC1Ev(%[[V]])
// META: %[[NAMED:.*]] = cir.cast bitcast %[[V]] {{.*}}ast_names_const_object
// META: cir.get_member %[[NAMED]][0]
// META: cir.call @_ZN1VD1Ev(%[[V]])

void destroyed(const V *p, const K &k) { p->~V(); }
// META-LABEL: cir.func{{.*}} @_Z9destroyed
// META-NOT: ast_names_const_object

// PLAIN: cir.func{{.*}} @_Z6memberi
