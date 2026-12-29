// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o - | FileCheck %s

// CHECK-LABEL: define {{.*}}i128 @signed_not(
// CHECK: xor i128 %{{.*}}, -1
__int128 signed_not(__int128 x) { return ~x; }

// CHECK-LABEL: define {{.*}}i128 @unsigned_not(
// CHECK: xor i128 %{{.*}}, -1
unsigned __int128 unsigned_not(unsigned __int128 x) { return ~x; }

typedef unsigned char bytes __attribute__((vector_size(16)));
typedef long long longs __attribute__((vector_size(16)));

// CHECK-LABEL: define {{.*}}@byte_not(
// CHECK: xor <16 x i8> %{{.*}}, splat (i8 -1)
bytes byte_not(bytes x) { return ~x; }

// CHECK-LABEL: define {{.*}}@long_not(
// CHECK: xor <2 x i64> %{{.*}}, splat (i64 -1)
longs long_not(longs x) { return ~x; }
