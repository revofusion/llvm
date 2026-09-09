// RUN: %clang_cc1 -triple i386-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=X86
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=X64

// The physical layout of a typed pointer comes from target DLTI, not the
// compiler host. This also protects MethodType's pre-ABI pointer-pair layout;
// literal-aggregate-storage-layout.cpp exercises that nested conversion.
struct PointerHolder {
  void *pointer;
  char tail;
};
PointerHolder pointer_holder{};
void *read_pointer() { return pointer_holder.pointer; }

// X86: record_usr = "c:@S@PointerHolder", representation = "complete", size_bytes = 8 : i64, slots = [{index = 0 : i64, kind = "field_storage", offset_bytes = 0 : i64, size_bytes = 4 : i64, type = {{[^}]+}}}, {index = 1 : i64, kind = "field_storage", offset_bytes = 4 : i64, size_bytes = 1 : i64
// X64: record_usr = "c:@S@PointerHolder", representation = "complete", size_bytes = 16 : i64, slots = [{index = 0 : i64, kind = "field_storage", offset_bytes = 0 : i64, size_bytes = 8 : i64, type = {{[^}]+}}}, {index = 1 : i64, kind = "field_storage", offset_bytes = 8 : i64, size_bytes = 1 : i64
