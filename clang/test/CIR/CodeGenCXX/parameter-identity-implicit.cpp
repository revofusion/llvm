// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o %t
// RUN: FileCheck %s --input-file=%t --check-prefix=COPY
// RUN: FileCheck %s --input-file=%t --check-prefix=MOVE
// RUN: FileCheck %s --input-file=%t --check-prefix=COPY-ASSIGN
// RUN: FileCheck %s --input-file=%t --check-prefix=MOVE-ASSIGN
// RUN: FileCheck %s --input-file=%t --check-prefix=INVOKER

// Nontrivial members force emission of the implicitly declared special members
// rather than allowing trivial aggregate copies to bypass their declarations.
struct Member {
  Member(const Member &);
  Member(Member &&);
  Member &operator=(const Member &);
  Member &operator=(Member &&);
};
struct Implicit { Member member; };
Implicit copy(const Implicit &value) { return value; }
Implicit move(Implicit &&value) { return static_cast<Implicit &&>(value); }
void copy_assign(Implicit &target, const Implicit &source) { target = source; }
void move_assign(Implicit &target, Implicit &&source) {
  target = static_cast<Implicit &&>(source);
}

// COPY: cir.func{{.*}} @_ZN8ImplicitC2ERKS_(
// COPY-SAME: owner = "_ZN8ImplicitC2ERKS_", role = "implicit_object"
// COPY-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// COPY-SAME: owner = "_ZN8ImplicitC2ERKS_", role = "source"
// MOVE: cir.func{{.*}} @_ZN8ImplicitC2EOS_(
// MOVE-SAME: owner = "_ZN8ImplicitC2EOS_", role = "implicit_object"
// MOVE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// MOVE-SAME: owner = "_ZN8ImplicitC2EOS_", role = "source"
// COPY-ASSIGN: cir.func{{.*}} @_ZN8ImplicitaSERKS_(
// COPY-ASSIGN-SAME: owner = "_ZN8ImplicitaSERKS_", role = "implicit_object"
// COPY-ASSIGN-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// COPY-ASSIGN-SAME: owner = "_ZN8ImplicitaSERKS_", role = "source"
// MOVE-ASSIGN: cir.func{{.*}} @_ZN8ImplicitaSEOS_(
// MOVE-ASSIGN-SAME: owner = "_ZN8ImplicitaSEOS_", role = "implicit_object"
// MOVE-ASSIGN-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// MOVE-ASSIGN-SAME: owner = "_ZN8ImplicitaSEOS_", role = "source"

// Conversion to a function pointer forces the compiler-created static invoker,
// whose parameters copy the source call operator's prototype coordinates.
using Callback = int (*)(int, int, int);
Callback callback() {
  return [](int a, int b, int c) { return a + b + c; };
}
// INVOKER: cir.func{{.*}} @[[INVOKER:[^ (]*__invoke[^ (]*]](
// INVOKER-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// INVOKER-SAME: owner = "[[INVOKER]]", role = "source"
// INVOKER-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// INVOKER-SAME: owner = "[[INVOKER]]", role = "source"
// INVOKER-SAME: function_scope_depth = 0 : i64, function_scope_index = 2 : i64
// INVOKER-SAME: owner = "[[INVOKER]]", role = "source"
