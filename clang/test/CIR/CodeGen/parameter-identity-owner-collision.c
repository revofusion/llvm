// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - 2>&1 | FileCheck %s
int first(int) __asm__("shared_endpoint");
int second(int) __asm__("shared_endpoint");
int use(int value) { return first(value) + second(value); }
// CHECK: parameter identity ABI endpoint claimed by distinct canonical functions
