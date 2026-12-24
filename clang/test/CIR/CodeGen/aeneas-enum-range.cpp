// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefixes=META,CHECK
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=CHECK --implicit-check-not=cir.assume

enum E { A, B, C };         // 0..3
enum N { M1 = -1, P5 = 5 }; // -8..7
enum F : int { F1 = 1 };

E cast(int k) { return (E)k; }
// CHECK-LABEL: cir.func{{.*}} @_Z4casti
// META: %[[K:.*]] = cir.load
// META: %[[LO:.*]] = cir.const #cir.int<0> : !s32i
// META: %[[GE:.*]] = cir.cmp ge %[[K]], %[[LO]]
// META: cir.assume %[[GE]]
// META: %[[HI:.*]] = cir.const #cir.int<3> : !s32i
// META: %[[LE:.*]] = cir.cmp le %[[K]], %[[HI]]
// META: cir.assume %[[LE]]

N negative(int k) { return static_cast<N>(k); }
// CHECK-LABEL: cir.func{{.*}} @_Z8negativei
// META: cir.const #cir.int<-8> : !s32i
// META: cir.assume
// META: cir.const #cir.int<7> : !s32i
// META: cir.assume

E constant() { return (E)5; }
// CHECK-LABEL: cir.func{{.*}} @_Z8constantv
// META: cir.assume

// None of these can leave the range.
// META-LABEL: cir.func{{.*}} @_Z5fixedi
// META-NOT: cir.assume
F fixed(int k) { return (F)k; }
E inRange() { return (E)3; }
E flags(E a, E b) { return (E)(a | (a & ~b)); }
E chosen(E a, bool c) { return (E)(c ? (int)a : B); }

E inverted(E a) { return (E)~a; }
// META-LABEL: cir.func{{.*}} @_Z8inverted1E
// META: cir.assume
