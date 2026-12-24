// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c11 -w -fclangir -emit-cir -o - %s | FileCheck %s --check-prefixes=CHECK,C
// RUN: %clang_cc1 -triple x86_64-linux-gnu -std=c11 -Wno-unsequenced -fclangir -emit-cir -o - %s | FileCheck %s --check-prefixes=CHECK,C
// RUN: %clang_cc1 -triple x86_64-linux-gnu -x c++ -std=c++17 -fexceptions -fcxx-exceptions -w -fclangir -emit-cir -o - %s | FileCheck %s --check-prefixes=CHECK,CXX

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

void exit(int) __attribute__((noreturn));
int f(void);
// CHECK-LABEL: @quit(
// CHECK-NOT: cir.unsequenced
// CHECK: cir.call {{.*}}@exit
int quit(int i) { return (exit(0), i = i++); }

// CHECK-LABEL: @maybe_quit(
// CHECK-NOT: cir.unsequenced
// CHECK: cir.call {{.*}}@f
// CHECK: cir.unsequenced
// CHECK-NOT: cir.unsequenced
int maybe_quit(int i) { return (f(), i++ + i++); }

// CHECK-LABEL: @subscripts(
// C: cir.unsequenced
// CHECK-NOT: cir.unsequenced
void subscripts(int x[][5], int i) { x[i++][i++] = 0; }

// CHECK-LABEL: @sequenced(
// CHECK-NOT: cir.unsequenced
int sequenced(int i) { return (i++, i++); }

#ifndef __cplusplus
struct S { int x, y; };
// C-LABEL: @initializer(
// C-NOT: cir.unsequenced
void initializer(struct S *s, int i) { *s = (struct S){i++, i++}; }
#else
// CXX-LABEL: @shift(
// CXX-NOT: cir.unsequenced
// CXX: cir.call {{.*}}@f
// CXX: cir.unsequenced
int shift(int i) { return f() << (i++ + i++); }
// CXX-LABEL: @throws(
// CXX-NOT: cir.unsequenced
// CXX: cir.throw
int throws(int i) { return (throw 1, i++ + i++); }
#endif
#ifdef __cplusplus
}
#endif
