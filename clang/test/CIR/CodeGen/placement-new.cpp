// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu %s -fclangir -emit-cir -o %t.cir
// RUN: FileCheck --input-file=%t.cir -check-prefix=CIR %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu %s -fclangir -emit-llvm -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll -check-prefix=LLVM %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu %s -emit-llvm -o %t.ll
// RUN: FileCheck --input-file=%t.ll -check-prefix=OGCG %s

typedef __typeof__(sizeof(0)) size_t;

// Declare the reserved placement operators.
void *operator new(size_t, void*) throw();

struct A { A(); ~A(); };

void test_reserved_placement_new(void *p) {
  new (p) A();
}

// CIR-LABEL:   cir.func {{.*}} @_Z27test_reserved_placement_newPv(
// CIR-SAME:                                   %[[ARG0:.*]]: !cir.ptr<!void>
// CIR:           %[[P:.*]] = cir.alloca "p" {{.*}} init : !cir.ptr<!cir.ptr<!void>>
// CIR:           cir.store %[[ARG0]], %[[P]] {cir.parameter_initialization = {{.*}}role = "source"}} : !cir.ptr<!void>, !cir.ptr<!cir.ptr<!void>>
// CIR:           %[[PTR:.*]] = cir.load{{.*}} %[[P]] : !cir.ptr<!cir.ptr<!void>>, !cir.ptr<!void>
// CIR:           %[[PTR_A:.*]] = cir.cast bitcast %[[PTR]] : !cir.ptr<!void> -> !cir.ptr<!rec_A> {ast_placement_new}
// CIR:           cir.call @_ZN1AC1Ev(%[[PTR_A]]) {ast_constructor_call = {callee_symbol = "_ZN1AC1Ev", canonical_symbol = "_ZN1AC1Ev", constructor_usr = "c:@S@A@F@A#", variant = "complete"}} : (!cir.ptr<!rec_A>{{.*}}) -> ()

// LLVM-LABEL: define dso_local void @_Z27test_reserved_placement_newPv(
// LLVM-SAME:                                   ptr {{.*}} %[[ARG0:.*]]
// LLVM:         %[[P:.*]] = alloca ptr
// LLVM:         store ptr %[[ARG0:.*]], ptr %[[P]]
// LLVM:         %[[PTR:.*]] = load ptr, ptr %[[P]]
// LLVM:         call void @_ZN1AC1Ev(ptr {{.*}} %[[PTR]])

// OGCG-LABEL: define dso_local void @_Z27test_reserved_placement_newPv(
// OGCG-SAME:                                   ptr {{.*}} %[[ARG0:.*]]
// OGCG:         %[[P:.*]] = alloca ptr
// OGCG:         store ptr %[[ARG0:.*]], ptr %[[P]]
// OGCG:         %[[PTR:.*]] = load ptr, ptr %[[P]]
// OGCG:         call void @_ZN1AC1Ev(ptr {{.*}} %[[PTR]])

using Callback = void (*)();
struct ScalarStorage {
  alignas(Callback) char bytes[sizeof(Callback)];
};
extern "C" void scalar_placement(ScalarStorage *owner, Callback value) {
  ::new ((void *)&owner->bytes) Callback(value);
}

// CIR-LABEL: cir.func {{.*}} @scalar_placement(
// CIR: %[[MEMBER:.*]] = cir.get_member {{.*}}ast_member_decl_usr = "{{.*}}@FI@bytes"
// CIR: %[[ERASED:.*]] = cir.cast bitcast %[[MEMBER]]
// CIR: %[[DEST:.*]] = cir.cast bitcast %[[ERASED]] {{.*}}ast_scalar_placement_new = {allocated_terminal_is_enum = false, allocated_type = [{{.*}}allocation_kind = "reserved_global_scalar_placement", allocator_usr = "{{[^"]+}}"{{.*}}result_schema = !cir.ptr<!cir.ptr<!cir.func<()>>>{{.*}}result_type = [{{.*}}source_schema = !cir.ptr<!void>
// CIR-NOT: ast_constructor_call
// CIR: cir.store {{.*}}, %[[DEST]]
