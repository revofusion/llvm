// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir -mmlir --mlir-print-ir-before=cir-lowering-prepare %s -o %t.cir 2>&1 | FileCheck %s --check-prefix=META
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN --implicit-check-not=ast_names_const_object

// The global of a const variable that is constructed or destroyed at run time
// is writable, so the expressions that name the variable are marked.

int value();
struct V {
  int x;
  V(int);
  ~V();
};
struct C {
  int x;
  constexpr C(int v) : x(v) {}
  ~C();
};

const V global(1);
int name_global() { return global.x; }
// The constructor and the destructor get the plain address.
// META: cir.global {{.*}}@_ZL6global = ctor
// META-NOT: ast_names_const_object
// META-LABEL: cir.func{{.*}} @_Z11name_globalv
// META: %[[G:.*]] = cir.get_global @_ZL6global
// META: %[[NAMED:.*]] = cir.cast bitcast %[[G]] {{.*}}ast_names_const_object = @_ZL6global
// META: cir.get_member %[[NAMED]][0]

int name_local() {
  static const V local(1);
  return local.x;
}
// META-LABEL: cir.func{{.*}} @_Z10name_localv
// META: cir.local_init static_local @_ZZ10name_localvE5local ctor {
// META-NOT: ast_names_const_object
// META: cir.cast bitcast {{.*}}ast_names_const_object = @_ZZ10name_localvE5local

int name_scalar() {
  static const int scalar = value();
  return scalar;
}
// META-LABEL: cir.func{{.*}} @_Z11name_scalarv
// META: ast_names_const_object = @_ZZ11name_scalarvE6scalar

const C *name_destroyed() {
  static const C destroyed(1);
  return &destroyed;
}
// META-LABEL: cir.func{{.*}} @_Z14name_destroyedv
// META: ast_names_const_object = @_ZZ14name_destroyedvE9destroyed

int name_reference() {
  static const V &reference = V(1);
  return reference.x;
}
// The reference names the temporary only where it is bound.
// META-LABEL: cir.func{{.*}} @_Z14name_referencev
// META: ast_names_const_object = @_ZGRZ14name_referencevE9reference_
// META-NOT: ast_names_const_object

extern const V external;
int name_external() { return external.x; }
// META: cir.func{{.*}} @_Z13name_externalv
// META: ast_names_const_object = @external

extern thread_local const V thread;
int name_thread() { return thread.x; }
// META: cir.func{{.*}} @_Z11name_threadv
// META: ast_names_const_object = @thread

// A global that is constant or that isn't const needs no mark.
int name_constant() {
  static const int constant[2] = {1, 2};
  static V writable(1);
  return constant[writable.x];
}
// META-LABEL: cir.func{{.*}} @_Z13name_constantv
// META-NOT: ast_names_const_object

// PLAIN: cir.func{{.*}} @_Z11name_globalv
