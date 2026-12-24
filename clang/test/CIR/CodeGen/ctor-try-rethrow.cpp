// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fexceptions -fcxx-exceptions -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fexceptions -fcxx-exceptions -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fexceptions -fcxx-exceptions -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

// [except.handle]p14: the exception is rethrown if control reaches the end of a
// handler of the function-try-block of a constructor.

int fail();
void handled(int);

struct FallsThrough {
  int i;
  FallsThrough();
};

FallsThrough::FallsThrough() try : i(fail()) {
} catch (int k) {
  handled(k);
} catch (...) {
}
// CIR-LABEL: @_ZN12FallsThroughC2Ev(
// CIR:         cir.call @_Z7handledi(
// CIR-NEXT:    cir.throw
// CIR-NEXT:    cir.unreachable
// CIR:         cir.end_catch
// CIR:         cir.begin_catch
// CIR-NEXT:    cir.cleanup.scope {
// CIR-NEXT:      cir.throw
// CIR-NEXT:      cir.unreachable
// CIR:         cir.end_catch
// LLVM-LABEL: define {{.*}}@_ZN12FallsThroughC2Ev(
// LLVM-COUNT-2: invoke void @__cxa_rethrow()

// The handler already ends in a throw. The rethrow after it is dead.
struct Throws {
  int i;
  Throws();
};

Throws::Throws() try : i(fail()) {
} catch (int) {
  throw;
}
// CIR-LABEL: @_ZN6ThrowsC2Ev(
// CIR:         cir.throw
// CIR-NEXT:    cir.unreachable
// CIR-NEXT:  ^bb{{[0-9]+}}:  // no predecessors
// CIR-NEXT:    cir.throw
// LLVM-LABEL: define {{.*}}@_ZN6ThrowsC2Ev(
// LLVM:         invoke void @__cxa_rethrow()

// The end of the handler can be reached through a label after a throw.
struct Jumps {
  int i;
  Jumps(int k);
};

Jumps::Jumps(int k) try : i(fail()) {
} catch (int) {
  if (k)
    goto end;
  throw 5;
end:;
}
// CIR-LABEL: @_ZN5JumpsC2Ei(
// CIR:         cir.goto "end"
// CIR:         cir.throw %{{.*}} :
// CIR-NEXT:    cir.unreachable
// CIR:         cir.label "end"
// CIR:         cir.throw
// CIR-NEXT:    cir.unreachable
// LLVM-LABEL: define {{.*}}@_ZN5JumpsC2Ei(
// LLVM-DAG:     invoke void @__cxa_throw(
// LLVM-DAG:     invoke void @__cxa_rethrow()

// Only the function-try-block of a constructor rethrows.
struct Nested {
  Nested();
};

Nested::Nested() {
  try {
    fail();
  } catch (...) {
    handled(0);
  }
}
// CIR-LABEL: @_ZN6NestedC2Ev(
// CIR-NOT:     cir.throw
// LLVM-LABEL: define {{.*}}@_ZN6NestedC2Ev(
// LLVM-NOT:     __cxa_rethrow

void function() try {
  fail();
} catch (...) {
  handled(1);
}
// CIR-LABEL: @_Z8functionv(
// CIR-NOT:     cir.throw
// CIR:         cir.return
// LLVM-LABEL: define {{.*}}@_Z8functionv(
// LLVM-NOT:     invoke void @__cxa_rethrow
