// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DUSER_OVERLOAD %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_BAD_ALIAS_CONST %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_VOLATILE_MISMATCH %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_DIFFERENT_BUILTINS %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_REDIRECT_TIE_AB %s -o - | FileCheck %s --check-prefix=TIE_AB
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_REDIRECT_TIE_AB "-DSECOND=__attribute__((const))" %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_REDIRECT_TIE_AB -DRETURNS=long %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_REDIRECT_TIE_BA %s -o - | FileCheck %s --check-prefix=TIE_BA
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_REDIRECT_TIE_BA "-DSECOND=__attribute__((const))" %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_REDIRECT_TIE_BA -DRETURNS=long %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_ALIAS_DEF_OWNER_FIRST %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_ALIAS_DEF_ALIAS_FIRST %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -DSYS_ALIAS_EAGER_DEF %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE

// REFUSE: error: ClangIR code gen Not Yet Implemented: parameter identity ABI endpoint claimed by distinct canonical functions

#if defined(USER_OVERLOAD)
// User-code const overloads sharing an asm label are NOT system-header library
// endpoints and must still be refused.
extern "C++" char *strstr(char *, const char *) __asm__("strstr");
extern "C++" const char *strstr(const char *, const char *) __asm__("strstr");
const char *call_both(char *a, const char *b) {
  char *p = strstr(a, b);
  return strstr(static_cast<const char *>(p), b);
}
#elif defined(SYS_BAD_ALIAS_CONST)
# 1 "/usr/include/sys_bad_alias_test.h" 1 3 4
extern "C" int bad_compare(void *, const void *, __SIZE_TYPE__) __asm__("memcmp");
# 22 "parameter-identity-system-alias-conflict.cpp" 2
int call_bad(void *a, const void *b, __SIZE_TYPE__ n) {
  return bad_compare(a, b, n) + __builtin_memcmp(a, b, n);
}
#elif defined(SYS_VOLATILE_MISMATCH)
# 1 "/usr/include/sys_volatile_test.h" 1 3 4
extern "C++" char *vfind(volatile char *, const char *) __asm__("vfind");
extern "C++" char *vfind(char *, const char *) __asm__("vfind");
# 30 "parameter-identity-system-alias-conflict.cpp" 2
char *call_vfind(volatile char *a, char *b, const char *n) {
  return vfind(a, n) ? vfind(b, n) : nullptr;
}
#elif defined(SYS_DIFFERENT_BUILTINS)
# 1 "/usr/include/sys_diff_builtins_test.h" 1 3 4
extern "C" __SIZE_TYPE__ strspn(const char *, const char *) __asm__("strcspn");
# 38 "parameter-identity-system-alias-conflict.cpp" 2
__SIZE_TYPE__ call_diff(const char *a, const char *b) {
  return strspn(a, b) + __builtin_strcspn(a, b);
}
#elif defined(SYS_REDIRECT_TIE_AB) || defined(SYS_REDIRECT_TIE_BA)
// Two redirects with the same type and attributes are interchangeable, and the
// first one that is used stays. If they differ, neither can speak for the other.
// TIE_AB: @foo({{.*}}ast_decl_source_name = "__foo_a"
// TIE_AB-NOT: ast_decl_source_name = "__foo_b"
// TIE_BA: @foo({{.*}}ast_decl_source_name = "__foo_b"
// TIE_BA-NOT: ast_decl_source_name = "__foo_a"
#ifndef SECOND
#define SECOND
#endif
#ifndef RETURNS
#define RETURNS int
#endif
# 1 "/usr/include/sys_redirect_tie_test.h" 1 3 4
extern "C" int __foo_a(int x) __asm__("foo");
extern "C" RETURNS __foo_b(int y) __asm__("foo") SECOND;
# 50 "parameter-identity-system-alias-conflict.cpp" 2
int call_tie(int v) {
#ifdef SYS_REDIRECT_TIE_AB
  return __foo_a(v) + __foo_b(v);
#else
  return __foo_b(v) + __foo_a(v);
#endif
}
#elif defined(SYS_ALIAS_DEF_OWNER_FIRST) || defined(SYS_ALIAS_DEF_ALIAS_FIRST)
# 1 "/usr/include/sys_alias_def_test.h" 1 3 4
extern "C" int bar(int a);
extern "C" int bar_alias(int b) __asm__("bar");
extern "C" inline int bar_alias(int b) { return b + 1; }
# 65 "parameter-identity-system-alias-conflict.cpp" 2
int call_bar_def(int v) {
#ifdef SYS_ALIAS_DEF_OWNER_FIRST
  return bar(v) + bar_alias(v);
#else
  return bar_alias(v) + bar(v);
#endif
}
#elif defined(SYS_ALIAS_EAGER_DEF)
# 1 "/usr/include/sys_alias_eager_def_test.h" 1 3 4
extern "C" int bar(int a);
extern "C" int bar_alias(int b) __asm__("bar");
extern "C" int bar_alias(int b) { return b + 1; }
# 80 "parameter-identity-system-alias-conflict.cpp" 2
int call_bar_eager(int v) {
  return bar(v);
}
#endif
