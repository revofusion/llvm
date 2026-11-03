// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t
// RUN: FileCheck %s --input-file=%t
// RUN: FileCheck %s --input-file=%t --check-prefix=METHOD
// RUN: FileCheck %s --input-file=%t --check-prefix=TEMPLATE
// RUN: FileCheck %s --input-file=%t --check-prefix=IMPLICIT
// RUN: FileCheck %s --input-file=%t --check-prefix=VIRTUAL

int redecl(int first);
int redecl(int second) { return second; }
// CHECK: cir.func{{.*}} @_Z6redecli(
// CHECK-SAME: function_scope_index = 0 : i64
// CHECK-SAME: owner = "_Z6redecli", role = "source"

struct Object {
  int value;
  int method(int) { return value; }
};
int invoke(Object &object) { return object.method(0); }
Object copy(Object &object) { return object; }

// METHOD: cir.func{{.*}} @_ZN6Object6methodEi(
// METHOD-SAME: cir.parameter_identity = {owner = "_ZN6Object6methodEi", role = "implicit_object"}
// METHOD-SAME: function_scope_index = 0 : i64
// METHOD-SAME: role = "source"

template<class T> T identity(T);
template<class T> T identity(T value) { return value; }
int instantiate() { return identity(4); }
// TEMPLATE: cir.func{{.*}} @_Z8identityIiET_S0_(
// TEMPLATE-SAME: function_scope_index = 0 : i64
// TEMPLATE-SAME: owner = "_Z8identityIiET_S0_", role = "source"

struct Member {
  Member();
  Member(const Member &);
};
struct Implicit { Member member; };
Implicit copy_implicit(const Implicit &value) { return value; }
// IMPLICIT: cir.func{{.*}} @_ZN8ImplicitC2ERKS_(
// IMPLICIT-SAME: role = "implicit_object"
// IMPLICIT-SAME: function_scope_index = 0 : i64
// IMPLICIT-SAME: role = "source"

struct Base { int value; };
struct Derived : virtual Base { Derived(); };
Derived::Derived() {}
// VIRTUAL: cir.func{{.*}} @_ZN7DerivedC2Ev(
// VIRTUAL-SAME: role = "implicit_object"
// VIRTUAL-SAME: role = "virtual_base"
