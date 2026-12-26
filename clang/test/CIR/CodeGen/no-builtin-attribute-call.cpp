// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

extern "C" int abs(int);
extern "C" long labs(long);
extern "C" long long llabs(long long);

__attribute__((no_builtin("abs", "labs"))) long several(int x) { return abs(x) + labs(x) + llabs(x); }
// CIR-LABEL: cir.func{{.*}} @_Z7severali(
// CIR: cir.call @abs(
// CIR: cir.call @labs(
// CIR: cir.abs

struct S {
  __attribute__((no_builtin("abs"))) int with(int x) { return abs(x); }
  int without(int x) { return abs(x); }
};
int methods(S &s, int x) { return s.with(x) + s.without(x); }
// CIR-LABEL: cir.func{{.*}} @_ZN1S4withEi(
// CIR: cir.call @abs(
// CIR-LABEL: cir.func{{.*}} @_ZN1S7withoutEi(
// CIR: cir.abs

template <class T> __attribute__((no_builtin("abs"))) T instance(T x) { return abs(x); }
template int instance<int>(int);
// CIR-LABEL: cir.func{{.*}} @_Z8instanceIiET_S0_(
// CIR: cir.call @abs(

// The attribute belongs to one body: not to a lambda in it, nor to the function around a lambda.
__attribute__((no_builtin("abs"))) int outer(int x) {
  return [](int y) { return abs(y); }(x) + abs(x);
}
// CIR-LABEL: cir.func{{.*}} @_ZZ5outeriENK3$_0clEi(
// CIR: cir.abs
// CIR-LABEL: cir.func{{.*}} @_Z5outeri(
// CIR: cir.call @abs(

int inner(int x) {
  return [](int y) __attribute__((no_builtin("abs"))) { return abs(y); }(x) + abs(x);
}
// CIR-LABEL: cir.func{{.*}} @_ZZ5inneriENK3$_0clEi(
// CIR: cir.call @abs(
// CIR-LABEL: cir.func{{.*}} @_Z5inneri(
// CIR: cir.abs

// Nor to a function that is inlined into it, or the other way round.
__attribute__((always_inline)) inline int builtin(int x) { return abs(x); }
__attribute__((always_inline, no_builtin("abs"))) inline int library(int x) { return abs(x); }
__attribute__((no_builtin("abs"))) int calls_builtin(int x) { return builtin(x); }
int calls_library(int x) { return library(x); }
// CIR-LABEL: cir.func{{.*}} @_Z7builtini(
// CIR: cir.abs
// CIR-LABEL: cir.func{{.*}} @_Z13calls_builtini(
// CIR: cir.call @_Z7builtini(
// CIR-LABEL: cir.func{{.*}} @_Z7libraryi(
// CIR: cir.call @abs(
// CIR-LABEL: cir.func{{.*}} @_Z13calls_libraryi(
// CIR: cir.call @_Z7libraryi(
