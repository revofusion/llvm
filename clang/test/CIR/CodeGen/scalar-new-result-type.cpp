// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu %s -fclangir -fclangir-aeneas-metadata -emit-cir -o - | FileCheck %s
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu %s -fclangir -emit-cir -o - | FileCheck %s --check-prefix=DEFAULT --implicit-check-not=ast_scalar_new_result
// DEFAULT: ast_scalar_placement_new

using Size = __SIZE_TYPE__;
enum class Tag { Here };
enum class E : int { Deleted = -1 };
void *operator new(Size, void *) noexcept;
void *operator new(Size, Tag, void *) noexcept;

extern "C" E *custom(void *hint) { return new (Tag::Here, hint) E(E::Deleted); }
// CHECK-LABEL: cir.func {{.*}} @custom(
// CHECK: %[[CALL:[0-9]+]] = cir.call @{{[^ (]+}}({{.*}}ast_callee_usr = "[[ALLOC:[^"]+]]"
// CHECK: cir.cast bitcast %[[CALL]] : !cir.ptr<!void> -> !cir.ptr<!s32i> {ast_scalar_new_result = {allocated_enum_usr = "c:@E@E", allocated_terminal_is_enum = true, allocated_type = [{{.*}}allocation_kind = "allocator_call_result", allocator_usr = "[[ALLOC]]"
// CHECK-SAME: result_schema = !cir.ptr<!s32i>
// CHECK-SAME: source_schema = !cir.ptr<!void>
// CHECK-NOT: ast_scalar_placement_new

extern "C" E *reserved(void *p) { return new (p) E(E::Deleted); }
// CHECK-LABEL: cir.func {{.*}} @reserved(
// CHECK: cir.cast bitcast {{.*}} {ast_scalar_placement_new = {allocated_enum_usr = "c:@E@E", allocated_terminal_is_enum = true, allocated_type = [{{.*}}allocation_kind = "reserved_global_scalar_placement"
// CHECK-NOT: ast_scalar_new_result

// A plain call to the same allocator does not establish a new-expression
// destination. Its result cast may not claim either packet.
extern "C" E *cast_only(void *hint) {
  return static_cast<E *>(operator new(sizeof(E), Tag::Here, hint));
}
// CHECK-LABEL: cir.func {{.*}} @cast_only(
// CHECK: cir.call
// CHECK-NOT: ast_scalar_
// CHECK: cir.return
