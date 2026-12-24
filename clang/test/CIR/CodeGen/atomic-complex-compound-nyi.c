// RUN: %clang_cc1 -std=c11 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -verify %s -o /dev/null

// A load, an addition and a store would lose the write of another thread in between.
void add_assign(void) {
  _Atomic _Complex float a = 2.0f;
  a += 1.0f; // expected-error {{ClangIR code gen Not Yet Implemented: atomic complex compound assignment}}
}
