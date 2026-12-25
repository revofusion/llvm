// RUN: %clang_cc1 -std=c23 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --check-prefix=CIR --input-file=%t.cir %s
// RUN: %clang_cc1 -std=c23 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --check-prefix=LLVM --input-file=%t-cir.ll %s
// RUN: %clang_cc1 -std=c23 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --check-prefix=LLVM --input-file=%t.ll %s

union U {
  int i;
  char c[24];
};

// `{}` makes every byte zero.
void empty(union U *p) { *p = (union U){}; }
// CIR: cir.global "private" constant cir_private @[[ZERO:.*]] = #cir.zero : !rec_U
// CIR-LABEL: cir.func{{.*}} @empty(
// CIR: %[[TMP:.*]] = cir.alloca ".compoundliteral" {{.*}} : !cir.ptr<!rec_U>
// CIR-NOT: cir.get_member
// CIR: %[[ADDR:.*]] = cir.get_global @[[ZERO]] : !cir.ptr<!rec_U>
// CIR: cir.copy %[[ADDR]] to %[[TMP]] : !cir.ptr<!rec_U>
// LLVM-LABEL: define{{.*}} void @empty(
// LLVM: call void @llvm.mem{{set.*i8 0, i64 24|cpy.*@__const.empty..compoundliteral, i64 24}}

// Any other list sets the first member.
void first(union U *p) { *p = (union U){7}; }
// CIR-LABEL: cir.func{{.*}} @first(
// CIR: %[[MEMBER:.*]] = cir.get_member %{{.*}}[0] {{.*}} : !cir.ptr<!rec_U> -> !cir.ptr<!s32i>
// CIR: %[[SEVEN:.*]] = cir.const #cir.int<7> : !s32i
// CIR: cir.store{{.*}} %[[SEVEN]], %[[MEMBER]]
