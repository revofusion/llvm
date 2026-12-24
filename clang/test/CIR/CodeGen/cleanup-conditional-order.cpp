// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

struct S {
  explicit S(int);
  ~S();
  int get();
};
void use(int);

// A temporary on the right side of || lives until the end of the
// full-expression.
void logical_or(bool c) { use(c || S(1).get()); }
// CIR-LABEL: cir.func {{.*}} @_Z10logical_orb
// CIR: %[[TMP:.*]] = cir.alloca "ref.tmp0"
// CIR: %[[ACTIVE:.*]] = cir.alloca "cleanup.cond"
// CIR: cir.cleanup.scope {
// CIR:   %[[FALSE:.*]] = cir.const #false
// CIR:   cir.store %[[FALSE]], %[[ACTIVE]]
// CIR:   cir.ternary
// CIR:     cir.call @_ZN1SC1Ei(%[[TMP]]
// CIR:   cir.call @_Z3usei
// CIR: } cleanup normal {
// CIR:   %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[ACTIVE]]
// CIR:   cir.if %[[IS_ACTIVE]] {
// CIR:     cir.call @_ZN1SD1Ev(%[[TMP]])
// LLVM-LABEL: define {{.*}} @_Z10logical_orb
// LLVM: call void @_ZN1SC1Ei
// LLVM: call void @_Z3usei
// LLVM: call void @_ZN1SD1Ev

// The flag of the temporary in the branch is reset inside the cleanup scope of
// the temporary in the condition, and not after it.
void condition() { use(S(1).get() ? S(2).get() : 0); }
// CIR-LABEL: cir.func {{.*}} @_Z9conditionv
// CIR: %[[TMP1:.*]] = cir.alloca "ref.tmp0"
// CIR: %[[TMP2:.*]] = cir.alloca "ref.tmp1"
// CIR: %[[ACTIVE:.*]] = cir.alloca "cleanup.cond"
// CIR: cir.call @_ZN1SC1Ei(%[[TMP1]]
// CIR: cir.cleanup.scope {
// CIR:   cir.cleanup.scope {
// CIR:     %[[FALSE:.*]] = cir.const #false
// CIR:     cir.store %[[FALSE]], %[[ACTIVE]]
// CIR:     cir.ternary
// CIR:       cir.call @_ZN1SC1Ei(%[[TMP2]]
// CIR:     cir.call @_Z3usei
// CIR:   } cleanup normal {
// CIR:     %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[ACTIVE]]
// CIR:     cir.if %[[IS_ACTIVE]] {
// CIR:       cir.call @_ZN1SD1Ev(%[[TMP2]])
// CIR: } cleanup normal {
// CIR:   cir.call @_ZN1SD1Ev(%[[TMP1]])

struct D {
  int a = S(1).get();
};

// A default member initializer is a full-expression of its own, also in a
// branch.
void nested_full_expression(bool c) { use(c ? D{}.a : 0); }
// CIR-LABEL: cir.func {{.*}} @_Z22nested_full_expressionb
// CIR: cir.ternary
// CIR:   cir.call @_ZN1SC1Ei
// CIR:   cir.cleanup.scope {
// CIR:   } cleanup normal {
// CIR:     cir.call @_ZN1SD1Ev
// CIR: }, false {
// CIR: cir.call @_Z3usei
// LLVM-LABEL: define {{.*}} @_Z22nested_full_expressionb
// LLVM: call void @_ZN1SC1Ei
// LLVM: call void @_ZN1SD1Ev
// LLVM: call void @_Z3usei

struct Order {
  int s;
  ~Order();
  bool operator<(int z) const;
};
struct K {
  Order operator<=>(const K &) const;
};

// The result of operator<=> is a temporary, although the source doesn't name
// it.
bool rewritten(bool c, K &a, K &b) { return c ? (a < b) : false; }
// CIR-LABEL: cir.func {{.*}} @_Z9rewrittenbR1KS0_
// CIR: cir.cleanup.scope {
// CIR:   cir.ternary
// CIR:     cir.call @_ZNK1KssERKS_
// CIR:     cir.call @_ZNK5OrderltEi
// CIR: } cleanup normal {
// CIR:   cir.if
// CIR:     cir.call @_ZN5OrderD1Ev
// LLVM-LABEL: define {{.*}} @_Z9rewrittenbR1KS0_
// LLVM: call {{.*}} @_ZNK1KssERKS_
// LLVM: call {{.*}} @_ZNK5OrderltEi
// LLVM: call void @_ZN5OrderD1Ev
