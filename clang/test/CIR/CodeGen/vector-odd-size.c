// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --check-prefix=CIR --input-file=%t.cir %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --check-prefixes=LLVM,BITS --input-file=%t-cir.ll %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --check-prefix=LLVM --input-file=%t.ll %s

typedef int V3 __attribute__((ext_vector_type(3)));
typedef short V5 __attribute__((ext_vector_type(5)));
struct A { V3 v; int after; };
struct B { V5 v; char after; };

// The padding behind the elements belongs to the vector.
struct A a = {{1, 2, 3}, 4};
struct B b = {{1, 2, 3, 4, 5}, 6};
V3 c[2] = {{1, 2, 3}, {4, 5, 6}};

// CIR: cir.global external @a = #cir.const_record<{#cir.const_vector<[#cir.int<1> : !s32i, #cir.int<2> : !s32i, #cir.int<3> : !s32i]>, #cir.int<4>, #cir.const_array<[#cir.zero,
// LLVM: @a = {{.*}}global { <3 x i32>, i32, [12 x i8] } { <3 x i32> <i32 1, i32 2, i32 3>, i32 4, [12 x i8] zeroinitializer }, align 16
// LLVM: @b = {{.*}}global { <5 x i16>, i8, [15 x i8] } { <5 x i16> <i16 1, i16 2, i16 3, i16 4, i16 5>, i8 6, [15 x i8] zeroinitializer }, align 16
// LLVM: @c = {{.*}}global [2 x <3 x i32>] [<3 x i32> <i32 1, i32 2, i32 3>, <3 x i32> <i32 4, i32 5, i32 6>], align 16

// The elements of a bool vector are single bits.
typedef _Bool B8 __attribute__((ext_vector_type(8)));
struct D { B8 v; int after; };
B8 d = {1, 0, 1, 0, 0, 1};
struct D e = {{1, 0, 1, 0, 0, 1}, 4};
B8 f[2] = {{1}, {0, 1}};

// CIR: cir.global external @d = #cir.int<37> : !u8i
// CIR: cir.global external @e = #cir.const_record<{#cir.int<37>
// CIR: cir.global external @f = #cir.const_array<[#cir.int<1>, #cir.int<2>]> : !cir.array<!u8i x 2>
// Classic CodeGen writes the same bytes as vectors of i1.
// BITS: @d = {{.*}}global i8 37, align 1
// BITS: @e = {{.*}}global { i8, [3 x i8], i32 } { i8 37, [3 x i8] zeroinitializer, i32 4 }, align 4
// BITS: @f = {{.*}}global [2 x i8] c"\01\02", align 1
