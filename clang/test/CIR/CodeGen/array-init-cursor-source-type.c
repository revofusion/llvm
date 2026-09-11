// RUN: %clang_cc1 -std=c11 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// Exercise the aggregate scalar-fill cursor, not a source pointer declaration.
typedef unsigned int word;
unsigned int plain(unsigned int tag) {
  struct { unsigned int tag; word words[4]; } value = { tag, { 0 } };
  return value.words[3];
}
unsigned int qualified(unsigned int tag) {
  struct { unsigned int tag; volatile word words[4]; } value = { tag, { 0 } };
  return value.words[3];
}

// CHECK-LABEL: cir.func{{.*}} @plain(
// CHECK: cir.alloca {{.*}} : !cir.ptr<[[PLAIN_STORAGE:!cir.ptr<.*>]]> {{.*}}ast_array_init_cursor = {
// CHECK-SAME: expression_ordinal = {{[0-9]+}} : i64
// CHECK-SAME: function = @plain
// CHECK-SAME: source_type = [{{.*}}is_atomic = false{{.*}}is_volatile = false{{.*}}kind = "pointer"{{.*}}is_volatile = false{{.*}}kind = "value"
// CHECK-SAME: storage_schema = [[PLAIN_STORAGE]]
// CHECK-LABEL: cir.func{{.*}} @qualified(
// CHECK: cir.alloca {{.*}} : !cir.ptr<[[QUALIFIED_STORAGE:!cir.ptr<.*>]]> {{.*}}ast_array_init_cursor = {
// CHECK-SAME: expression_ordinal = {{[0-9]+}} : i64
// CHECK-SAME: function = @qualified
// CHECK-SAME: source_type = [{{.*}}is_atomic = false{{.*}}is_volatile = false{{.*}}kind = "pointer"{{.*}}is_volatile = true{{.*}}kind = "value"
// CHECK-SAME: storage_schema = [[QUALIFIED_STORAGE]]
