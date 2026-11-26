// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir -DLIBRARY_FIRST %s -o - | FileCheck %s

extern "C" int memcmp(const void *lhs, const void *rhs, __SIZE_TYPE__ count);
static_assert(!noexcept(memcmp(nullptr, nullptr, 0)));
static_assert(noexcept(__builtin_memcmp(nullptr, nullptr, 0)));

int compare(const void *x, const void *y, __SIZE_TYPE__ n) {
#ifdef LIBRARY_FIRST
  return memcmp(x, y, n) + __builtin_memcmp(x, y, n);
#else
  return __builtin_memcmp(x, y, n) + memcmp(x, y, n);
#endif
}

// CHECK: cir.func{{.*}} @memcmp(
// CHECK-SAME: function_scope_index = 0 : i64, source_anchor = "{{[^"]*}}lhs"}, owner = "memcmp", role = "source"
// CHECK-SAME: function_scope_index = 1 : i64, source_anchor = "{{[^"]*}}rhs"}, owner = "memcmp", role = "source"
// CHECK-SAME: function_scope_index = 2 : i64, source_anchor = "{{[^"]*}}count"}, owner = "memcmp", role = "source"
// CHECK-SAME: ast_decl_usr = "c:@F@memcmp"
// CHECK-SAME: cir.return_slot_identity = {owner = "memcmp", role = "return_slot"}
