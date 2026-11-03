// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t
// RUN: FileCheck %s --input-file=%t --check-prefix=EXTERNAL
// RUN: FileCheck %s --input-file=%t --check-prefix=METHOD
// RUN: FileCheck %s --input-file=%t --check-prefix=EMPTY

extern int external(int, int);
int caller(int value) { return external(value, 0); }
// EXTERNAL: cir.func{{.*}} @_Z8externalii(
// EXTERNAL-SAME: function_scope_index = 0 : i64
// EXTERNAL-SAME: owner = "_Z8externalii", role = "source"
// EXTERNAL-SAME: function_scope_index = 1 : i64
// EXTERNAL-SAME: owner = "_Z8externalii", role = "source"

struct Object { int method(int); };
int caller(Object &object) { return object.method(1); }
// METHOD: cir.func{{.*}} @_ZN6Object6methodEi(
// METHOD-SAME: owner = "_ZN6Object6methodEi", role = "implicit_object"
// METHOD-SAME: function_scope_index = 0 : i64
// METHOD-SAME: owner = "_ZN6Object6methodEi", role = "source"

// Real source parameter storage must remain addressable even when a target ABI
// classifies this empty aggregate as Ignore. The standalone ABI test exercises
// that transform with injected classification (the pass has no production
// target classifier yet).
struct Empty {};
extern void sink(Empty *);
void address_taken(Empty e) { sink(&e); }
// EMPTY: cir.func{{.*}} @_Z13address_taken5Empty(
// EMPTY-SAME: owner = "_Z13address_taken5Empty", role = "source"
// EMPTY: %[[HOME:.*]] = cir.alloca "e"
// EMPTY-SAME: cir.parameter_identity
// EMPTY-SAME: owner = "_Z13address_taken5Empty", role = "source"
// EMPTY: cir.store {{.*}}, %[[HOME]]
// EMPTY-SAME: cir.parameter_initialization
// EMPTY: cir.call @_Z4sinkP5Empty(%[[HOME]])
