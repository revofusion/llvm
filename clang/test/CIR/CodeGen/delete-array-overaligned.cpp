// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

struct alignas(32) Z {
  int a;
  ~Z();
};

// The size of the array is in the last 8 bytes of a cookie as large as the
// alignment of the element in the source. The CIR type is aligned to 4 bytes.
void destroy(Z *p) { delete[] p; }
// CIR-LABEL: cir.func {{.*}} @_Z7destroyP1Z
// CIR: %[[BYTES:.*]] = cir.cast bitcast %{{.*}} : !cir.ptr<!rec_Z> -> !cir.ptr<!u8i>
// CIR: %[[NEG:.*]] = cir.const #cir.int<-32> : !s64i
// CIR: %[[ALLOC:.*]] = cir.ptr_stride %[[BYTES]], %[[NEG]]
// CIR: %[[OFFSET:.*]] = cir.const #cir.int<24> : !s64i
// CIR: cir.ptr_stride %[[ALLOC]], %[[OFFSET]]
// LLVM-LABEL: define {{.*}} @_Z7destroyP1Z
// LLVM: getelementptr {{.*}}i8, ptr %{{.*}}, i64 -32
// LLVM: getelementptr {{.*}}i8, ptr %{{.*}}, i64 24
