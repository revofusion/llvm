// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -x c %s -o - | FileCheck %s --check-prefixes=COMMON,C
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -x c++ -std=c++17 %s -o - | FileCheck %s --check-prefixes=COMMON,CXX

int file_cell = 1;
extern int file_alias __attribute__((alias("file_cell")));
extern int external_cell;
int first(void) { static int cell = 2; return cell + external_cell; }
int second(void) { static int cell = 3; return cell; }

// COMMON-DAG: cir.global {{.*}}@file_cell {{.*}}ast_decl_usr = "c:@file_cell"
// COMMON-DAG: cir.global {{.*}}@external_cell {{.*}}ast_decl_usr = "c:@external_cell"
// COMMON-DAG: cir.global {{.*}}@file_alias {{.*}}ast_decl_usr = "c:@file_alias"
// C-DAG: cir.global {{.*}}@first.cell {{.*}}ast_decl_usr = "c:ast-global-var-usr.c@{{[0-9]+}}@F@first@cell"
// C-DAG: cir.global {{.*}}@second.cell {{.*}}ast_decl_usr = "c:ast-global-var-usr.c@{{[0-9]+}}@F@second@cell"
// CXX-DAG: cir.global {{.*}}@_ZZ5firstvE4cell {{.*}}ast_decl_usr = "[[FIRST_USR:c:ast-global-var-usr.c@[0-9]+@F@first#@cell]]"{{.*}}ast_global_initializer_kind = "static"{{.*}}declaration_usr = "[[FIRST_USR]]"
// CXX-DAG: cir.global {{.*}}@_ZZ6secondvE4cell {{.*}}ast_decl_usr = "[[SECOND_USR:c:ast-global-var-usr.c@[0-9]+@F@second#@cell]]"{{.*}}ast_global_initializer_kind = "static"{{.*}}declaration_usr = "[[SECOND_USR]]"

#ifdef __cplusplus
struct Pair { int value; };
int spill() {
  constexpr Pair item{7};
  auto lambda = [] { return item.value; };
  return lambda();
}
// CXX-DAG: cir.global {{.*}}@__const._Z5spillv.item {{.*}}ast_decl_usr = "c:ast-global-var-usr.c@{{[0-9]+}}@F@spill#@item"{{.*}}ast_global_storage_kind = "initializer_copy"
struct Owner { static int cell; };
int Owner::cell = 4;
template <typename T> int templated() { static int cell = 5; return cell; }
int instantiate() { return templated<int>(); }
int lambda_owner() { auto lambda = [] { static int cell = 6; return cell; }; return lambda(); }
// CXX-DAG: cir.global {{.*}}@_ZN5Owner4cellE {{.*}}ast_decl_usr = "c:@S@Owner@cell"
// CXX-DAG: cir.global {{.*}}@_ZZ9templatedIiEivE4cell {{.*}}ast_decl_usr = "{{[^"]+}}@F@templated<#I>#@cell"
// CXX-DAG: cir.global {{.*}}@_ZZZ12lambda_ownervENK3$_0clEvE4cell {{.*}}ast_decl_usr = "{{[^"]+}}@cell"
#endif
