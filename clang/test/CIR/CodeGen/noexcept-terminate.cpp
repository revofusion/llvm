// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fexceptions -fcxx-exceptions -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fexceptions -fcxx-exceptions -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t-noexc.cir
// RUN: FileCheck --input-file=%t-noexc.cir %s --check-prefix=NOEXC
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++14 -fexceptions -fcxx-exceptions -fclangir -emit-cir -verify -DTHROW_LIST %s -o /dev/null

// [except.spec]p5: std::terminate is called if an exception would leave a
// function with a non-throwing exception specification.

void mayThrow(int);
void cannotThrow() noexcept;

#ifndef THROW_LIST

// NOEXC-NOT: cir.try
// NOEXC-NOT: cir.eh.terminate

int plain(int k) noexcept {
  if (k)
    return 1;
  mayThrow(k);
  return 2;
}
// CIR-LABEL: cir.func {{.*}}@_Z5plaini(
// CIR:         cir.alloca "k"
// CIR:         cir.try {
// CIR:           cir.return
// CIR:           cir.call @_Z8mayThrowi(
// CIR:           cir.return
// CIR:         } unwind (%[[TOKEN:.*]]: !cir.eh_token
// CIR-NEXT:      cir.eh.terminate %[[TOKEN]] : !cir.eh_token
// CIR-NEXT:    }
// CIR-NEXT:    cir.unreachable
// LLVM-LABEL: define {{.*}}@_Z5plaini(
// LLVM:         invoke void @_Z8mayThrowi(
// LLVM:         landingpad { ptr, i32 }
// LLVM-NEXT:      catch ptr null
// LLVM:         call void @__clang_call_terminate(ptr
// LLVM-NEXT:    unreachable

// An exception that the inner handler doesn't match must not get out either.
#ifdef __cpp_exceptions
void inner() noexcept {
  try {
    mayThrow(8);
  } catch (long) {
  }
}
#endif
// LLVM-LABEL: define {{.*}}@_Z5innerv(
// LLVM:         invoke void @_Z8mayThrowi(
// LLVM:         landingpad { ptr, i32 }
// LLVM-NEXT:      catch ptr @_ZTIl
// LLVM-NEXT:      catch ptr null
// LLVM:         call void @__clang_call_terminate(ptr

// While b is destroyed because of an exception, a second one ends in the
// terminate block of the cleanup, not in the one of the function.
struct Throwing {
  ~Throwing() noexcept(false);
};
void twoCleanups() noexcept {
  Throwing a, b;
  mayThrow(9);
}
// LLVM-LABEL: define {{.*}}@_Z11twoCleanupsv(
// LLVM-COUNT-2: call void @__clang_call_terminate(ptr

// Nothing can throw here.
void quiet() noexcept { cannotThrow(); }
// CIR-LABEL: cir.func {{.*}}@_Z5quietv(
// CIR-NOT:     cir.try
// CIR:         cir.return

void mayLeave() noexcept(false) { mayThrow(1); }
// CIR-LABEL: cir.func {{.*}}@_Z8mayLeavev(
// CIR-NOT:     cir.try
// CIR:         cir.return

struct Base {
  virtual void f();
};
struct Derived : Base {
  void f() noexcept override;
};
void Derived::f() noexcept { mayThrow(2); }
// CIR-LABEL: cir.func {{.*}}@_ZN7Derived1fEv(
// CIR:         cir.try {
// CIR:         cir.eh.terminate

// A destructor is implicitly noexcept.
struct Guard {
  ~Guard();
};
Guard::~Guard() { mayThrow(3); }
// CIR-LABEL: cir.func {{.*}}@_ZN5GuardD2Ev(
// CIR:         cir.try {
// CIR:         cir.eh.terminate
// The complete destructor only calls the other one, which cannot throw.
// CIR-LABEL: cir.func {{.*}}@_ZN5GuardD1Ev(
// CIR-NOT:     cir.try
// CIR:         cir.return

struct Object {
  int i;
  Object() noexcept;
};
#ifdef __cpp_exceptions
Object::Object() noexcept try : i(0) {
  mayThrow(4);
} catch (int) {
}
#endif
// CIR-LABEL: cir.func {{.*}}@_ZN6ObjectC2Ev(
// CIR:         cir.try {
// CIR:           cir.try {
// CIR:             cir.call @_Z8mayThrowi(
// CIR:           } catch [type #cir.global_view<@_ZTIi>
// CIR:             cir.throw
// CIR:         } unwind
// CIR:           cir.eh.terminate

auto lambda = []() noexcept { mayThrow(5); };
void useLambda() { lambda(); }
// CIR-LABEL: cir.func {{.*}}@_ZNK3$_0clEv(
// CIR:         cir.try {
// CIR:         cir.eh.terminate

#else

void empty() throw() { mayThrow(6); }

void unused() throw(int) { cannotThrow(); }

// expected-error@+1 {{ClangIR code gen Not Yet Implemented: dynamic exception specification}}
void list() throw(int) { mayThrow(7); }

#endif
