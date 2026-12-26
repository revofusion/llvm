// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

int abs(int);
long labs(long);

int plain(int x) { return abs(x); }
// CIR-LABEL: cir.func{{.*}} @plain(
// CIR: cir.abs

__attribute__((no_builtin("abs"))) long one(int x) { return abs(x) + labs(x); }
// CIR-LABEL: cir.func{{.*}} @one(
// CIR: cir.call @abs(
// CIR: cir.abs

__attribute__((no_builtin)) long all(int x) { return abs(x) + labs(x); }
// CIR-LABEL: cir.func{{.*}} @all(
// CIR: cir.call @abs(
// CIR: cir.call @labs(

// Not a library function: there is no other implementation to call.
__attribute__((no_builtin)) int own(int x) { return __builtin_popcount(x); }
// CIR-LABEL: cir.func{{.*}} @own(
// CIR: cir.popcount
