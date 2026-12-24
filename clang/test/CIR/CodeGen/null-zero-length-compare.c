// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s

// Comparing zero bytes still needs valid pointers, so these calls are not
// folded unless a constant expression is required.
typedef __SIZE_TYPE__ size_t;
int memcmp(const void *, const void *, size_t);
int strncmp(const char *, const char *, size_t);

int null_both(void) { return memcmp((void *)0, (void *)0, 0); }
// CHECK: cir.func{{.*}} @null_both(
// CHECK: cir.call @memcmp(

int null_condition(void) {
  if (strncmp("a", (char *)0, 0))
    return 1;
  return 2;
}
// CHECK: cir.func{{.*}} @null_condition(
// CHECK: cir.call @strncmp(

int valid(void) { return memcmp("a", "b", 0) + strncmp("ab", "ac", 1); }
// CHECK: cir.func{{.*}} @valid(
// CHECK-NOT: cir.call
// CHECK: cir.return

_Static_assert(__builtin_memcmp((void *)0, (void *)0, 0) == 0, "");
