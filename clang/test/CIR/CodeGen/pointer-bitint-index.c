// RUN: %clang_cc1 -std=c23 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

char *add(char *p, unsigned _BitInt(8) k) { return p + k; }

// CIR-LABEL: @add(
// CIR:         %[[IDX:.*]] = cir.cast integral %{{.*}} : !u8i_bitint -> !s64i
// CIR:         cir.ptr_stride %{{.*}}, %[[IDX]] : (!cir.ptr<!s8i>, !s64i)

char *sub(char *p, unsigned _BitInt(8) k) { return p - k; }

// CIR-LABEL: @sub(
// CIR:         %[[IDX:.*]] = cir.cast integral %{{.*}} : !u8i_bitint -> !s64i
// CIR:         %[[NEG:.*]] = cir.minus %[[IDX]] : !s64i
// CIR:         cir.ptr_stride %{{.*}}, %[[NEG]] : (!cir.ptr<!s8i>, !s64i)
