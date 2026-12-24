// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-cir -clangir-disable-passes %s -o %t-before.cir
// RUN: FileCheck --input-file=%t-before.cir %s --check-prefix=BEFORE
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

// If the destructor of an element throws, the elements before it still have to
// be destroyed.

struct Throwing {
  int k;
  ~Throwing() noexcept(false);
};

struct Quiet {
  int k;
  ~Quiet();
};

void constant() { Throwing a[3]; }

// BEFORE-LABEL: cir.func {{.*}} @_Z8constantv()
// BEFORE:         cir.array.dtor %{{.*}} : !cir.ptr<!cir.array<!rec_Throwing x 3>> dtor_may_throw {

// CIR-LABEL: cir.func {{.*}} @_Z8constantv()
// CIR:         } cleanup all {
// CIR:           cir.cleanup.scope {
// CIR:             cir.do {
// CIR:               cir.call @_ZN8ThrowingD1Ev
// CIR:           } cleanup eh {
// CIR:             cir.do {
// CIR:               cir.call @_ZN8ThrowingD1Ev
// CIR:         cir.return

void variable(int n) { Throwing a[n]; }

// BEFORE-LABEL: cir.func {{.*}} @_Z8variablei(
// BEFORE:         cir.array.dtor %{{.*}}, %{{.*}} : !cir.ptr<!rec_Throwing>, !u64i dtor_may_throw {

void quiet() { Quiet a[3]; }

// BEFORE-LABEL: cir.func {{.*}} @_Z5quietv()
// BEFORE:         cir.array.dtor %{{.*}} : !cir.ptr<!cir.array<!rec_Quiet x 3>> {

void may_throw();
void in_flight() {
  Throwing a[3];
  may_throw();
}

// On the normal path a throwing destructor unwinds to the destruction of the
// remaining elements. While an exception is in flight it calls std::terminate.

// LLVM-LABEL: define {{.*}} @_Z9in_flightv()
// LLVM:         invoke void @_Z9may_throwv()
// LLVM-NEXT:      to label %{{.*}} unwind label %[[IN_FLIGHT:.*]]
// LLVM:         invoke void @_ZN8ThrowingD1Ev(
// LLVM-NEXT:      to label %{{.*}} unwind label %[[REST:.*]]
// LLVM:       [[REST]]:
// LLVM-NEXT:    landingpad { ptr, i32 }
// LLVM-NEXT:      cleanup
// LLVM:         invoke void @_ZN8ThrowingD1Ev(
// LLVM-NEXT:      to label %{{.*}} unwind label %[[TERMINATE:.*]]
// LLVM:         resume { ptr, i32 }
// LLVM:       [[TERMINATE]]:
// LLVM-NEXT:    landingpad { ptr, i32 }
// LLVM-NEXT:      catch ptr null
// LLVM:         call void @__clang_call_terminate(
// LLVM:       [[IN_FLIGHT]]:
// LLVM-NEXT:    landingpad { ptr, i32 }
// LLVM-NEXT:      cleanup
// LLVM:         invoke void @_ZN8ThrowingD1Ev(
// LLVM-NEXT:      to label %{{.*}} unwind label %[[TERMINATE2:.*]]
// LLVM-NOT:     @_ZN8ThrowingD1Ev
// LLVM:         resume { ptr, i32 }
// LLVM:       [[TERMINATE2]]:
// LLVM-NEXT:    landingpad { ptr, i32 }
// LLVM-NEXT:      catch ptr null
// LLVM:         call void @__clang_call_terminate(
// LLVM:         ret void
