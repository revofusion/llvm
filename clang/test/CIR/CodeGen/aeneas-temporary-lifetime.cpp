// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=META
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN

// A temporary without a destructor ends with its full-expression as well.

struct Q {
  int x;
};
const Q &id(const Q &q);

int unextended() {
  const Q &r = id(Q{2});
  return r.x;
}
// META-LABEL: cir.func{{.*}} @_Z10unextendedv
// META: %[[TMP:.*]] = cir.alloca "ref.tmp0"
// META: cir.lifetime.start %[[TMP]]
// META: %[[NAMED:.*]] = cir.cast bitcast %[[TMP]]
// META: cir.call @_Z2idRK1Q(%[[NAMED]])
// META: cir.lifetime.end %[[TMP]]
// META: cir.get_member
// META: cir.return

// The reference extends the lifetime to the end of the scope.
int extended() {
  const Q &r = Q{2};
  return r.x;
}
// META-LABEL: cir.func{{.*}} @_Z8extendedv
// META-NOT: cir.lifetime.end
// META: cir.get_member {{.*}} "x"
// META: cir.return

// PLAIN-LABEL: cir.func{{.*}} @_Z10unextendedv
// PLAIN-NOT: cir.lifetime
