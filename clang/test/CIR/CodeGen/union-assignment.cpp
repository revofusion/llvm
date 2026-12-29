// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck %s --check-prefix=CIR --input-file=%t.cir
// RUN: FileCheck %s --check-prefix=OUTER --input-file=%t.cir
// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o - | FileCheck %s --check-prefix=LLVM

// A user-provided operator must still run, including when assigning A.
union Custom {
  int n;
  Custom &operator=(const Custom &other);
};

Custom &Custom::operator=(const Custom &other) {
  n = other.n + 1;
  return *this;
}

// CIR-LABEL: cir.func{{.*}} @_ZN6CustomaSERKS_(
// CIR-NOT:     cir.copy
// CIR:         cir.add
// CIR-NOT:     cir.copy
// CIR:         cir.return

struct A {
  int t;
  union {
    int i;
    char c[8];
  };
  Custom custom;
};

// The anonymous union's most aligned member is only four bytes. Both
// operators must copy all eight bytes and return the destination reference.
// CIR-LABEL: cir.func{{.*}} @_ZN1A{{.+}}aSERK
// CIR:         cir.store %arg0, %[[THIS_SLOT:[^ ]+]] {{.*}} :
// CIR:         cir.store %arg1, %[[SRC_SLOT:[^ ]+]] {{.*}} :
// CIR:         %[[THIS:.+]] = cir.load{{.*}} %[[THIS_SLOT]] :
// CIR:         %[[SRC:.+]] = cir.load{{.*}} %[[SRC_SLOT]] :
// CIR:         cir.copy %[[SRC]] to %[[THIS]] : !cir.ptr<!rec_anon
// CIR-NOT:     cir.copy
// CIR:         cir.store %[[THIS]], %[[RET_SLOT:[^ ]+]] :
// CIR:         %[[RET:.+]] = cir.load{{.*}} %[[RET_SLOT]] :
// CIR:         cir.return %[[RET]]
// CIR-LABEL: cir.func{{.*}} @_ZN1A{{.+}}aSEO
// CIR:         cir.copy %{{.+}} to %{{[^ ]+}} : !cir.ptr<!rec_anon
// CIR-NOT:     cir.copy
// CIR:         cir.return

// OUTER-LABEL: cir.func{{.*}} @_ZN1AaSERKS_(
// OUTER:         cir.store{{.*}} : !s32i, !cir.ptr<!s32i>
// OUTER:         cir.call @_ZN1A{{.+}}aSERK
// OUTER:         cir.call @_ZN6CustomaSERKS_
// OUTER:         cir.return

// LLVM-LABEL: define {{.*}} @_ZN1A{{.+}}aSERK
// LLVM:         call void @llvm.memcpy.p0.p0.i64({{.*}}, i64 8, i1 false)
// LLVM:         ret ptr
// LLVM-LABEL: define {{.*}} @_ZN1A{{.+}}aSEO
// LLVM:         call void @llvm.memcpy.p0.p0.i64({{.*}}, i64 8, i1 false)
// LLVM:         ret ptr

int main() {
  A a, b, d;
  b.c[0] = b.c[7] = d.c[0] = d.c[7] = 0;
  a.t = 42;
  a.c[0] = 2;
  a.c[7] = 3;
  a.custom.n = 10;
  if (&(b = a) != &b || b.t != 42 || b.c[0] != 2 || b.c[7] != 3 ||
      b.custom.n != 11)
    return 1;
  if (&(d = static_cast<A &&>(b)) != &d || d.c[0] != 2 || d.c[7] != 3)
    return 2;
  A &alias = d;
  return &(d = alias) != &d || d.c[7] != 3;
}

// A defaulted explicit-object operator has two reference parameters and no
// implicit `this`. The source need not be const.
union U {
  long n;
  U &operator=(this U &, U &);
};
U &U::operator=(this U &self, U &other) = default;

// CIR-LABEL: cir.func{{.*}} @_ZNH1UaSE
// CIR:         cir.store %arg0, %[[SELF_SLOT:[^ ]+]] {{.*}} :
// CIR:         cir.store %arg1, %[[OTHER_SLOT:[^ ]+]] {{.*}} :
// CIR:         %[[SELF:.+]] = cir.load{{.*}} %[[SELF_SLOT]] :
// CIR:         %[[OTHER:.+]] = cir.load{{.*}} %[[OTHER_SLOT]] :
// CIR:         cir.copy %[[OTHER]] to %[[SELF]] : !cir.ptr<!rec_U>
