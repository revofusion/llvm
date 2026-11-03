// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir -fclangir-aeneas-metadata %s -o %t.cir
// RUN: FileCheck %s --input-file=%t.cir
// RUN: cir-opt %t.cir --emit-bytecode | cir-opt --verify-roundtrip | FileCheck %s

// The source declaration owns the nested method class and signature. ABI
// lowering deliberately converts the witness TypeAttrs as well as executable
// types; consumers must compare the physical result to the shared ABI helper.
struct Receiver {
  int invoke();
  int (Receiver::*nested)();
};
using Method = int (Receiver::*)();
struct Holder { Method method; };

extern "C" bool nested_method_witness(Method Holder::*value) {
  return value == nullptr;
}

// CHECK-DAG: ![[SIGNED:[a-zA-Z0-9_]+]] = !cir.int<s, 64>
// CHECK-DAG: ![[UNSIGNED:[a-zA-Z0-9_]+]] = !cir.int<u, 64>
// CHECK-DAG: ![[METHOD:[a-zA-Z0-9_]+]] = !cir.struct<{![[UNSIGNED]], ![[SIGNED]]}>
// CHECK-DAG: ![[RECEIVER:[a-zA-Z0-9_]+]] = !cir.struct<"Receiver" {![[METHOD]]}>
// CHECK-DAG: ![[HOLDER:[a-zA-Z0-9_]+]] = !cir.struct<"Holder" {![[METHOD]]}>
// CHECK-LABEL: cir.func{{.*}} @nested_method_witness(
// CHECK-SAME: %arg0: ![[SIGNED]]
// CHECK-SAME: cir.ast_member_pointer = {
// CHECK-SAME: class_type = ![[HOLDER]]
// CHECK-SAME: kind = "data"
// CHECK-SAME: pointee_type = ![[METHOD]]
// CHECK-SAME: target_record_usr = "c:@S@Holder"
