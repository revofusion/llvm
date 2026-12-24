// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c11 -w -fclangir -emit-cir -o - %s | FileCheck %s --check-prefixes=CHECK,C
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c11 -Wno-unsequenced -fclangir -emit-cir -o - %s | FileCheck %s --check-prefixes=CHECK,C
// RUN: %clang_cc1 -triple x86_64-linux-gnu -x c++ -std=c++17 -w -fclangir -emit-cir -o - %s | FileCheck %s --check-prefixes=CHECK,CXX

#ifdef __cplusplus
extern "C" {
#endif
int add(int, int);

// CHECK-LABEL: @bad(
// CHECK: cir.assume {{.*}}cir.unsequenced
int bad(int i) { return i++ + i++; }

#pragma clang diagnostic ignored "-Wunsequenced"
// CHECK-LABEL: @ignored(
// CHECK: cir.assume {{.*}}cir.unsequenced
int ignored(int i) { return i + i++; }

// CHECK-LABEL: @guarded(
// CHECK-NOT: cir.unsequenced
// CHECK: cir.if
// CHECK: cir.assume {{.*}}cir.unsequenced
int guarded(int cond, int i) {
  if (cond)
    return i++ + i++;
  return i;
}

// CHECK-LABEL: @args(
// C: cir.assume {{.*}}cir.unsequenced
// CXX-NOT: cir.unsequenced
int args(int i) { return add(i++, i++); }

// CHECK-LABEL: @assign(
// C: cir.assume {{.*}}cir.unsequenced
// CXX-NOT: cir.unsequenced
int assign(int i) { i = i++; return i; }

// CHECK-LABEL: @ok(
// CHECK-NOT: cir.unsequenced
int ok(int i, int j) {
  int a, b;
  a = b = i;
  i++ && i++;
  i++, i++;
  return a + b + add(i++, j++) + sizeof(i++ + i++);
}

// Unoptimized CIR retains the dead branch. Its assertion must not move
// before the condition.
// CHECK-LABEL: @dead(
// CHECK-NOT: cir.unsequenced
// CHECK: cir.if
int dead(int i) {
  if (0) return i++ + i++;
  return 3;
}
#ifdef __cplusplus
}
#endif
