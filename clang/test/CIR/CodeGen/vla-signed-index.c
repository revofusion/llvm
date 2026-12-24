// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// The offset to a row before the pointer is negative. A signed index stays
// signed when it is scaled by the length of a row.

int *subtract(int n, int (*p)[n], int k) { return *(p - k); }

// CHECK-LABEL: cir.func {{.*}} @subtract
// CHECK:         cir.mul nsw {{.*}} : !s64i
// CHECK-NEXT:    cir.ptr_stride {{.*}} !s64i)

int subscript(int n, int (*p)[n]) { return p[-1][0]; }

// CHECK-LABEL: cir.func {{.*}} @subscript
// CHECK:         cir.mul nsw {{.*}} : !s64i
// CHECK-NEXT:    cir.ptr_stride {{.*}} !s64i)

int unsigned_index(int n, int (*p)[n], unsigned long k) { return p[k][0]; }

// CHECK-LABEL: cir.func {{.*}} @unsigned_index
// CHECK:         cir.mul nsw {{.*}} : !u64i
