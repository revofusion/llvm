// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck %s --check-prefix=CALL --input-file=%t.cir
// RUN: FileCheck %s --check-prefix=DELETE --input-file=%t.cir
// RUN: FileCheck %s --check-prefix=CTOR --input-file=%t.cir
// RUN: FileCheck %s --check-prefix=DTOR --input-file=%t.cir

extern "C" void released(void *);
struct LocalFinal final {
  virtual ~LocalFinal() {}
  static void operator delete(void *p) noexcept { released(p); }
};
extern "C" void delete_local_final(LocalFinal *p) { delete p; }
// CALL-LABEL: @delete_local_final(
// CALL: cir.cmp ne
// CALL-NOT: cir.vtable.get_virtual_fn_addr
// CALL: cir.call @_ZN10LocalFinalD0Ev(

// The deleting entry point must remain distinct from complete/base destruction,
// and must execute the class-specific deallocation function.
// DELETE-LABEL: cir.func {{.*}} @_ZN10LocalFinalD0Ev(
// DELETE: cir.call @_ZN10LocalFinalD{{[12]}}Ev(
// DELETE: cir.call @_ZN10LocalFinaldlEPv(

struct LocalMethod {
  virtual int value() final { return 17; }
};
extern "C" int final_method(LocalMethod *p) { return p->value(); }
// CALL-LABEL: @final_method(
// CALL-NOT: cir.vtable.get_virtual_fn_addr
// CALL: cir.call @_ZN11LocalMethod5valueEv(

struct LocalExact {
  virtual int value() { return 23; }
};
extern "C" int exact_object() {
  LocalExact object;
  return object.value();
}
// CALL-LABEL: @exact_object(
// CALL-NOT: cir.vtable.get_virtual_fn_addr
// CALL: cir.call @_ZN10LocalExact5valueEv(
extern "C" int open_object(LocalExact *p) { return p->value(); }
// CALL-LABEL: @open_object(
// CALL: cir.vtable.get_virtual_fn_addr
// CALL: cir.call %

struct LocalLifetime {
  LocalLifetime(LocalLifetime *other);
  virtual ~LocalLifetime();
  virtual int value() { return 31; }
};
extern "C" void observed(int);
LocalLifetime::LocalLifetime(LocalLifetime *other) {
  observed(value());
  observed(other->value());
}
// CTOR-LABEL: cir.func {{.*}} @_ZN13LocalLifetimeC2EPS_(
// CTOR: cir.call @_ZN13LocalLifetime5valueEv(
// CTOR: cir.vtable.get_virtual_fn_addr
// CTOR: cir.call %
LocalLifetime::~LocalLifetime() { observed(value()); }
// DTOR-LABEL: cir.func {{.*}} @_ZN13LocalLifetimeD2Ev(
// DTOR-NOT: cir.vtable.get_virtual_fn_addr
// DTOR: cir.call @_ZN13LocalLifetime5valueEv(

struct LocalOpenDelete {
  virtual ~LocalOpenDelete() {}
};
extern "C" void delete_open(LocalOpenDelete *p) { delete p; }
// CALL-LABEL: @delete_open(
// CALL: cir.vtable.get_virtual_fn_addr
// CALL: cir.call %
