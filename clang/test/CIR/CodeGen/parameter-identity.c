// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c11 -Wno-deprecated-non-prototype -fclangir -emit-cir %s -o %t
// RUN: FileCheck %s --input-file=%t
// RUN: FileCheck %s --input-file=%t --check-prefix=POS

int unnamed(int, int value) { return value; }
// CHECK: cir.func{{.*}} @unnamed(
// CHECK-SAME: cir.parameter_identity = {declaration = {function_scope_depth = 0 : i64, function_scope_index = 0 : i64{{[^}]*}}}, owner = "unnamed", role = "source"}
// CHECK-SAME: function_scope_index = 1 : i64
// CHECK: cir.return_slot_identity = {owner = "unnamed", role = "return_slot"}

int knr(value) char value; { return value; }
// CHECK: cir.func{{.*}} @knr(
// CHECK-SAME: function_scope_index = 0 : i64
// CHECK-SAME: owner = "knr", role = "source"

int variadic(int count, ...) { return count; }
// CHECK: cir.func{{.*}} @variadic(
// CHECK-SAME: owner = "variadic", role = "source"

unsigned long sizes(const void *const a __attribute__((pass_object_size(0))),
                    const void *const b __attribute__((pass_object_size(0)))) {
  return __builtin_object_size(a, 0) + __builtin_object_size(b, 0);
}
// CHECK: cir.func{{.*}} @sizes(
// CHECK-SAME: function_scope_index = 0 : i64
// CHECK-SAME: role = "pass_object_size"
// CHECK-SAME: function_scope_index = 1 : i64
// CHECK-SAME: role = "pass_object_size"
// POS: cir.func{{.*}} @sizes(
// POS-SAME: role = "source"
// POS-SAME: cir.ast_source_type = [{{[^]]*}}kind = "value"
// POS-SAME: role = "pass_object_size"
// POS-SAME: role = "source"
// POS-SAME: cir.ast_source_type = [{{[^]]*}}kind = "value"
// POS-SAME: role = "pass_object_size"

int shadow(int value) {
  { int value = 7; (void)value; }
  return value;
}
// CHECK: cir.func{{.*}} @shadow(
// CHECK: cir.alloca "value"
// CHECK-SAME: cir.parameter_identity
// CHECK-SAME: owner = "shadow", role = "source"
// CHECK: cir.alloca "value"
// CHECK-NOT: cir.parameter_identity
// CHECK: cir.return
