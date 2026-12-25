// One file defines an explicit specialization, another only knows the primary template's declaration. Both name
// the same class, so its identity must not depend on the definition.
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -DDEFINED -o - | FileCheck %s

template <class T> struct S;
#ifdef DEFINED
template <> struct S<int> { int x; };
#endif
struct Other {};

Other *view(S<int> *p) { return reinterpret_cast<Other *>(p); }

// CHECK: c:@S@S>#I#args:
// CHECK-NOT: #odr:
