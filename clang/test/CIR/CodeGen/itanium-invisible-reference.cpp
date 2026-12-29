// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -fcxx-exceptions -fexceptions -emit-llvm %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fclangir -emit-cir %s -o - | FileCheck %s --check-prefix=CIR

struct X {
  int n;
  X(int);
  X(const X &);
  ~X();
};

// Semantic CIR retains the by-value parameter and its initialization.
// CIR-LABEL: cir.func {{.*}} @_Z6mutate1X(
// CIR-SAME: %[[IN:.*]]: !rec_X
// CIR: cir.store %[[IN]], {{.*}} : !rec_X, !cir.ptr<!rec_X>
// CHECK-LABEL: define {{.*}}void @_Z6mutate1X(
// CHECK-SAME: ptr noundef nonnull align 4 dereferenceable(4) %[[IN:[^ )]+]])
// CHECK-NOT: alloca %struct.X
// CHECK: getelementptr {{.*}}%struct.X, ptr %[[IN]], i32 0, i32 0
void mutate(X a) { a.n += 10; }

// The constructor, call and both cleanup paths operate on the same object.
// CHECK-LABEL: define {{.*}}void @_Z6directv(
// CHECK: %[[TMP:.*]] = alloca %struct.X
// CHECK: call void @_ZN1XC1Ei(ptr {{.*}}%[[TMP]],
// CHECK: invoke void @_Z6mutate1X(ptr noundef nonnull align 4 dereferenceable(4) %[[TMP]])
// CHECK: call void @_ZN1XD1Ev(ptr {{.*}}%[[TMP]])
// CHECK: landingpad
// CHECK: call void @_ZN1XD1Ev(ptr {{.*}}%[[TMP]])
void direct() { mutate(X(1)); }

// CHECK-LABEL: define {{.*}}void @_Z8indirectPFv1XERKS_(
// CHECK: %[[COPY:.*]] = alloca %struct.X
// CHECK: call void @_ZN1XC1ERKS_(ptr {{.*}}%[[COPY]],
// CHECK: invoke void %{{.*}}(ptr noundef nonnull align 4 dereferenceable(4) %[[COPY]])
// CHECK: call void @_ZN1XD1Ev(ptr {{.*}}%[[COPY]])
void indirect(void (*fn)(X), const X &x) { fn(x); }

struct CopyOnly { int n; CopyOnly(const CopyOnly &); };
struct Plain { int n; };
struct [[clang::trivial_abi]] TrivialABI { int n; ~TrivialABI(); };

// A non-trivial copy alone suffices, but trivial_abi opts out even with a dtor.
// CHECK-LABEL: define {{.*}}void @_Z8classify8CopyOnly5Plain10TrivialABI(
// CHECK-SAME: ptr noundef nonnull align 4 dereferenceable(4) %{{[^,]+}}, %struct.Plain %{{[^,]+}}, %struct.TrivialABI %{{[^)]+}})
void classify(CopyOnly, Plain, TrivialABI) {}
