// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s -check-prefix=CIR
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --input-file=%t-cir.ll %s -check-prefix=LLVM
// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++20 -emit-llvm %s -o %t.ll
// RUN: FileCheck --input-file=%t.ll %s -check-prefix=OGCG

// A destructor sets the vtable pointers of its class before the body, because
// a derived class left its own there.

void body();

struct A {
  virtual void f();
  virtual ~A();
};
A::~A() { body(); }

// CIR-LABEL: cir.func{{.*}} @_ZN1AD2Ev
// CIR: %[[VTABLE:.*]] = cir.vtable.address_point(@_ZTV1A, address_point = <index = 0, offset = 2>)
// CIR: %[[VPTR:.*]] = cir.vtable.get_vptr
// CIR: cir.store{{.*}} %[[VTABLE]], %[[VPTR]]
// CIR: cir.call @_Z4bodyv()

// LLVM-LABEL: define{{.*}} void @_ZN1AD2Ev(
// OGCG-LABEL: define{{.*}} void @_ZN1AD2Ev(
// OGCG: store ptr getelementptr inbounds{{.*}} ({{.*}}@_ZTV1A, i32 0, i32 0, i32 2)
// LLVM: store ptr getelementptr inbounds{{.*}} (i8, ptr @_ZTV1A, i64 16)
// LLVM: call void @_Z4bodyv()
// OGCG: call void @_Z4bodyv()

// Every base with a vtable pointer of its own gets one.
struct B {
  virtual void g();
  virtual ~B();
};
struct C : A, B {
  ~C() override;
};
C::~C() { body(); }

// LLVM-LABEL: define{{.*}} void @_ZN1CD2Ev(
// OGCG-LABEL: define{{.*}} void @_ZN1CD2Ev(
// OGCG: store ptr getelementptr inbounds{{.*}} ({{.*}}@_ZTV1C, i32 0, i32 0, i32 2)
// LLVM: store ptr getelementptr inbounds{{.*}} (i8, ptr @_ZTV1C, i64 16)
// OGCG: store ptr getelementptr inbounds{{.*}} ({{.*}}@_ZTV1C, i32 0, i32 1, i32 2)
// LLVM: store ptr getelementptr inbounds{{.*}} (i8, ptr @_ZTV1C, i64 56)
// LLVM: call void @_Z4bodyv()
// OGCG: call void @_Z4bodyv()

// With a virtual base they come from the VTT.
struct D : virtual A {
  ~D() override;
};
D::~D() { body(); }

// LLVM-LABEL: define{{.*}} void @_ZN1DD2Ev(
// OGCG-LABEL: define{{.*}} void @_ZN1DD2Ev(
// LLVM-SAME: ptr{{.*}}, ptr{{.*}})
// OGCG-SAME: ptr{{.*}}, ptr{{.*}})
// LLVM-NOT: @_ZTV1D
// OGCG-NOT: @_ZTV1D
// LLVM: store ptr %{{.*}}, ptr %{{.*}}
// OGCG: store ptr %{{.*}}, ptr %{{.*}}
// LLVM: call void @_Z4bodyv()
// OGCG: call void @_Z4bodyv()

// The members are destroyed after the body and can look at the object too.
struct Member {
  ~Member();
};
struct WithMember {
  Member m;
  virtual void f();
  virtual ~WithMember();
};
WithMember::~WithMember() {}

// LLVM-LABEL: define{{.*}} void @_ZN10WithMemberD2Ev(
// OGCG-LABEL: define{{.*}} void @_ZN10WithMemberD2Ev(
// OGCG: store ptr getelementptr inbounds{{.*}} ({{.*}}@_ZTV10WithMember, i32 0, i32 0, i32 2)
// LLVM: store ptr getelementptr inbounds{{.*}} (i8, ptr @_ZTV10WithMember, i64 16)
// LLVM: call void @_ZN6MemberD1Ev(
// OGCG: call void @_ZN6MemberD1Ev(

// Nothing can look at the vtable pointer here.
struct Empty {
  int i;
  virtual void f();
  virtual ~Empty();
};
Empty::~Empty() {}

// LLVM-LABEL: define{{.*}} void @_ZN5EmptyD2Ev(
// OGCG-LABEL: define{{.*}} void @_ZN5EmptyD2Ev(
// LLVM-NOT: @_ZTV5Empty
// OGCG-NOT: @_ZTV5Empty
// LLVM: ret void
// OGCG: ret void

// No class is derived from a final one.
struct Final final : A {
  ~Final() override;
};
Final::~Final() { body(); }

// LLVM-LABEL: define{{.*}} void @_ZN5FinalD2Ev(
// OGCG-LABEL: define{{.*}} void @_ZN5FinalD2Ev(
// LLVM-NOT: @_ZTV5Final
// OGCG-NOT: @_ZTV5Final
// LLVM: call void @_Z4bodyv()
// OGCG: call void @_Z4bodyv()
