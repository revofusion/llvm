// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=META
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN

// Placement new without a constructor call ends the object that was there, also
// if nothing uses its result.

typedef __SIZE_TYPE__ size_t;
inline void *operator new(size_t, void *p) noexcept { return p; }

struct O {
  int q;
};
struct C {
  C();
};

void trivial(int *m) { new (m) O; }
// META-LABEL: cir.func{{.*}} @_Z7trivialPi
// META: %[[SLOT:.*]] = cir.alloca "__new_result"
// META: %[[NEW:.*]] = cir.cast bitcast {{.*}} : !cir.ptr<!void> -> !cir.ptr<!rec_O>
// META: cir.store {{.*}}%[[NEW]], %[[SLOT]]
// META: cir.return

void scalar(O *m) { new (m) int; }
// META-LABEL: cir.func{{.*}} @_Z6scalarP1O
// META: %[[NEW:.*]] = cir.cast bitcast {{.*}} : !cir.ptr<!void> -> !cir.ptr<!s32i>
// META: cir.store {{.*}}%[[NEW]]
// META: cir.return

// The constructor call shows it already.
void constructor(O *m) { new (m) C; }
// META-LABEL: cir.func{{.*}} @_Z11constructorP1O
// META-NOT: __new_result
// META: cir.call @_ZN1CC1Ev

// PLAIN-LABEL: cir.func{{.*}} @_Z7trivialPi
// PLAIN-NOT: __new_result
