// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=LIBRARY
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DLIBRARY_FIRST %s -o - | FileCheck %s --check-prefix=LIBRARY
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DBUILTIN_ONLY %s -o - | FileCheck %s --check-prefix=BUILTIN
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DFORTIFIED %s -o - | FileCheck %s --check-prefix=FORTIFIED
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DPRINTF %s -o - | FileCheck %s --check-prefix=PRINTF
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DBAD_TYPE %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DBAD_TYPE -DLIBRARY_FIRST %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DSTATIC_USER %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DDIFFERENT_BUILTINS %s -o - 2>&1 | FileCheck %s --check-prefix=REFUSE

// In C, builtin lookup synthesizes the canonical library declaration before
// merging the named redeclaration. Its actual unnamed parameter has no USR.
// Check that exact canonical association in either arrival order, not the
// named parameter of the later redeclaration.
// LIBRARY: cir.func{{.*}} @strlen(
// LIBRARY-SAME: cir.parameter_identity = {declaration = {function_scope_depth = 0 : i64, function_scope_index = 0 : i64}, owner = "strlen", role = "source"}
// LIBRARY-SAME: ast_decl_linkage_name = "strlen"
// LIBRARY-SAME: ast_decl_usr = "c:@F@strlen"
// LIBRARY-SAME: cir.return_slot_identity = {owner = "strlen", role = "return_slot"}

// With no library declaration, keep the real implicit builtin declaration.
// BUILTIN: cir.func{{.*}} @strlen(
// BUILTIN-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// BUILTIN-SAME: owner = "__builtin_strlen", role = "source"
// BUILTIN-SAME: ast_decl_linkage_name = "__builtin_strlen"
// BUILTIN-SAME: ast_decl_usr = "c:@F@__builtin_strlen"
// A fortified builtin and its glibc declaration name one function, whichever is called first.
// FORTIFIED-DAG: cir.func{{.*}} @__vprintf_chk({{.*}}owner = "__vprintf_chk", role = "source"
// FORTIFIED-DAG: cir.func{{.*}} @__vsprintf_chk({{.*}}owner = "__vsprintf_chk", role = "source"
// Clang declares printf and its builtin separately, without an alias entry.
// PRINTF: cir.func{{.*}} @printf({{.*}}owner = "printf", role = "source"
// REFUSE: parameter identity ABI endpoint claimed by distinct canonical functions

typedef __SIZE_TYPE__ size_type;

#if defined(FORTIFIED)
# 1 "/usr/include/fortified_test.h" 1 3 4
extern int __vprintf_chk(int, const char *, __builtin_va_list);
extern int __vsprintf_chk(char *, int, size_type, const char *, __builtin_va_list);
# 1 "parameter-identity-builtin-library.c" 2
int builtin_first(const char *f, __builtin_va_list ap) {
  return __builtin___vprintf_chk(1, f, ap) + __vprintf_chk(1, f, ap);
}
int library_first(char *d, const char *f, __builtin_va_list ap) {
  return __vsprintf_chk(d, 1, 8, f, ap) + __builtin___vsprintf_chk(d, 1, 8, f, ap);
}
#elif defined(PRINTF)
extern int printf(const char *, ...);
int builtin_first(const char *f) { return __builtin_printf(f) + printf(f); }
#elif defined(BAD_TYPE)
// Sema removes builtin authority from this incompatible library declaration.
extern double strlen(double);
#ifdef LIBRARY_FIRST
double call_user(double value) { return strlen(value); }
#endif
size_type call_builtin(const char *value) { return __builtin_strlen(value); }
#ifndef LIBRARY_FIRST
double call_user(double value) { return strlen(value); }
#endif
#elif defined(STATIC_USER)
// A matching spelling and type on a user function are not builtin authority.
static size_type strlen(const char *value) { return value != 0; }
size_type call_builtin(const char *value) { return __builtin_strlen(value); }
size_type call_user(const char *value) { return strlen(value); }
#elif defined(DIFFERENT_BUILTINS)
// Equal signatures and a shared endpoint do not relate different builtin IDs.
extern size_type strspn(const char *, const char *) __asm__("strcspn");
size_type call_builtin(const char *value, const char *reject) {
  return __builtin_strcspn(value, reject);
}
size_type call_other(const char *value, const char *accept) {
  return strspn(value, accept);
}
#else
#ifndef BUILTIN_ONLY
extern size_type strlen(const char *library_parameter);
#ifdef LIBRARY_FIRST
size_type call_library(const char *value) { return strlen(value); }
#endif
#endif
size_type call_builtin(const char *value) { return __builtin_strlen(value); }
#if !defined(BUILTIN_ONLY) && !defined(LIBRARY_FIRST)
size_type call_library(const char *value) { return strlen(value); }
#endif
#endif
