// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fcxx-exceptions -fexceptions -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fcxx-exceptions -fexceptions -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

struct S {
  explicit S(int);
  ~S();
  int get();
};
int use(int, int);

// An exception from the second constructor and one from use() run the same
// destructor of the first temporary. Both landing pads need the handler behind
// it, or the unwinder doesn't find it and calls std::terminate.
int shared() {
  try {
    return use(S(1).get(), S(2).get());
  } catch (int) {
    return 0;
  }
}
// LLVM-LABEL: define {{.*}} @_Z6sharedv
// LLVM: landingpad
// LLVM-NOT: landingpad
// LLVM: catch ptr @_ZTIi
// LLVM: landingpad
// LLVM-NOT: landingpad
// LLVM: catch ptr @_ZTIi
// LLVM: landingpad
// LLVM-NOT: landingpad
// LLVM: catch ptr @_ZTIi
