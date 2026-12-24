// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-cir -clangir-disable-passes %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR

// The cleanup that destroys the elements finished so far ends with the
// initializer list. If something throws later, only the destructor of the
// whole object may run.

struct S {
  int k;
  ~S();
};

void may_throw();

void local() {
  S a[2] = {{1}, {2}};
  may_throw();
}

// CIR-LABEL: cir.func {{.*}} @_Z5localv()
// CIR:         %[[A:.*]] = cir.alloca "a"
// CIR:         cir.cleanup.scope {
// CIR-NOT:       @_Z9may_throwv
// CIR:         } cleanup eh {
// CIR:           cir.do {
// CIR:             cir.call @_ZN1SD1Ev
// CIR:         cir.cleanup.scope {
// CIR-NEXT:      cir.call @_Z9may_throwv
// CIR:         } cleanup all {
// CIR-NEXT:      cir.array.dtor %[[A]]
// CIR:         cir.return

S *heap() {
  S *p = new S[2]{{1}, {2}};
  may_throw();
  return p;
}

// CIR-LABEL: cir.func {{.*}} @_Z4heapv()
// CIR:         cir.call @_Znam
// CIR:         cir.cleanup.scope {
// CIR:           cir.cleanup.scope {
// CIR-NOT:         @_Z9may_throwv
// CIR:           } cleanup eh {
// CIR:             cir.do {
// CIR:               cir.call @_ZN1SD1Ev
// CIR:         } cleanup eh {
// CIR:           cir.call @_ZdaPv
// CIR-NOT:     cir.cleanup.scope
// CIR:         cir.call @_Z9may_throwv
// CIR-NOT:     cleanup
// CIR:         cir.return

struct Holder {
  S a[2];
  Holder() : a{{1}, {2}} { may_throw(); }
};

void member() { Holder h; }

// CIR-LABEL: cir.func {{.*}} @_ZN6HolderC2Ev
// CIR:         cir.cleanup.scope {
// CIR-NOT:       @_Z9may_throwv
// CIR:         } cleanup eh {
// CIR:           cir.do {
// CIR:             cir.call @_ZN1SD1Ev
// CIR:         cir.cleanup.scope {
// CIR-NEXT:      cir.call @_Z9may_throwv
// CIR:         } cleanup eh {
// CIR:           cir.array.dtor
// CIR:         cir.return
