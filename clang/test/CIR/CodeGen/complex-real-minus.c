// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -clangir-disable-passes -emit-cir %s -o - | FileCheck %s

// Negation, unlike subtraction from +0, flips the sign of an imaginary zero.
void assign(double x, _Complex double z) {
  z = x - z;
}
// CHECK-LABEL: cir.func {{.*}}@assign(
// CHECK: %[[I:.*]] = cir.complex.imag
// CHECK: %[[R:.*]] = cir.fsub
// CHECK: %[[N:.*]] = cir.fneg %[[I]] : !cir.double
// CHECK: %[[Z:.*]] = cir.complex.create %[[R]], %[[N]]
// CHECK: cir.store {{.*}}%[[Z]],

float compound(float r, _Complex float z) {
  return r -= z;
}
// CHECK-LABEL: cir.func {{.*}}@compound(
// CHECK: %[[I:.*]] = cir.complex.imag
// CHECK: %[[R:.*]] = cir.fsub
// CHECK: %[[N:.*]] = cir.fneg %[[I]] : !cir.float
// CHECK: %[[Z:.*]] = cir.complex.create %[[R]], %[[N]]
// CHECK: cir.cast float_complex_to_real %[[Z]]

_Complex long double wide(long double x, _Complex long double z) {
  return x - z;
}
// CHECK-LABEL: cir.func {{.*}}@wide(
// CHECK: cir.fneg {{.*}} : !cir.long_double<!cir.f80>

_Complex _Float16 narrow(_Float16 x, _Complex _Float16 z) {
  return x - z;
}
// CHECK-LABEL: cir.func {{.*}}@narrow(
// CHECK: cir.fneg {{.*}} : !cir.float
// CHECK: cir.cast float_complex {{.*}} -> !cir.complex<!cir.f16>

// Sema converts the integer to complex before subtraction.
_Complex int integer(int x, _Complex int z) {
  return x - z;
}
// CHECK-LABEL: cir.func {{.*}}@integer(
// CHECK: %[[X:.*]] = cir.cast int_to_complex
// CHECK: cir.complex.sub %[[X]], {{.*}} : !cir.complex<!s32i>
