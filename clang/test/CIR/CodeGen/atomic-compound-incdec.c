// RUN: %clang_cc1 -std=c11 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=CIR

_Atomic int gi;
_Atomic unsigned gu;
_Atomic _Bool gb;
_Atomic double gd;

int add_assign_signed(int a) {
  return (gi += a);
}
// CIR-LABEL: cir.func{{.*}}@add_assign_signed
// CIR: cir.do {
// CIR: cir.add nsw %{{.*}}, %{{.*}} : !s32i
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(4) : (!cir.ptr<!s32i>, !s32i, !s32i) -> (!s32i, !cir.bool)

int post_inc_signed(void) {
  return gi++;
}
// CIR-LABEL: cir.func{{.*}}@post_inc_signed
// CIR: cir.do {
// CIR: cir.inc nsw %{{.*}} : !s32i
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(4) : (!cir.ptr<!s32i>, !s32i, !s32i) -> (!s32i, !cir.bool)

unsigned add_assign_unsigned(unsigned a) {
  return (gu += a);
}
// CIR-LABEL: cir.func{{.*}}@add_assign_unsigned
// CIR: cir.do {
// CIR: cir.add %{{.*}}, %{{.*}} : !u32i
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(4) : (!cir.ptr<!u32i>, !u32i, !u32i) -> (!u32i, !cir.bool)

_Bool dec_bool(void) {
  return gb--;
}
// CIR-LABEL: cir.func{{.*}}@dec_bool
// CIR: cir.do {
// CIR: cir.not %{{.*}} : !cir.bool
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(1) : (!cir.ptr<!u8i>, !u8i, !u8i) -> (!u8i, !cir.bool)

double add_double(double x) {
  return (gd += x);
}
// CIR-LABEL: cir.func{{.*}}@add_double
// CIR: cir.do {
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(8) : (!cir.ptr<!u64i>, !u64i, !u64i) -> (!u64i, !cir.bool)
