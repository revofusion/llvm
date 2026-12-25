// RUN: %clang_cc1 -triple=x86_64-linux-gnu -fclangir -emit-cir -o %t.cir %s
// RUN: FileCheck -check-prefix=CIR --input-file=%t.cir %s
// RUN: %clang_cc1 -triple=x86_64-linux-gnu -fclangir -emit-llvm -o %t-cir.ll %s
// RUN: FileCheck -check-prefix=LLVM --input-file=%t-cir.ll %s
// RUN: %clang_cc1 -triple=x86_64-linux-gnu -emit-llvm -o %t.ll %s
// RUN: FileCheck -check-prefix=LLVM --input-file=%t.ll %s

// A packed union has alignment 1, so the elements of an array of them are 12
// bytes apart, not 16.

union __attribute__((packed)) Packed {
  char c[12];
  long l;
} packed[3];
char *packed_element = (char *)&packed[2];

// CIR-DAG: cir.global external @packed_element = #cir.global_view<@packed, [2 : i32]>
// LLVM-DAG: @packed_element = global ptr getelementptr {{.*}}(i8, ptr @packed, i64 24)

// Without the attribute they are 16 bytes apart.
union Aligned {
  char c[12];
  long l;
} aligned[3];
char *aligned_element = (char *)&aligned[2];

// LLVM-DAG: @aligned_element = global ptr getelementptr {{.*}}(i8, ptr @aligned, i64 32)

// A packed union needs no padding before it in a structure.
struct Outer {
  char first;
  union Packed u;
  char last;
} outer[3];
char *outer_last = &outer[2].last;

// LLVM-DAG: @outer_last = global ptr getelementptr {{.*}}(i8, ptr @outer, i64 41)
