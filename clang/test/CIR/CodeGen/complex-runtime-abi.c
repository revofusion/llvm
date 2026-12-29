// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -complex-range=full -emit-llvm %s -o %t.ll
// RUN: FileCheck %s --input-file=%t.ll --check-prefix=DECL
// RUN: FileCheck %s --input-file=%t.ll --check-prefix=SYSV
// RUN: %clang_cc1 -triple aarch64-unknown-linux-gnu -fclangir -complex-range=full -emit-llvm %s -o - | FileCheck %s --check-prefix=ARM

// DECL-DAG: declare{{( noundef)?}} <2 x float> @__divsc3(float{{( noundef)?}}, float{{( noundef)?}}, float{{( noundef)?}}, float{{( noundef)?}})
// DECL-DAG: declare <2 x float> @__mulsc3(float, float, float, float)
// DECL-DAG: declare { double, double } @__divdc3(double, double, double, double)
// DECL-DAG: declare { double, double } @__muldc3(double, double, double, double)

// Exercise a declaration and call that predate lowering of the / operator.
extern _Complex float __divsc3(float, float, float, float);
void explicit_div(_Complex float *out, float a, float b, float c, float d) {
  *out = __divsc3(a, b, c, d);
}

// SYSV-LABEL: define {{.*}}@explicit_div(
// SYSV: %[[PACKED:.*]] = call{{( noundef)?}} <2 x float> @__divsc3(
// SYSV: %[[REAL:.*]] = extractelement <2 x float> %[[PACKED]], i64 0
// SYSV: %[[IMAG:.*]] = extractelement <2 x float> %[[PACKED]], i64 1
// SYSV: %[[PARTIAL:.*]] = insertvalue { float, float } {{.*}}, float %[[REAL]], 0
// SYSV: %[[VALUE:.*]] = insertvalue { float, float } %[[PARTIAL]], float %[[IMAG]], 1
// SYSV: store { float, float } %[[VALUE]], ptr

void single_precision(_Complex float *x, _Complex float *y) {
  *x /= *y;
  *x *= *y;
}

// SYSV-LABEL: define {{.*}}@single_precision(
// SYSV: call{{( noundef)?}} <2 x float> @__divsc3(
// SYSV: %[[PACKED:.*]] = call <2 x float> @__mulsc3(
// SYSV: %[[REAL:.*]] = extractelement <2 x float> %[[PACKED]], i64 0
// SYSV: %[[IMAG:.*]] = extractelement <2 x float> %[[PACKED]], i64 1
// SYSV: %[[PARTIAL:.*]] = insertvalue { float, float } {{.*}}, float %[[REAL]], 0
// SYSV: %[[VALUE:.*]] = insertvalue { float, float } %[[PARTIAL]], float %[[IMAG]], 1
// SYSV: phi { float, float } {{.*}}%[[VALUE]],
// ARM-LABEL: define {{.*}}@single_precision(
// ARM: call { float, float } @__divsc3(
// ARM: call { float, float } @__mulsc3(

void double_precision(_Complex double *x, _Complex double *y) {
  *x /= *y;
  *x *= *y;
}

// SYSV-LABEL: define {{.*}}@double_precision(
// SYSV: call { double, double } @__divdc3(
// SYSV: call { double, double } @__muldc3(
