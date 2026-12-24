// RUN: %clang_cc1 -std=c23 -triple x86_64-unknown-linux-gnu -Wno-unused-value -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// The size of a variable length array type is greater than zero each time it
// is evaluated, also if no object has the type.

unsigned long pointee(int n) {
  int (*p)[n] = 0;
  return sizeof *p;
}
// CHECK-LABEL: cir.func{{.*}} @pointee
// CHECK: %[[N:.*]] = cir.load{{.*}} : !cir.ptr<!s32i>, !s32i
// CHECK: %[[ZERO:.*]] = cir.const #cir.int<0> : !s32i
// CHECK: %[[POSITIVE:.*]] = cir.cmp gt %[[N]], %[[ZERO]] : !s32i
// CHECK: cir.assume %[[POSITIVE]]{{.*}} {cir.vla_bound}
// CHECK: cir.cast integral %[[N]] : !s32i -> !u64i

// Only the size of the element type of a parameter is evaluated, and the size
// of each dimension is checked by itself.
void parameter(unsigned n, int a[n][n + 1][n]) {}
// CHECK-LABEL: cir.func{{.*}} @parameter
// CHECK-COUNT-2: cir.assume {{.*}} {cir.vla_bound}
// CHECK-NOT: cir.assume
// CHECK: cir.return

// The type of the second array has the same size expression. n is incremented
// once.
int again(int n, int (*p)[n++], typeof(*p) a) { return n; }
// CHECK-LABEL: cir.func{{.*}} @again
// CHECK: cir.inc
// CHECK-NOT: cir.inc
// CHECK: cir.assume {{.*}} {cir.vla_bound}
// CHECK-NOT: cir.inc
// CHECK: cir.return

unsigned long boolean(bool n) { return sizeof(int[n]); }
// CHECK-LABEL: cir.func{{.*}} @boolean
// CHECK: %[[B:.*]] = cir.load{{.*}} : !cir.ptr<!cir.bool>, !cir.bool
// CHECK: cir.assume %[[B]] {{.*}} {cir.vla_bound}

// A type that is used again isn't evaluated again.
unsigned long name(int n) {
  typedef int T[n];
  T a, b;
  return sizeof(T);
}
// CHECK-LABEL: cir.func{{.*}} @name
// CHECK: cir.assume {{.*}} {cir.vla_bound}
// CHECK-NOT: cir.assume
// CHECK: cir.return

unsigned long constant(void) { return sizeof(int[4]); }
// CHECK-LABEL: cir.func{{.*}} @constant
// CHECK-NOT: cir.assume
// CHECK: cir.return
