// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple i386-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=X86

// An ABI-created member-function-pointer tuple has physical slots but no
// Clang fields. Both a materialized reference temporary and a tuple nested in
// source-owned storage must use the same exact physical layout descriptor.
struct Target {
  void method();
};
using Method = void (Target::*)();
void consume(const Method &);
void temporary() { consume(&Target::method); }
struct Holder {
  Method methods[2];
};
Holder holder{};

// CHECK: physical_aggregates = [{alignment_bytes = 8 : i64, is_union = false, kind = "literal_aggregate", padding = [], size_bytes = 16 : i64, slots = [{index = 0 : i64, kind = "storage", offset_bytes = 0 : i64, size_bytes = 8 : i64, type = {{[^}]+}}}, {index = 1 : i64, kind = "storage", offset_bytes = 8 : i64, size_bytes = 8 : i64, type = {{[^}]+}}}], type = {{[^]]+}}}]
// CHECK-SAME: records = [
// CHECK-SAME: version = 2 : i64
// CHECK: cir.alloca "ref.tmp
// CHECK: ast_materialize_temporary_identity

// X86: physical_aggregates = [{alignment_bytes = 4 : i64, is_union = false, kind = "literal_aggregate", padding = [], size_bytes = 8 : i64, slots = [{index = 0 : i64, kind = "storage", offset_bytes = 0 : i64, size_bytes = 4 : i64, type = {{[^}]+}}}, {index = 1 : i64, kind = "storage", offset_bytes = 4 : i64, size_bytes = 4 : i64, type = {{[^}]+}}}], type = {{[^]]+}}}]
// X86-SAME: version = 2 : i64
