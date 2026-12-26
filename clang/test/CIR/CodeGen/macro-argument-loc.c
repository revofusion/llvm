// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=CIR

#define INNER(x) x
#define OUTER(x) INNER(x)
#define FIRST first()

int first(void);
int second(void);

// Both operands go through two macros and keep their own columns.
int sum(void) {
  return OUTER(first() + second());
}

// An operand that is a macro itself keeps its place in the argument, too.
int nested(void) {
  return OUTER(FIRST + second());
}

// CIR-DAG: #[[CALL:loc[0-9]+]] = loc("{{.*}}macro-argument-loc.c":12:16)
// CIR-DAG: #[[SECOND:loc[0-9]+]] = loc("{{.*}}macro-argument-loc.c":12:26)
// CIR-DAG: loc("OUTER"(#[[CALL]]))
// CIR-DAG: loc("OUTER"(#[[SECOND]]))

// CIR-DAG: #[[BODY:loc[0-9]+]] = loc("{{.*}}macro-argument-loc.c":5:15)
// CIR-DAG: #[[NAME:loc[0-9]+]] = loc("FIRST"(#[[BODY]]))
// CIR-DAG: #[[USE:loc[0-9]+]] = loc("{{.*}}macro-argument-loc.c":17:16)
// CIR-DAG: #[[PLACE:loc[0-9]+]] = loc(callsite(#[[NAME]] at #[[USE]]))
// CIR-DAG: loc("{{.*}}"(#[[PLACE]]))
