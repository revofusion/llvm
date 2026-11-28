// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -O2 -fclangir -emit-cir %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -O2 -fclangir -emit-cir -DALIAS_FIRST %s -o - | FileCheck %s

# 1 "/usr/include/sys_redirect_test.h" 1 3 4
extern "C" {
typedef __SIZE_TYPE__ size_t;
typedef long ssize_t;

extern ssize_t __read_chk(int __fd, void *__buf, size_t __nbytes, size_t __buflen);
extern ssize_t __read_alias(int __fd, void *__buf, size_t __nbytes) __asm__("read");
extern ssize_t __read_chk_warn(int __fd, void *__buf, size_t __nbytes, size_t __buflen) __asm__("__read_chk");

extern __inline __attribute__((__always_inline__, __gnu_inline__)) ssize_t
read(int __fd, void *__buf, size_t __nbytes) {
  if (__builtin_object_size(__buf, 0) != (size_t)-1) {
    if (!__builtin_constant_p(__nbytes))
      return __read_chk(__fd, __buf, __nbytes, __builtin_object_size(__buf, 0));
    if (__nbytes > __builtin_object_size(__buf, 0))
      return __read_chk_warn(__fd, __buf, __nbytes, __builtin_object_size(__buf, 0));
  }
  return __read_alias(__fd, __buf, __nbytes);
}

extern void *mmap(void *__addr, size_t __len, int __prot, int __flags, int __fd, long __offset) __asm__("mmap64");
extern void *mmap64(void *__addr, size_t __len, int __prot, int __flags, int __fd, long __offset);
}
# 30 "parameter-identity-system-redirect.cpp" 2

ssize_t call_read(int fd, void *buf, size_t n) {
  return read(fd, buf, n);
}

void *call_mmap_pair(void *a, size_t len, int fd) {
#ifdef ALIAS_FIRST
  void *p = mmap(a, len, 0, 0, fd, 0);
  void *q = mmap64(p, len, 0, 0, fd, 0);
#else
  void *p = mmap64(a, len, 0, 0, fd, 0);
  void *q = mmap(p, len, 0, 0, fd, 0);
#endif
  return q;
}

// Trivially recursive available_externally fortify wrapper must stay an
// external declaration rather than emitting a self-recursive body.
// CHECK-DAG: cir.func private @read(
// CHECK-NOT: cir.func{{.*}} @read({{.*}}) {{.*}} {
// CHECK-NOT: @__read_chk

// System-header exact-type __asm redirect resolves deterministically to the
// un-aliased canonical declaration `mmap64` in either arrival order.
// CHECK-DAG: cir.func private @mmap64({{.*}}ast_decl_linkage_name = "mmap64", ast_decl_source_name = "mmap64", ast_decl_usr = "c:@F@mmap64"
