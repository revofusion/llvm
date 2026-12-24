// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// The variable for the target is in the entry block, since every computed goto
// of the function writes to it.
int nestedGotos(int n) {
  static const void *const targets[] = {&&one, &&two};
  switch (n) {
  case 0: {
    goto *targets[0];
  }
  one:
  case 1: {
    goto *targets[1];
  }
  }
two:
  return n;
}
// CHECK-LABEL: cir.func {{.*}}@nestedGotos(
// CHECK-NOT:     cir.scope
// CHECK:         %[[TARGET:.*]] = cir.alloca "__indirect_goto_target"
// CHECK:         cir.switch
// CHECK:           cir.store {{.*}}, %[[TARGET]] :
// CHECK-NEXT:      cir.goto ".cir.indirect_goto"
// CHECK:           cir.store {{.*}}, %[[TARGET]] :
// CHECK-NEXT:      cir.goto ".cir.indirect_goto"
// CHECK:         cir.label ".cir.indirect_goto"
// CHECK:         cir.load {{.*}}%[[TARGET]] :
