// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// A compound statement after a label is a block of its own.
int *after_label(void) {
  int *p;
block: {
  int x = 7;
  p = &x;
}
  return p;
}
// CHECK-LABEL: @after_label
// CHECK:         cir.label "block"
// CHECK-NEXT:    cir.scope {
// CHECK-NEXT:      cir.alloca "x"

int *after_two_labels(void) {
  int *p;
outer:
inner: {
  int x = 7;
  p = &x;
}
  return p;
}
// CHECK-LABEL: @after_two_labels
// CHECK:         cir.label "inner"
// CHECK-NEXT:    cir.scope {
// CHECK-NEXT:      cir.alloca "x"

void g(int *);
void after_attribute(void) {
  __attribute__((nomerge)) {
    int x = 7;
    g(&x);
  }
}
// CHECK-LABEL: @after_attribute
// CHECK:         cir.scope {
// CHECK-NEXT:      cir.alloca "x"

// A loop body after a label gets the same scope as one without a label.
void in_loop(int n) {
  while (n--)
  body: {
    int x = 7;
    g(&x);
  }
}
// CHECK-LABEL: @in_loop
// CHECK:         cir.label "body"
// CHECK-NEXT:    cir.scope {
// CHECK-NEXT:      cir.alloca "x"

int *in_switch(int c) {
  int *p = 0;
  switch (c) {
  case 1:
  first: {
    int x = 7;
    p = &x;
  }
    return p;
  case 2:;
  second: {
    int y = 7;
    p = &y;
  }
    return p;
  case 3:
    __attribute__((nomerge)) {
      int z = 7;
      g(&z);
    }
    return p;
  }
  return 0;
}
// CHECK-LABEL: @in_switch
// CHECK:         cir.label "first"
// CHECK-NEXT:    cir.scope {
// CHECK-NEXT:      cir.alloca "x"
// CHECK:         cir.label "second"
// CHECK-NEXT:    cir.scope {
// CHECK-NEXT:      cir.alloca "y"
// CHECK:         cir.case(equal, [#cir.int<3>
// CHECK-NEXT:    cir.scope {
// CHECK-NEXT:      cir.alloca "z"
