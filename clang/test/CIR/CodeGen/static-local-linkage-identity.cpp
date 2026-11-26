// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu %s -fclangir -fclangir-aeneas-metadata -emit-cir -o - | FileCheck %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu %s -fclangir -emit-cir -o - | FileCheck %s --check-prefix=DEFAULT --implicit-check-not=ast_static_local_linkage_name
// DEFAULT: cir.global

struct D {};
template <class T> struct Bind {
  static const int *slot() { static constexpr int indices = 0; return &indices; }
};
const int *a() { return Bind<void (D::*)()>::slot(); }
const int *b() { return Bind<void (D::*)(int)>::slot(); }

// CHECK-DAG: cir.global {{.*}}@[[INT:_ZZN4BindIM1DFviEE4slotEvE7indices]] = {{.*}}ast_decl_usr = "c:@S@Bind># @F@slot#S@indices"{{.*}}ast_global_storage_kind = "variable", ast_static_local_linkage_name = "[[INT]]"
// CHECK-DAG: cir.global {{.*}}@[[VOID:_ZZN4BindIM1DFvvEE4slotEvE7indices]] = {{.*}}ast_decl_usr = "c:@S@Bind># @F@slot#S@indices"{{.*}}ast_global_storage_kind = "variable", ast_static_local_linkage_name = "[[VOID]]"
