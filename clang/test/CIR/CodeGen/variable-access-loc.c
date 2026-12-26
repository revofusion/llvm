// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c17 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

// An access has the location of its expression, not of the variable's
// declaration.
typedef int v4 __attribute__((vector_size(16)));
typedef int e4 __attribute__((ext_vector_type(4)));

void set_element(v4 v) {
  v[1] = 0;
}
// CIR-LABEL: cir.func{{.*}} @set_element
// CIR: cir.vec.insert {{.*}} loc(#[[SET:loc[0-9]+]])
// CIR-NEXT: cir.store {{.*}} loc(#[[SET]])

void add_element(v4 v) {
  v[1] += 2;
}
// CIR-LABEL: cir.func{{.*}} @add_element
// CIR: cir.vec.insert {{.*}} loc(#[[ADD:loc[0-9]+]])
// CIR-NEXT: cir.store {{.*}} loc(#[[ADD]])

void increment_component(e4 v) {
  v.y++;
}
// CIR-LABEL: cir.func{{.*}} @increment_component
// CIR: cir.vec.extract {{.*}} loc(#[[READ:loc[0-9]+]])
// CIR: cir.vec.insert {{.*}} loc(#[[INC:loc[0-9]+]])
// CIR-NEXT: cir.store {{.*}} loc(#[[INC]])

void set_atomic(void) {
  _Atomic int a;
  a = 1;
}
// CIR-LABEL: cir.func{{.*}} @set_atomic
// CIR: cir.store {{.*}}atomic(seq_cst) {{.*}} loc(#[[ATOMIC:loc[0-9]+]])

void set_atomic_complex(void) {
  _Atomic _Complex float a;
  a = 1;
}
// CIR-LABEL: cir.func{{.*}} @set_atomic_complex
// CIR: cir.store {{.*}}atomic(seq_cst) {{.*}} loc(#[[COMPLEX:loc[0-9]+]])

void lists(int n, ...) {
  __builtin_va_list a, b;
  __builtin_va_start(a, n);
  __builtin_va_copy(b, a);
  __builtin_va_end(a);
}
// CIR-LABEL: cir.func{{.*}} @lists
// CIR: cir.va_start {{.*}} loc(#[[START:loc[0-9]+]])
// CIR: cir.va_copy {{.*}} loc(#[[COPY:loc[0-9]+]])
// CIR: cir.va_end {{.*}} loc(#[[END:loc[0-9]+]])

struct pair { int x, y; };

void copy(struct pair p, struct pair q) {
  p = q;
}
// CIR-LABEL: cir.func{{.*}} @copy
// CIR: cir.copy {{.*}} loc(#[[STRUCT:loc[0-9]+]])

// CIR-DAG: #[[SET]] = loc(fused[#[[SET_B:loc[0-9]+]], #[[SET_E:loc[0-9]+]]])
// CIR-DAG: #[[SET_B]] = loc("{{.*}}":10:3)
// CIR-DAG: #[[SET_E]] = loc("{{.*}}":10:10)
// CIR-DAG: #[[ADD]] = loc(fused[#[[ADD_B:loc[0-9]+]], #[[ADD_E:loc[0-9]+]]])
// CIR-DAG: #[[ADD_B]] = loc("{{.*}}":17:3)
// CIR-DAG: #[[ADD_E]] = loc("{{.*}}":17:11)
// CIR-DAG: #[[INC]] = loc(fused[#[[INC_B:loc[0-9]+]], #[[READ]]])
// CIR-DAG: #[[INC_B]] = loc("{{.*}}":24:3)
// CIR-DAG: #[[ATOMIC]] = loc(fused[#[[ATOMIC_B:loc[0-9]+]], #[[ATOMIC_E:loc[0-9]+]]])
// CIR-DAG: #[[ATOMIC_B]] = loc("{{.*}}":33:3)
// CIR-DAG: #[[ATOMIC_E]] = loc("{{.*}}":33:7)
// CIR-DAG: #[[START]] = loc(fused[#[[START_B:loc[0-9]+]], #[[START_E:loc[0-9]+]]])
// CIR-DAG: #[[START_B]] = loc("{{.*}}":47:3)
// CIR-DAG: #[[START_E]] = loc("{{.*}}":47:26)
// CIR-DAG: #[[COPY]] = loc(fused[#[[COPY_B:loc[0-9]+]], #[[COPY_E:loc[0-9]+]]])
// CIR-DAG: #[[COPY_B]] = loc("{{.*}}":48:3)
// CIR-DAG: #[[COPY_E]] = loc("{{.*}}":48:25)
// CIR-DAG: #[[END]] = loc(fused[#[[END_B:loc[0-9]+]], #[[END_E:loc[0-9]+]]])
// CIR-DAG: #[[END_B]] = loc("{{.*}}":49:3)
// CIR-DAG: #[[END_E]] = loc("{{.*}}":49:21)
// CIR-DAG: #[[READ]] = loc("{{.*}}":24:6)
// CIR-DAG: #[[COMPLEX]] = loc("{{.*}}":40:5)
// CIR-DAG: #[[STRUCT]] = loc("{{.*}}":59:7)
