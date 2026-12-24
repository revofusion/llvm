// RUN: %clang_cc1 -triple i386-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefixes=CHECK,X86
// RUN: %clang_cc1 -triple armv7-unknown-linux-gnueabihf -std=c++20 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefixes=CHECK,ARM

// A member function pointer is two 32-bit words. The generic Itanium ABI marks
// a virtual function in the first word (1 + offset in the vtable), the ARM ABI
// in the lowest bit of the second one.
struct A {
  virtual int f();
  virtual int g();
  int h();
};
int (A::*vf)() = &A::f;
int (A::*vg)() = &A::g;
int (A::*nv)() = &A::h;

// X86-DAG: cir.global external @vf = #cir.const_record<{#cir.int<1>, #cir.int<0>}>
// X86-DAG: cir.global external @vg = #cir.const_record<{#cir.int<5>, #cir.int<0>}>
// ARM-DAG: cir.global external @vf = #cir.const_record<{#cir.int<0>, #cir.int<1>}>
// ARM-DAG: cir.global external @vg = #cir.const_record<{#cir.int<4>, #cir.int<1>}>
// CHECK-DAG: cir.global external @nv = #cir.const_record<{#cir.global_view<@_ZN1A1hEv>, #cir.int<0>}>
