// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=META --implicit-check-not='cir.cast int_to_ptr'
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=ABI --implicit-check-not='cir.get_method'
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-llvm %s -o - | FileCheck %s --check-prefix=LLVM

struct Receiver {
  int f() { return 7; }
};
using Method = int (Receiver::*)();

int invoke_copy(Receiver &receiver, const Method &source) {
  Method copied;
  __builtin_memcpy(&copied, &source, sizeof copied);
  return (receiver.*copied)();
}

int method_pointer_copy_invoke() {
  Receiver receiver;
  return invoke_copy(receiver, &Receiver::f);
}

// Standalone smoke executable must construct, copy, resolve and invoke, not
// merely demonstrate that byte copying completed.
int main() { return method_pointer_copy_invoke() == 7 ? 0 : 1; }

// META-LABEL: cir.func{{.*}} @_Z11invoke_copy
// META: cir.get_method
// META-SAME: abi = {
// META-SAME: adjustment_offset_bytes = 8 : i64
// META-SAME: adjustment_size_bytes = 8 : i64
// META-SAME: class_type =
// META-SAME: function_offset_bytes = 0 : i64
// META-SAME: function_size_bytes = 8 : i64
// META-SAME: function_type =
// META-SAME: kind = "itanium"
// META-SAME: storage_type =
// META-SAME: virtual_bit = "function"
// META-SAME: original_method_type =
// META: cir.call %
// ABI-LABEL: cir.func{{.*}} @_Z11invoke_copy
// ABI: cir.cast int_to_ptr
// ABI: cir.call %
// LLVM-LABEL: define{{.*}} @_Z11invoke_copy
// LLVM: inttoptr
// LLVM: call{{.*}} %
