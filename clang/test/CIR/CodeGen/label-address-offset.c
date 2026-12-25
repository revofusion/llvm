// RUN: not %clang_cc1 -triple=x86_64-linux-gnu -fclangir -emit-cir -o /dev/null %s 2>&1 | FileCheck %s

void *moved(void) {
  static char *p = (char *)&&label + 1;
label:
  return p;
}

// CHECK: ConstantLValue: offset from the address of a label
