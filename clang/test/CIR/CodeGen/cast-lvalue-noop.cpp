// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --check-prefix=CIR --input-file=%t.cir %s
// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --check-prefix=LLVM --input-file=%t-cir.ll %s

// Test CK_NoOp lvalue conversions where the lowered CIR element type changes:
// 1. C++23 inherited static operator() object argument (Derived -> Base NoOp).
// 2. Complete-to-incomplete array bound removal (int[4] -> int[]).
// 3. Nested pointer-to-array bound removal (int(*)[4] -> int(*)[]).

struct CpoBase {
  static constexpr int operator()(int x) { return x + 1; }
};

struct CpoDerived : CpoBase {
  int payload;
};

inline constexpr CpoDerived cpo{};
CpoDerived &getDerived();

int testStaticOperatorConstexpr(int x) {
  return cpo(x);
}

// CIR-LABEL: cir.func {{.*}} @_Z27testStaticOperatorConstexpri
// CIR:   cir.call @_ZN7CpoBaseclEi
// LLVM-LABEL: define {{.*}} @_Z27testStaticOperatorConstexpri
// LLVM:   call noundef i32 @_ZN7CpoBaseclEi

int testStaticOperatorSideEffect(int x) {
  return getDerived()(x);
}

// CIR-LABEL: cir.func {{.*}} @_Z28testStaticOperatorSideEffecti
// CIR:   cir.call @_Z10getDerivedv
// CIR:   cir.call @_ZN7CpoBaseclEi
// LLVM-LABEL: define {{.*}} @_Z28testStaticOperatorSideEffecti
// LLVM:   call noundef nonnull align 4 dereferenceable(4) ptr @_Z10getDerivedv
// LLVM:   call noundef i32 @_ZN7CpoBaseclEi

int testArrayShrink(int (&a)[4]) {
  int (&b)[] = a;
  return b[0];
}

// CIR-LABEL: cir.func {{.*}} @_Z15testArrayShrinkRA4_i
// CIR:   cir.cast bitcast {{.*}} : !cir.ptr<!cir.array<!s32i x 4>> -> !cir.ptr<!cir.array<!s32i x 0>>
// LLVM-LABEL: define {{.*}} @_Z15testArrayShrinkRA4_i
// LLVM:   ret i32

int testPtrToArrayShrink(int (*&p)[4]) {
  int (*const &q)[] = p;
  return (*q)[0];
}

// CIR-LABEL: cir.func {{.*}} @_Z20testPtrToArrayShrinkRPA4_i
// CIR:   cir.cast bitcast {{.*}} : !cir.ptr<!cir.ptr<!cir.array<!s32i x 4>>> -> !cir.ptr<!cir.ptr<!cir.array<!s32i x 0>>>
// LLVM-LABEL: define {{.*}} @_Z20testPtrToArrayShrinkRPA4_i
// LLVM:   ret i32
