// RUN: %clang_cc1 -std=c23 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -verify %s -o /dev/null

// The unsupported call yields an undef constant. Converting it must not crash.
int f(unsigned _BitInt(12) x) {
  return (int)__builtin_elementwise_bitreverse(x); // expected-error {{ClangIR code gen Not Yet Implemented: unimplemented X86 builtin call: __builtin_elementwise_bitreverse}}
}
