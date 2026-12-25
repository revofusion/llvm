// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s -check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s -check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s -check-prefix=LLVM

// The memory access has to use the address space that the cast asks for.

#define FS __attribute__((address_space(257)))

// CIR-DAG: cir.global {{.*}}target_address_space(257) @static_local.counter = #cir.int<3>
// LLVM-DAG: @static_local.counter = internal addrspace(257) global i32 3

// CIR-LABEL: @load_cast(
// CIR: %[[P:.*]] = cir.cast address_space %{{.*}} : !cir.ptr<!s32i> -> !cir.ptr<!s32i, target_address_space(257)>
// CIR: cir.load{{.*}} %[[P]] : !cir.ptr<!s32i, target_address_space(257)>, !s32i
// LLVM-LABEL: @load_cast(
// LLVM: %[[P:.*]] = addrspacecast ptr %{{.*}} to ptr addrspace(257)
// LLVM: load i32, ptr addrspace(257) %[[P]]
int load_cast(int *p) { return *(FS int *)p; }

// CIR-LABEL: @store_cast(
// CIR: cir.store{{.*}} : !s32i, !cir.ptr<!s32i, target_address_space(257)>
// LLVM-LABEL: @store_cast(
// LLVM: store i32 3, ptr addrspace(257) %
void store_cast(int *p) { *(FS int *)p = 3; }

struct S { int a, b; };

// CIR-LABEL: @member_cast(
// CIR: cir.get_member {{.*}} -> !cir.ptr<!s32i, target_address_space(257)>
// LLVM-LABEL: @member_cast(
// LLVM: load i32, ptr addrspace(257) %
int member_cast(struct S *p) { return ((FS struct S *)p)->b; }

// The pointee type and the address space change in one cast.
// CIR-LABEL: @load_void_cast(
// CIR: cir.cast bitcast %{{.*}} : !cir.ptr<!void> -> !cir.ptr<!s8i>
// CIR: cir.cast address_space %{{.*}} : !cir.ptr<!s8i> -> !cir.ptr<!s8i, target_address_space(257)>
// LLVM-LABEL: @load_void_cast(
// LLVM: load i8, ptr addrspace(257) %
int load_void_cast(void *p) { return *(FS char *)p; }

// CIR-LABEL: @load_other_type(
// CIR: cir.cast bitcast %{{.*}} : !cir.ptr<!s32i, target_address_space(257)> -> !cir.ptr<!s8i, target_address_space(257)>
// LLVM-LABEL: @load_other_type(
// LLVM: load i8, ptr addrspace(257) %
int load_other_type(FS int *p) { return *(FS char *)p; }

// CIR-LABEL: @static_local(
// CIR: cir.get_global @static_local.counter : !cir.ptr<!s32i, target_address_space(257)>
// LLVM-LABEL: @static_local(
// LLVM: load i32, ptr addrspace(257) @static_local.counter
// LLVM: store i32 %{{.*}}, ptr addrspace(257) @static_local.counter
int static_local(void) {
  static FS int counter = 3;
  return ++counter;
}

// CIR-LABEL: @union_member(
// CIR: cir.get_member {{.*}} -> !cir.ptr<!s32i, target_address_space(257)>
// LLVM-LABEL: @union_member(
// LLVM: load i32, ptr addrspace(257) %
int union_member(FS union { int i; float f; } *p) { return p->i; }
