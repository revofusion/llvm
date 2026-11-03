// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fsized-deallocation -fclangir -emit-cir %s -o %t
// RUN: FileCheck %s --input-file=%t --check-prefix=USES
// RUN: FileCheck %s --input-file=%t --check-prefix=DELETE

// Keep the object_lifetime_source fixture from Aeneas
// src/c_frontend/tests/CFrontendEndToEndCSnippetObligationTests.ml intact:
// reference deletion, returned references, and array-element field access must
// all survive native emission, as must the command and other field accesses.
struct Cmd { unsigned a; unsigned b; };
struct Obj {
  int x; int y;
  int get() const { return x; }
  int sum();
};
void consume(Obj *p);
Obj &global_ref();
int Obj::sum() { return x + y; }
extern "C" unsigned handle_command(const volatile void *cmd_data) {
  const volatile Cmd &c = *static_cast<const volatile Cmd *>(cmd_data);
  return c.a;
}
extern "C" unsigned handle_command_ptr(const volatile void *cmd_data) {
  const volatile Cmd *c = static_cast<const volatile Cmd *>(cmd_data);
  return c->a;
}
extern "C" int read_ptr_field(Obj *p) { return p->x; }
extern "C" void write_ptr_field(Obj *p) { p->x = 3; }
extern "C" int read_after_consume(Obj *p) { consume(p); return p->y; }
extern "C" int read_ref_field(const Obj &r) { return r.y; }
extern "C" int read_ref_after_delete(Obj &r) { delete &r; return r.y; }
extern "C" int returned_ref_field() { return global_ref().y; }
extern "C" int element_field(Obj *p) { return p[1].x; }

// USES: cir.func{{.*}} @handle_command(
// USES: cir.func{{.*}} @handle_command_ptr(
// USES: cir.func{{.*}} @read_ptr_field(
// USES: cir.func{{.*}} @write_ptr_field(
// USES: cir.func{{.*}} @read_after_consume(
// USES: cir.func{{.*}} @read_ref_field(
// USES: cir.func{{.*}} @read_ref_after_delete(
// USES: cir.call @_ZdlPvm(
// USES: cir.func{{.*}} @returned_ref_field(
// USES: cir.call @_Z10global_refv(
// USES: cir.func{{.*}} @element_field(
// DELETE: cir.func{{.*}} @_ZdlPvm(
// DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// DELETE-SAME: owner = "_ZdlPvm", role = "source"
// DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// DELETE-SAME: owner = "_ZdlPvm", role = "source"
