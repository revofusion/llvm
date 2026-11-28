// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -O2 -fclangir -emit-cir -DORDER_CONST_NONCONST_BUILTIN %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -O2 -fclangir -emit-cir -DORDER_NONCONST_CONST_BUILTIN %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -O2 -fclangir -emit-cir -DORDER_BUILTIN_NONCONST_CONST %s -o - | FileCheck %s

# 1 "/usr/include/sys_string_const_overload_test.h" 1 3 4
extern "C++" {
extern char *strstr(char *__haystack, const char *__needle) noexcept __asm__("strstr");
extern const char *strstr(const char *__haystack, const char *__needle) noexcept __asm__("strstr");

extern __inline __attribute__((__always_inline__, __gnu_inline__)) char *
strstr(char *__haystack, const char *__needle) noexcept {
  return __builtin_strstr(__haystack, __needle);
}

extern __inline __attribute__((__always_inline__, __gnu_inline__)) const char *
strstr(const char *__haystack, const char *__needle) noexcept {
  return __builtin_strstr(__haystack, __needle);
}
}
# 22 "parameter-identity-system-const-overload.cpp" 2

#if defined(ORDER_CONST_NONCONST_BUILTIN)
const char *f1(const char *h, const char *n) { return strstr(h, n); }
char *f2(char *h, const char *n) { return strstr(h, n); }
char *f3(const char *h, const char *n) { return __builtin_strstr(h, n); }
#elif defined(ORDER_NONCONST_CONST_BUILTIN)
char *f2(char *h, const char *n) { return strstr(h, n); }
const char *f1(const char *h, const char *n) { return strstr(h, n); }
char *f3(const char *h, const char *n) { return __builtin_strstr(h, n); }
#elif defined(ORDER_BUILTIN_NONCONST_CONST)
char *f3(const char *h, const char *n) { return __builtin_strstr(h, n); }
char *f2(char *h, const char *n) { return strstr(h, n); }
const char *f1(const char *h, const char *n) { return strstr(h, n); }
#endif

// In every arrival order, `@strstr` stays an external declaration (PR9614 skips
// the self-recursive `__builtin_strstr` wrapper) and deterministically binds
// parameter ownership to the const-parameter system-header overload.
// CHECK: cir.func private @strstr(
// CHECK-SAME: owner = "strstr", role = "source"
// CHECK-SAME: ast_decl_linkage_name = "strstr"
// CHECK-SAME: ast_decl_source_name = "strstr"
// CHECK-SAME: ast_decl_usr = "c:@F@strstr#*1C#S0_#"
// CHECK-SAME: cir.return_slot_identity = {owner = "strstr", role = "return_slot"}
// CHECK-NOT: cir.func{{.*}} @strstr({{.*}}) {{.*}} {
