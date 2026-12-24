// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -Wno-unused-value -fclangir -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s

// The jump can't leave the scope of an object with a destructor, so it must not
// run the cleanup. The end of the scope does.

struct D { int &r; ~D(); };

int destructor(int k) {
  int r = 0;
  {
    D d{r};
    void *t = k ? &&a : &&b;
    goto *t;
  a:
    r = 1;
  b:
    r = 2;
  }
  return r;
}
// CHECK-LABEL: define{{.*}} @_Z10destructori(
// CHECK-NOT: call void @_ZN1DD1Ev
// CHECK: indirectbr
// CHECK: store i32 2
// CHECK: call void @_ZN1DD1Ev
// CHECK-NOT: call void @_ZN1DD1Ev
// CHECK: }

int array(int n) {
  int v[n];
  void *t = &&a;
  v[0] = 1;
  goto *t;
a:
  return v[0];
}
// CHECK-LABEL: define{{.*}} @_Z5arrayi(
// CHECK-NOT: call void @llvm.stackrestore
// CHECK: indirectbr
// CHECK: call void @llvm.stackrestore
// CHECK-NOT: call void @llvm.stackrestore
// CHECK: }

// No target is in the scope of the array here, so its memory is released.
int left(int n) {
  void *t = &&a;
  {
    int v[n];
    v[0] = 1;
    goto *t;
  }
a:
  return 2;
}
// CHECK-LABEL: define{{.*}} @_Z4lefti(
// CHECK: call void @llvm.stackrestore
// CHECK: }
