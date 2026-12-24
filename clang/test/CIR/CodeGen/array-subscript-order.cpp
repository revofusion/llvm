// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

// Since C++17 the left operand of a subscript is evaluated before the right
// one, whichever of the two is the pointer.

typedef int Vec __attribute__((vector_size(16)));
int index();
int *pointer();
int (&array())[4];
Vec &vector();

int from_pointer() { return pointer()[index()]; }
// CIR-LABEL: cir.func {{.*}} @_Z12from_pointerv
// CIR: %[[P:.*]] = cir.call @_Z7pointerv
// CIR: %[[I:.*]] = cir.call @_Z5indexv
// CIR: %[[IDX:.*]] = cir.cast integral %[[I]] : !s32i -> !s64i
// CIR: cir.ptr_stride %[[P]], %[[IDX]]
// LLVM-LABEL: define {{.*}} @_Z12from_pointerv
// LLVM: call {{.*}} @_Z7pointerv
// LLVM: call {{.*}} @_Z5indexv

int from_index() { return index()[pointer()]; }
// CIR-LABEL: cir.func {{.*}} @_Z10from_indexv
// CIR: %[[I:.*]] = cir.call @_Z5indexv
// CIR: %[[P:.*]] = cir.call @_Z7pointerv
// LLVM-LABEL: define {{.*}} @_Z10from_indexv
// LLVM: call {{.*}} @_Z5indexv
// LLVM: call {{.*}} @_Z7pointerv

int from_array() { return array()[index()]; }
// CIR-LABEL: cir.func {{.*}} @_Z10from_arrayv
// CIR: cir.call @_Z5arrayv
// CIR: cir.call @_Z5indexv
// LLVM-LABEL: define {{.*}} @_Z10from_arrayv
// LLVM: call {{.*}} @_Z5arrayv
// LLVM: call {{.*}} @_Z5indexv

void to_vector() { vector()[index()] = 1; }
// CIR-LABEL: cir.func {{.*}} @_Z9to_vectorv
// CIR: cir.call @_Z6vectorv
// CIR: cir.call @_Z5indexv
// LLVM-LABEL: define {{.*}} @_Z9to_vectorv
// LLVM: call {{.*}} @_Z6vectorv
// LLVM: call {{.*}} @_Z5indexv
