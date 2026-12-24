// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-cir -clangir-disable-passes %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s

// If a later row throws, the cleanup destroys each finished row as an array.

struct S {
  S(int);
  ~S();
};

void rows() {
  S a[2][2] = {{1, 2}, {3, 4}};
}

// CHECK-LABEL: cir.func {{.*}} @_Z4rowsv()
// CHECK:         cir.do {
// CHECK:           cir.ptr_stride %{{.*}} : (!cir.ptr<!rec_S>, !s64i) -> !cir.ptr<!rec_S>
// CHECK:           cir.call @_ZN1SD1Ev
// CHECK:         cir.do {
// CHECK:           cir.ptr_stride %{{.*}} : (!cir.ptr<!rec_S>, !s64i) -> !cir.ptr<!rec_S>
// CHECK:           cir.call @_ZN1SD1Ev
// CHECK:         cir.do {
// CHECK:           %[[ROW:.*]] = cir.ptr_stride %{{.*}} : (!cir.ptr<!cir.array<!rec_S x 2>>, !s64i) -> !cir.ptr<!cir.array<!rec_S x 2>>
// CHECK:           cir.array.dtor %[[ROW]] : !cir.ptr<!cir.array<!rec_S x 2>>
