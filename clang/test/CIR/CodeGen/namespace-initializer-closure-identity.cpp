// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -Wno-unused-value -fclangir -fclangir-aeneas-metadata -emit-cir %s -o - | FileCheck %s

// Closures spelled by one macro table share their source discriminator. Each
// one owned by exactly one namespace-scope initializer is bound to that
// variable's USR and its lexical unnamed-tag ordinal (#nsinit:). An unnamed
// struct outside any initializer keeps its source identity.
#define FD_LAMBDA(N) [](int v) { return v + N; },
#define FD_TABLE(M) M(1) M(2) M(3)
namespace {
constexpr int (*fd_table[])(int) = {FD_TABLE(FD_LAMBDA)};
struct { int x; } fd_plain;

// Each closure below is spelled by two initializers (a rewritten default
// argument is shared by every call site), so its owner is ambiguous and the
// identity falls back to the RTTI name. Those $_N ids are numbered in AST
// order even without a selected-decls file: B's closure is used first, but
// A's closure is declared first and gets the lower id.
constexpr int (*fd_pick_a(int (*f)(int) = (__builtin_LINE(), [](int v) { return v + 10; })))(int) { return f; }
constexpr int (*fd_pick_b(int (*f)(int) = (__builtin_LINE(), [](int v) { return v + 20; })))(int) { return f; }
constexpr int (*fd_b1)(int) = fd_pick_b();
constexpr int (*fd_b2)(int) = fd_pick_b();
constexpr int (*fd_a1)(int) = fd_pick_a();
constexpr int (*fd_a2)(int) = fd_pick_a();
}
int fd_use(int i) {
  return fd_table[i](i) + fd_plain.x + fd_b1(i) + fd_b2(i) + fd_a1(i) +
         fd_a2(i);
}

// Each table closure: one #nsinit identity, one complete and one base row;
// the three share their source discriminator. fd_plain has no suffix.
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@S@{{[^"#]*}}#anonymous-source:{{[0-9a-f]+}}", representation = "complete"
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@Sa#anonymous-source:[[TABLE:[0-9a-f]+]]#nsinit:[[T0:[0-9a-f]+]]", representation = "base"
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@Sa#anonymous-source:[[TABLE]]#nsinit:[[T0]]", representation = "complete"
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@Sa#anonymous-source:[[TABLE]]#nsinit:[[T1:[0-9a-f]+]]", representation = "base"
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@Sa#anonymous-source:[[TABLE]]#nsinit:[[T1]]", representation = "complete"
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@Sa#anonymous-source:[[TABLE]]#nsinit:[[T2:[0-9a-f]+]]", representation = "base"
// CHECK-DAG: record_usr = "c:{{[^"]*}}@aN@Sa#anonymous-source:[[TABLE]]#nsinit:[[T2]]", representation = "complete"
// The ambiguous-owner closures: A (v + 10) is $_4, B (v + 20) is $_5,
// numbered in AST order after the three table closures and fd_plain.
// CHECK-DAG: record_type = [[B:![A-Za-z0-9_]+]], record_usr = "cxx-rtti-name:_ZTSN12_GLOBAL__N_13$_5E", representation = "complete"
// CHECK-DAG: record_type = [[A:![A-Za-z0-9_]+]], record_usr = "cxx-rtti-name:_ZTSN12_GLOBAL__N_13$_4E", representation = "complete"
// CHECK: cir.func {{.*}}clEi(%arg0: !cir.ptr<[[B]]>
// CHECK: cir.const #cir.int<20> : !s32i
// CHECK: cir.func {{.*}}clEi(%arg0: !cir.ptr<[[A]]>
// CHECK: cir.const #cir.int<10> : !s32i
