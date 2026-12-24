// RUN: %clang_cc1 -triple i386-unknown-linux-gnu -std=c++20 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=BIT32
// RUN: %clang_cc1 -triple armv7-unknown-linux-gnueabihf -std=c++20 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=BIT32
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=BIT64

// VPtrType and DataMemberType must query target DLTI for pointer size and ABI
// alignment so 32-bit records containing vptrs or data-member pointers match
// Clang's ASTRecordLayout across CXXABILoweringPass.
struct Poly {
  virtual int f() { return 3; }
};
int call_virtual() {
  Poly a;
  Poly &r = a;
  return r.f();
}

struct Target {
  int x;
};
struct MemberHolder {
  int Target::*mp;
  char tail;
};
int read_member(Target &t, MemberHolder h) {
  return t.*(h.mp);
}

// BIT32-DAG: record_usr = "c:@S@Poly", representation = "complete", size_bytes = 4 : i64, slots = [{index = 0 : i64, kind = "vptr", offset_bytes = 0 : i64, size_bytes = 4 : i64, type = !cir.vptr}]
// BIT32-DAG: record_usr = "c:@S@MemberHolder", representation = "complete", size_bytes = 8 : i64, slots = [{index = 0 : i64, kind = "field_storage", offset_bytes = 0 : i64, size_bytes = 4 : i64, type = !s32i}, {index = 1 : i64, kind = "field_storage", offset_bytes = 4 : i64, size_bytes = 1 : i64
// BIT64-DAG: record_usr = "c:@S@Poly", representation = "complete", size_bytes = 8 : i64, slots = [{index = 0 : i64, kind = "vptr", offset_bytes = 0 : i64, size_bytes = 8 : i64, type = !cir.vptr}]
// BIT64-DAG: record_usr = "c:@S@MemberHolder", representation = "complete", size_bytes = 16 : i64, slots = [{index = 0 : i64, kind = "field_storage", offset_bytes = 0 : i64, size_bytes = 8 : i64, type = !s64i}, {index = 1 : i64, kind = "field_storage", offset_bytes = 8 : i64, size_bytes = 1 : i64
