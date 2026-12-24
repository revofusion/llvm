// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s --check-prefix=META
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=PLAIN --implicit-check-not=ast_names_const_object

struct S {
  int a, b;
};

// The initializer writes to the alloca, the expression gets the marked address.
void scalar(int v) { *(int *)&(const int){v} = 2; }
// META-LABEL: cir.func{{.*}} @scalar
// META: %[[L:.*]] = cir.alloca ".compoundliteral"
// META: cir.store{{.*}} %[[L]] :
// META: %[[NAMED:.*]] = cir.cast bitcast %[[L]] {{.*}}ast_names_const_object
// META: cir.store{{.*}} %[[NAMED]] :

void array(int v) { *(int *)(const int[]){v, 1} = 2; }
// META-LABEL: cir.func{{.*}} @array
// META: %[[L:.*]] = cir.alloca ".compoundliteral"
// META: cir.cast bitcast %[[L]] {{.*}}ast_names_const_object

void record(int v) { ((struct S *)&(const struct S){v, 1})->b = 2; }
// META-LABEL: cir.func{{.*}} @record
// META: %[[L:.*]] = cir.alloca ".compoundliteral"
// META: cir.cast bitcast %[[L]] {{.*}}ast_names_const_object

// Without const, a compound literal can be modified. A pointer to const isn't
// const itself.
void writable(int v, const int *p) {
  *&(int){v} = 2;
  *(int[]){v, 1} = 2;
  (&(struct S){v, 1})->b = 2;
  *&(const int *){p} = 0;
}
// META-LABEL: cir.func{{.*}} @writable
// META-NOT: ast_names_const_object

// PLAIN: cir.func{{.*}} @scalar
