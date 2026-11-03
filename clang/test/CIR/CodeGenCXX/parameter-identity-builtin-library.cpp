// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir -DLIBRARY_FIRST %s -o - | FileCheck %s

// Sema authenticates this library declaration without rewriting its function
// type to noexcept. The implicit __builtin_strlen declaration has a noexcept
// function type. Their explicit builtin-table edge must work in either order,
// retaining the actual library parameter rather than the implicit builtin one.
extern "C" __SIZE_TYPE__ strlen(const char *library_parameter);

#ifdef LIBRARY_FIRST
__SIZE_TYPE__ call_library(const char *value) { return strlen(value); }
#endif
__SIZE_TYPE__ call_builtin(const char *value) { return __builtin_strlen(value); }
#ifndef LIBRARY_FIRST
__SIZE_TYPE__ call_library(const char *value) { return strlen(value); }
#endif

// CHECK: cir.func{{.*}} @strlen(
// CHECK-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// CHECK-SAME: source_anchor = "{{[^"]*}}library_parameter"
// CHECK-SAME: owner = "strlen", role = "source"
// CHECK-SAME: ast_decl_linkage_name = "strlen"
// CHECK-SAME: ast_decl_usr = "c:@F@strlen"
// CHECK-SAME: cir.return_slot_identity = {owner = "strlen", role = "return_slot"}
