// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fcxx-exceptions -fexceptions -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s --check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fcxx-exceptions -fexceptions -fclangir -fclangir-aeneas-metadata -emit-cir %s -o %t-meta.cir
// RUN: FileCheck --input-file=%t-meta.cir %s --check-prefix=META

struct T {
  T(int);
  ~T();
};
struct A {
  T a;
  int b;
};
int use(const A &);
int get(const T &);
int ref(const int &);

// If get() throws, T(2) is destroyed before the finished member T(1).
int aggregate(bool c) { return c ? use(A{T(1), get(T(2))}) : 0; }
// CIR-LABEL: cir.func {{.*}} @_Z9aggregateb
// CIR: %[[TMP:.*]] = cir.alloca "ref.tmp1"
// CIR: %[[ACTIVE:.*]] = cir.alloca "cleanup.cond"
// CIR: cir.ternary
// CIR:   %[[MEMBER:[0-9]+]] = cir.cast bitcast {{.*}} -> !cir.ptr<!rec_T>
// CIR:   cir.call @_ZN1TC1Ei(%[[MEMBER]]
// CIR:   cir.cleanup.scope {
// CIR:     cir.call @_ZN1TC1Ei(%[[TMP]]
// CIR:     cir.call @_Z3getRK1T(%[[TMP]])
// CIR:   } cleanup eh {
// CIR:     %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[ACTIVE]]
// CIR:     cir.if %[[IS_ACTIVE]] {
// CIR:       %[[FALSE:.*]] = cir.const #false
// CIR:       cir.store {{.*}}%[[FALSE]], %[[ACTIVE]]
// CIR:       cir.call @_ZN1TD1Ev(%[[TMP]])
// CIR:     }
// CIR:     cir.call @_ZN1TD1Ev(%[[MEMBER]])

// T(2) is destroyed before the memory is freed.
struct S {
  S(const T &);
};
S *new_object(bool c) { return c ? new S(T(2)) : nullptr; }
// CIR-LABEL: cir.func {{.*}} @_Z10new_objectb
// CIR: %[[TMP:.*]] = cir.alloca "ref.tmp0"
// CIR: cir.call @_Znwm
// CIR: cir.call @_ZN1SC1ERK1T
// CIR: } cleanup eh {
// CIR:   cir.if
// CIR:     cir.call @_ZN1TD1Ev(%[[TMP]])
// CIR:   }
// CIR:   cir.call @_ZdlPv

// A break out of the expression destroys the finished member.
void leave_loop(bool c) {
  while (true)
    use(A{T(1), ({ if (c) break; 2; })});
}
// CIR-LABEL: cir.func {{.*}} @_Z10leave_loopb
// CIR: %[[PARTIAL:.*]] = cir.alloca "cleanup.isactive"
// CIR: cir.while
// CIR:   cir.cleanup.scope {
// CIR:     cir.break
// CIR:   } cleanup all {
// CIR:     %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[PARTIAL]]
// CIR:     cir.if %[[IS_ACTIVE]] {
// CIR:       cir.call @_ZN1TD1Ev

// A temporary without a destructor ends also when a jump leaves the expression.
int trivial(bool c) {
  while (true) {
    int r = ref(5) + ({ if (c) break; 1; });
  }
  return 0;
}
// META-LABEL: cir.func {{.*}} @_Z7trivialb
// META: cir.lifetime.start %[[TMP:[0-9]+]]
// META: cir.cleanup.scope {
// META:   cir.break
// META: } cleanup normal {
// META:   cir.lifetime.end %[[TMP]]

// Without a jump the end needs no scope. In a branch it depends on the flag.
int trivial_branch(bool c) { return c ? ref(5) : 0; }
// META-LABEL: cir.func {{.*}} @_Z14trivial_branchb
// META: %[[TMP:[0-9]+]] = cir.alloca "ref.tmp0"
// META: %[[ACTIVE:[0-9]+]] = cir.alloca "cleanup.cond"
// META-NOT: cir.cleanup.scope
// META: cir.ternary
// META:   cir.lifetime.start %[[TMP]]
// META-NOT: cir.cleanup.scope
// META: %[[IS_ACTIVE:.*]] = cir.load {{.*}} %[[ACTIVE]]
// META: cir.if %[[IS_ACTIVE]] {
// META:   cir.lifetime.end %[[TMP]]

struct Throwing {
  Throwing(int);
  ~Throwing() noexcept(false);
};
int get(const Throwing &);

// If the destructor of the second temporary throws, the first is still
// destroyed.
int throwing(bool c) { return c ? get(Throwing(1)) + get(Throwing(2)) : 0; }
// CIR-LABEL: cir.func {{.*}} @_Z8throwingb
// CIR-DAG: %[[FIRST:.*]] = cir.alloca "ref.tmp0" {{.*}}!rec_Throwing
// CIR-DAG: %[[SECOND:.*]] = cir.alloca "ref.tmp1" {{.*}}!rec_Throwing
// CIR: } cleanup all {
// CIR:   cir.cleanup.scope {
// CIR:     cir.if
// CIR:       cir.call @_ZN8ThrowingD1Ev(%[[SECOND]])
// CIR:   } cleanup all {
// CIR:     cir.if
// CIR:       cir.call @_ZN8ThrowingD1Ev(%[[FIRST]])

// The finished member too, if a return leaves the object.
int throwing_member(bool c) {
  return c ? use(A{T(1), get(Throwing(2)) + ({ if (c) return 3; 4; })}) : 0;
}
// CIR-LABEL: cir.func {{.*}} @_Z15throwing_memberb
// CIR: %[[TMP:.*]] = cir.alloca "ref.tmp1" {{.*}}!rec_Throwing
// CIR:   cir.cleanup.scope {
// CIR:     cir.if
// CIR:       cir.call @_ZN8ThrowingD1Ev(%[[TMP]])
// CIR:   } cleanup all {
// CIR:     cir.call @_ZN1TD1Ev
