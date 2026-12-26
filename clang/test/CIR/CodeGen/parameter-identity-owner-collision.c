// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - 2>&1 | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DSYSTEM %s -o - | FileCheck %s --check-prefix=SYSTEM
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DSYSTEM -DATTR=nonnull(1) %s -o - 2>&1 | FileCheck %s
// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -DSYSTEM -DATTR=noreturn %s -o - 2>&1 | FileCheck %s

#ifdef SYSTEM
#ifndef ATTR
#define ATTR
#endif
// glibc's fortified headers have two redirects to one function that differ only
// in their name (and in `access`, which clang does not know), for example for mbstowcs.
# 1 "/usr/include/redirect_test.h" 1 3 4
extern int first(int *) __asm__("shared_endpoint") __attribute__((nothrow, access(read_only, 1)));
extern int second(int *) __asm__("shared_endpoint") __attribute__((nothrow, access(write_only, 1))) __attribute__((ATTR));
# 1 "parameter-identity-owner-collision.c" 2
int use(int *value) { return first(value) + second(value); }
// SYSTEM: cir.func{{.*}} @shared_endpoint({{.*}}ast_decl_source_name = "first"
// SYSTEM-NOT: ast_decl_source_name = "second"
#else
int first(int) __asm__("shared_endpoint");
int second(int) __asm__("shared_endpoint");
int use(int value) { return first(value) + second(value); }
#endif
// CHECK: parameter identity ABI endpoint claimed by distinct canonical functions
