// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fexceptions -fcxx-exceptions -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --check-prefix=CIR --input-file=%t.cir %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fexceptions -fcxx-exceptions -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --check-prefix=LLVM --input-file=%t-cir.ll %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fexceptions -fcxx-exceptions -emit-llvm %s -o %t.ll
// RUN: FileCheck --check-prefix=LLVM --input-file=%t.ll %s

// An exception from the initializer must release the guard, so that the next
// call tries again.
struct Ctor {
  Ctor();
};

void use() { static Ctor c; }

// CIR-LABEL: cir.func {{.*}}@_Z3usev()
// CIR:   cir.call @__cxa_guard_acquire
// CIR:   cir.cleanup.scope {
// CIR:     cir.call @_ZN4CtorC1Ev
// CIR:     cir.yield
// CIR:   } cleanup eh {
// CIR:     cir.call @__cxa_guard_abort({{.*}}) nothrow
// CIR:     cir.yield
// CIR:   }
// CIR:   cir.call @__cxa_guard_release

// LLVM-LABEL: define {{.*}}void @_Z3usev()
// LLVM:   invoke void @_ZN4CtorC1Ev
// LLVM:           to label %{{.*}} unwind label %{{.*}}
// LLVM:   landingpad { ptr, i32 }
// LLVM-NEXT:   cleanup
// LLVM:   call void @__cxa_guard_abort(ptr @_ZGVZ3usevE1c)
// LLVM:   resume { ptr, i32 }
