// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s --check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s --check-prefix=LLVM

// The negation is done in 32 bits and its result is zero-extended.
char *add_negated(char *p, unsigned k) { return p + -k; }

// LLVM-LABEL: @add_negated(
// LLVM:         %[[NEG:.*]] = sub i32 0, %{{.*}}
// LLVM:         %[[EXT:.*]] = zext i32 %[[NEG]] to i64
// LLVM:         getelementptr {{.*}}i8, ptr %{{.*}}, i64 %[[EXT]]

// The index comes from a merge of two blocks.
char *add_selected(char *p, int c, unsigned a, unsigned b) {
  return p + (c ? a++ : b++);
}

// LLVM-LABEL: @add_selected(
// LLVM:         %[[PHI:.*]] = phi i32
// LLVM:         %[[EXT:.*]] = zext i32 %[[PHI]] to i64
// LLVM:         getelementptr {{.*}}i8, ptr %{{.*}}, i64 %[[EXT]]
