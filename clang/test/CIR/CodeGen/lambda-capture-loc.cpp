// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -mmlir --mlir-print-debuginfo -mmlir --mlir-print-local-scope %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// The load of a captured reference has the place of the use, also if another
// use comes first or the capture is explicit.

int implicitCapture(int *p) {
  int &x = *p;
  auto g = [&] { int k = x; return k + x; };
  return g();
}
// CHECK-LABEL: cir.func {{.*}} @_ZZ15implicitCapturePiENK3$_0clEv(
// CHECK: cir.load %{{.*}} : !cir.ptr<!cir.ptr<!cir.int<s, 32>>>, {{.*}} loc("{{.*}}":9:26)
// CHECK: cir.load align(4) %{{.*}} loc("{{.*}}":9:26)
// CHECK: cir.load %{{.*}} : !cir.ptr<!cir.ptr<!cir.int<s, 32>>>, {{.*}} loc("{{.*}}":9:40)
// CHECK: cir.load align(4) %{{.*}} loc("{{.*}}":9:40)

int explicitCapture(int *p) {
  int &x = *p;
  auto g = [&x] { return 1 + x; };
  return g();
}
// CHECK-LABEL: cir.func {{.*}} @_ZZ15explicitCapturePiENK3$_0clEv(
// CHECK: cir.load %{{.*}} : !cir.ptr<!cir.ptr<!cir.int<s, 32>>>, {{.*}} loc("{{.*}}":20:30)
// CHECK: cir.load align(4) %{{.*}} loc("{{.*}}":20:30)
