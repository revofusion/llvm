// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fcxx-exceptions -fexceptions -fclangir -emit-cir %s -o - | FileCheck %s --check-prefixes=CIR,EH
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefixes=CIR,NOEH

struct T {
  T(int);
  ~T();
};
int use(const T (&)[2]);

// A jump out of the expression destroys the finished elements of an array.
int array(bool c) { return use({T(1), T(({ if (c) return 1; 2; }))}); }
// CIR-LABEL: cir.func {{.*}} @_Z5arrayb
// CIR: %[[PARTIAL:.*]] = cir.alloca "cleanup.isactive"
// CIR: cir.cleanup.scope {
// CIR:   cir.return
// EH: } cleanup all {
// NOEH: } cleanup normal {
// CIR:   %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[PARTIAL]]
// CIR:   cir.if %[[IS_ACTIVE]] {
// CIR:     cir.call @_ZN1TD1Ev
