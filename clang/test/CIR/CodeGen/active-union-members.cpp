// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -fclangir-aeneas-metadata -emit-cir -mmlir --mlir-print-ir-before=cir-cxxabi-lowering %s -o /dev/null 2>&1 | FileCheck %s
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -fclangir-aeneas-metadata -emit-llvm %s -o /dev/null

// The store of a whole object as zeros doesn't tell the active members of its
// unions. A store to each of them before it does.

union U {
  long first;
  char bytes[16];
};
struct Member {
  int m;
  Member();
};
struct T {
  int k;
  U u;
};
struct Constructed {
  U u;
  Member m;
};

// Without the option nothing changes.
// PLAIN-NOT: ast_zero_initialized_object
// PLAIN-LABEL: cir.func{{.*}} @_Z5valueP1T
// PLAIN-NOT: cir.get_member
// PLAIN: cir.return

void value(T *t) { *t = T(); }
// CHECK-LABEL: cir.func{{.*}} @_Z5valueP1T
// CHECK: %[[U:.*]] = cir.get_member %[[TMP:.*]][1] {{.*}}name = "u"
// CHECK: %[[FIRST:.*]] = cir.get_member %[[U]][0] {{.*}}name = "first"
// CHECK: cir.store{{.*}}, %[[FIRST]]
// CHECK: %[[ZERO:.*]] = cir.const #cir.zero : !rec_T
// CHECK: cir.store{{.*}} %[[ZERO]], %[[TMP]]

// The member that the initializer names, not the first one.
int named() {
  struct {
    union {
      int i;
      float f;
    };
  } s = {{.f = 2.0f}};
  return (int)s.f;
}
// CHECK-LABEL: cir.func{{.*}} @_Z5namedv
// CHECK: cir.get_member {{.*}}[1] {{.*}}name = "f"
// CHECK: cir.const #cir.fp<0

// A few elements get a store each, many a loop.
void few() { U u[2] = {}; }
// CHECK-LABEL: cir.func{{.*}} @_Z3fewv
// CHECK-COUNT-2: {{.*}}name = "first"
// CHECK-NOT: cir.while
// CHECK: cir.return
void many() { U u[100] = {}; }
// CHECK-LABEL: cir.func{{.*}} @_Z4manyv
// CHECK: cir.while
// CHECK: {{.*}}name = "first"
// CHECK: cir.return

// A constructor starts a new object, unless the mark did so before.
Constructed *constructed() { return new Constructed(); }
// CHECK-LABEL: cir.func{{.*}} @_Z11constructedv
// CHECK: %[[OBJECT:.*]] = cir.cast bitcast {{.*}} {ast_zero_initialized_object}
// CHECK: cir.get_member {{.*}} {{.*}}name = "first"
// CHECK: cir.const #cir.zero : !rec_Constructed
// CHECK: cir.call @_ZN11ConstructedC1Ev(%[[OBJECT]])

// The null value of a pointer to data member is stored through the member.
union M {
  int T::*p;
  char bytes[16];
};
void member_pointer(M *m) { *m = M(); }
// CHECK-LABEL: cir.func{{.*}} @_Z14member_pointerP1M
// CHECK: cir.const #cir.zero : !rec_M
// CHECK: cir.get_member {{.*}}[0] {{.*}}name = "p"
// CHECK: cir.const #cir.data_member<null>
