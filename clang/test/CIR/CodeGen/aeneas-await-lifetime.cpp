// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fcxx-exceptions -fexceptions -fclangir -fclangir-aeneas-metadata -emit-cir -I%S/../../CodeGenCoroutines/Inputs %s -o - | FileCheck %s

#include "coroutine.h"

struct Task {
  struct promise_type {
    Task get_return_object();
    std::suspend_never initial_suspend() noexcept;
    std::suspend_never final_suspend() noexcept;
    void return_void();
    void unhandled_exception();
  };
};
struct Awaiter {
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  void await_resume();
};
struct T {
  T(int);
  ~T();
};
struct A {
  T a;
  int b;
};
int use(const A &);

// The regions of cir.await have to stay a single block, so the end of the
// temporary handle has no scope there, although await_suspend() can throw.
Task await_throwing() { co_await Awaiter(); }
// CHECK-LABEL: cir.func coroutine {{.*}} @_Z14await_throwingv
// CHECK: cir.await(user, ready : {
// CHECK: }, suspend : {
// CHECK-NOT: cir.cleanup.scope
// CHECK: cir.lifetime.start %[[HANDLE:[0-9]+]]
// CHECK-NOT: cir.cleanup.scope
// CHECK: cir.call @_ZN7Awaiter13await_suspend
// CHECK-NOT: cir.cleanup.scope
// CHECK: cir.lifetime.end %[[HANDLE]]
// CHECK: }, resume : {

// co_return leaves the expression, so it destroys the finished member.
Task leave(bool c) { use(A{T(1), ({ if (c) co_return; 2; })}); }
// CHECK-LABEL: cir.func coroutine {{.*}} @_Z5leaveb
// CHECK: %[[PARTIAL:[0-9]+]] = cir.alloca "cleanup.isactive"
// CHECK: cir.cleanup.scope {
// CHECK:   cir.co_return
// CHECK: } cleanup all {
// CHECK:   %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[PARTIAL]]
// CHECK:   cir.if %[[IS_ACTIVE]] {
// CHECK:     cir.call @_ZN1TD1Ev
