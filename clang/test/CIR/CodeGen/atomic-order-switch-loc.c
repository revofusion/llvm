// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

// The switch over a memory order that isn't constant is part of the operation,
// so it has the location of the operation, not of the memory order operand.
int f(int *p, int order) {
  return __atomic_load_n(p, order);
}

// CIR: cir.switch
// CIR: cir.yield loc(#[[LOC:loc[0-9]+]])
// CIR-NEXT: } loc(#[[LOC]])
// CIR-DAG: #[[BEGIN:loc[0-9]+]] = loc("{{.*}}atomic-order-switch-loc.c":7:10)
// CIR-DAG: #[[END:loc[0-9]+]] = loc("{{.*}}atomic-order-switch-loc.c":7:34)
// CIR-DAG: #[[LOC]] = loc(fused[#[[BEGIN]], #[[END]]])
