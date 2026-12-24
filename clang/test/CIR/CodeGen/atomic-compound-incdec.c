// RUN: %clang_cc1 -std=c11 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=CIR

_Atomic int gi;
_Atomic unsigned gu;
_Atomic signed char gc;
_Atomic _Bool gb;
_Atomic double gd;

// Arithmetic in the type of the object is one read-modify-write. The memory
// wraps, but the separate addition keeps signed overflow undefined.
int add_assign_signed(int a) {
  return (gi += a);
}
// CIR-LABEL: cir.func{{.*}}@add_assign_signed
// CIR-NOT: cir.do {
// CIR: %[[OLD:.+]] = cir.atomic.fetch add seq_cst syncscope(system) fetch_first %{{.+}}, %[[A:.+]] : (!cir.ptr<!s32i>, !s32i) -> !s32i
// CIR: cir.add nsw %[[OLD]], %[[A]] : !s32i

void add_assign_ignored(int a) {
  gi += a;
}
// CIR-LABEL: cir.func{{.*}}@add_assign_ignored
// CIR: %[[OLD:.+]] = cir.atomic.fetch add seq_cst
// CIR: cir.add nsw %[[OLD]], %{{.+}} : !s32i

int post_inc_signed(void) {
  return gi++;
}
// CIR-LABEL: cir.func{{.*}}@post_inc_signed
// CIR-NOT: cir.do {
// CIR: %[[OLD:.+]] = cir.atomic.fetch add seq_cst syncscope(system) fetch_first
// CIR: cir.inc nsw %[[OLD]] : !s32i
// CIR: cir.store{{.*}} %[[OLD]], %{{.+}} : !s32i

unsigned pre_dec_unsigned(void) {
  return --gu;
}
// CIR-LABEL: cir.func{{.*}}@pre_dec_unsigned
// CIR-NOT: cir.do {
// CIR: %[[OLD:.+]] = cir.atomic.fetch sub seq_cst syncscope(system) fetch_first
// CIR: %[[NEW:.+]] = cir.dec %[[OLD]] : !u32i
// CIR: cir.store{{.*}} %[[NEW]], %{{.+}} : !u32i

unsigned xor_assign_unsigned(unsigned a) {
  return (gu ^= a);
}
// CIR-LABEL: cir.func{{.*}}@xor_assign_unsigned
// CIR-NOT: cir.do {
// CIR: cir.atomic.fetch xor seq_cst syncscope(system) fetch_first

// Everything else is a compare-exchange loop around the ordinary operation.
int mul_assign_signed(int a) {
  return (gi *= a);
}
// CIR-LABEL: cir.func{{.*}}@mul_assign_signed
// CIR: cir.do {
// CIR: cir.mul nsw %{{.*}}, %{{.*}} : !s32i
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(4) : (!cir.ptr<!s32i>, !s32i, !s32i) -> (!s32i, !cir.bool)

// The addition is done in int, where it can overflow for a large a.
int add_assign_promoted(int a) {
  return (gc += a);
}
// CIR-LABEL: cir.func{{.*}}@add_assign_promoted
// CIR: cir.do {
// CIR: cir.add nsw %{{.*}}, %{{.*}} : !s32i
// CIR: cir.atomic.cmpxchg weak success(seq_cst) failure(seq_cst) syncscope(system) %{{.+}}, %{{.+}}, %{{.+}} align(1) : (!cir.ptr<!s8i>, !s8i, !s8i) -> (!s8i, !cir.bool)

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
