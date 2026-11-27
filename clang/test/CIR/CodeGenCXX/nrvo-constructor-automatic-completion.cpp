// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s

struct Item {
  int value;
  Item();
  Item(const Item &other);
  ~Item();
  Item make(int x) const;
  Item select(int mode) const;
};

Item Item::select(int mode) const {
  if (mode == 0) {
    return {};
  }
  if (mode == 1) {
    Item factory = this->make(mode);
    factory.value += 1;
    return factory;
  }
  if (mode == 2) {
    Item copied = *this;
    copied.value += 2;
    return copied;
  }
  Item fallback = *this;
  fallback.value += 3;
  return fallback;
}

// CHECK-LABEL: cir.func{{.*}} @_ZNK4Item6selectEi(
// CHECK: cir.alloca "__retval"
// CHECK-NOT: ast_automatic_object_identity
// CHECK: cir.call @_ZN4ItemC{{[12]}}Ev(
// CHECK-NOT: ast_automatic_object_completion
// CHECK: cir.store{{.*}}ast_automatic_object_completion = {{.*}}declaration_usr = "{{[^"]*}}@factory"{{.*}}requires_observed_constructor_call = false
// CHECK: cir.call @_ZN4ItemC{{[12]}}ERKS_(
// CHECK-SAME: ast_automatic_object_completion = {{.*}}declaration_usr = "{{[^"]*}}@copied"{{.*}}requires_observed_constructor_call = true
// CHECK: ast_conditional_cleanup_identities = [{{.*}}declaration_usr = "{{[^"]*}}@copied"{{.*}}requires_observed_constructor_call = true
// CHECK: cir.call @_ZN4ItemC{{[12]}}ERKS_(
// CHECK-SAME: ast_automatic_object_completion = {{.*}}declaration_usr = "{{[^"]*}}@fallback"{{.*}}requires_observed_constructor_call = true
// CHECK: ast_conditional_cleanup_identities = [{{.*}}declaration_usr = "{{[^"]*}}@fallback"{{.*}}requires_observed_constructor_call = true
