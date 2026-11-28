// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -mmlir --mlir-print-ir-before=cir-lowering-prepare %s -o - 2>&1 | FileCheck --check-prefix=CIR-BEFORE-LPP %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -fcxx-exceptions -fexceptions -fclangir -emit-cir %s -o %t-eh.cir
// RUN: FileCheck --input-file=%t-eh.cir %s --check-prefix=CIR-EH

struct Loc {
  int x;
  static Loc Current();
  ~Loc();
};

struct Err {
  Loc l;
  Err(const Loc &loc = Loc::Current());
};

struct Ctx {
  Err arr[4];
  Ctx() {}
};

void build_ctx() { Ctx c; }

// CIR-BEFORE-LPP: cir.func {{.*}} @_ZN3CtxC2Ev
// CIR-BEFORE-LPP:   cir.array.ctor {{.*}} : !cir.ptr<!cir.array<!rec_Err x 4>> {
// CIR-BEFORE-LPP:   ^bb0(%[[ELT:.*]]: !cir.ptr<!rec_Err>):
// CIR-BEFORE-LPP:     %[[LOC:.*]] = cir.call @_ZN3Loc7CurrentEv()
// CIR-BEFORE-LPP:     cir.store {{.*}} %[[LOC]], %[[TMP:.*]] : !rec_Loc, !cir.ptr<!rec_Loc>
// CIR-BEFORE-LPP:     cir.cleanup.scope {
// CIR-BEFORE-LPP:       cir.call @_ZN3ErrC1ERK3Loc(%[[ELT]], %[[TMP]])
// CIR-BEFORE-LPP:       cir.yield
// CIR-BEFORE-LPP:     } cleanup normal {
// CIR-BEFORE-LPP:       cir.call @_ZN3LocD1Ev(%[[TMP]])
// CIR-BEFORE-LPP:       cir.yield
// CIR-BEFORE-LPP:     }
// CIR-BEFORE-LPP:   }
// CIR-BEFORE-LPP:   cir.return

// CIR: cir.func {{.*}} @_ZN3CtxC2Ev
// CIR:   cir.do {
// CIR:     cir.call @_ZN3Loc7CurrentEv()
// CIR:     cir.cleanup.scope {
// CIR:       cir.call @_ZN3ErrC1ERK3Loc
// CIR:       cir.yield
// CIR:     } cleanup normal {
// CIR:       cir.call @_ZN3LocD1Ev
// CIR:       cir.yield
// CIR:     }
// CIR:     cir.yield
// CIR:   } while {
// CIR:     cir.condition
// CIR:   }
// CIR:   cir.return

// CIR-EH: cir.func {{.*}} @_ZN3CtxC2Ev
// CIR-EH:   cir.cleanup.scope {
// CIR-EH:     cir.do {
// CIR-EH:       cir.call @_ZN3Loc7CurrentEv()
// CIR-EH:       cir.cleanup.scope {
// CIR-EH:         cir.call @_ZN3ErrC1ERK3Loc
// CIR-EH:         cir.yield
// CIR-EH:       } cleanup all {
// CIR-EH:         cir.call @_ZN3LocD1Ev
// CIR-EH:         cir.yield
// CIR-EH:       }
// CIR-EH:       cir.yield
// CIR-EH:     } while {
// CIR-EH:       cir.condition
// CIR-EH:     }
// CIR-EH:     cir.yield
// CIR-EH:   } cleanup eh {
// CIR-EH:     cir.call @_ZN3ErrD1Ev
// CIR-EH:     cir.yield
// CIR-EH:   }
// CIR-EH:   cir.return
