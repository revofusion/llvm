// RUN: not %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - 2>&1 | FileCheck %s

// The pointer types have the same representation but disagree about pointee
// qualification. An asm label cannot make this declaration the builtin owner.
extern "C" int mutable_compare(void *, const void *, __SIZE_TYPE__) asm("memcmp");
int compare(void *x, const void *y, __SIZE_TYPE__ n) {
  return mutable_compare(x, y, n) + __builtin_memcmp(x, y, n);
}

// CHECK: error: ClangIR code gen Not Yet Implemented: parameter identity ABI endpoint claimed by distinct canonical functions: 'mutable_compare' and '__builtin_memcmp' at 'memcmp'
