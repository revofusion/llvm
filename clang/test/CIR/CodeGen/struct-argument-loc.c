// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c17 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

// A structure passed by value is loaded just before the call. The load has the
// place of the argument, not that of the call.
struct S { long v[4]; };
struct T { int n; struct S s; };
int use(struct S, struct S, int);
int f(struct S a, struct T *t) {
  return use(a,
             t->s,
             3);
}

// CIR: %[[A:[0-9]+]] = cir.load{{.*}} : !cir.ptr<!rec_S>, !rec_S loc(#[[LOC_A:loc[0-9]+]])
// CIR-NEXT: %[[S:[0-9]+]] = cir.load{{.*}} : !cir.ptr<!rec_S>, !rec_S loc(#[[LOC_S:loc[0-9]+]])
// CIR: cir.call @use(%[[A]], %[[S]],
// CIR-DAG: #[[LOC_A]] = loc("{{.*}}struct-argument-loc.c":10:14)
// CIR-DAG: #[[S_BEGIN:loc[0-9]+]] = loc("{{.*}}struct-argument-loc.c":11:14)
// CIR-DAG: #[[S_END:loc[0-9]+]] = loc("{{.*}}struct-argument-loc.c":11:17)
// CIR-DAG: #[[LOC_S]] = loc(fused[#[[S_BEGIN]], #[[S_END]]])
