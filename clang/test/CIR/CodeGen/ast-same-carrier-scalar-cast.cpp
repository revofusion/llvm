// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s

enum class WireCode : int { Zero, One };
extern WireCode wire_code();

extern "C" void store_wire(int *out) { *out = static_cast<int>(wire_code()); }

// CHECK-LABEL: cir.func {{.*}}@store_wire(
// CHECK: cir.cast integral
// CHECK-SAME: cast_kind = "IntegralCast"
// CHECK-SAME: result_type_spelling = "int"
// CHECK-SAME: source_type_spelling = "{{(enum )?}}WireCode"

extern "C" void store_word(unsigned long *out, unsigned long long input) {
  *out = static_cast<unsigned long>(input);
}

// CHECK-LABEL: cir.func {{.*}}@store_word(
// CHECK: cir.cast integral
// CHECK-SAME: cast_kind = "IntegralCast"
// CHECK-SAME: result_type_spelling = "unsigned long"
// CHECK-SAME: source_type_spelling = "unsigned long long"
