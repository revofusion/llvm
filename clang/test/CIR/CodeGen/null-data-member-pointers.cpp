// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir -mmlir --mlir-print-ir-before=cir-cxxabi-lowering %s -o %t.cir 2> %t-before.cir
// RUN: FileCheck --check-prefix=CIR --input-file=%t-before.cir %s
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -fclangir -emit-llvm %s -o %t-cir.ll
// RUN: FileCheck --check-prefixes=LLVM,LLVMCIR --input-file=%t-cir.ll %s
// RUN: %clang_cc1 -std=c++20 -triple x86_64-unknown-linux-gnu -emit-llvm %s -o %t.ll
// RUN: FileCheck --check-prefixes=LLVM,OGCG --input-file=%t.ll %s

// A null pointer to data member is -1, so zero-initialization isn't all zeros
// for a type that contains one.

struct S {
  int a, b;
  int f();
};

int S::*array[3];
// CIR-DAG: cir.global external @array = #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>, #cir.data_member<null>]> : !cir.array<!cir.data_member<!s32i in !rec_S> x 3>
// LLVM-DAG: @array = global [3 x i64] [i64 -1, i64 -1, i64 -1]

int S::*nested[2][1];
// CIR-DAG: cir.global external @nested = #cir.const_array<[#cir.const_array<[#cir.data_member<null>]>, #cir.const_array<[#cir.data_member<null>]>]>
// LLVM-DAG: @nested = global [2 x [1 x i64]] {{\[}}[1 x i64] [i64 -1], [1 x i64] [i64 -1]]

struct Member {
  long x;
  int S::*p[2];
};
Member members[2];
// CIR-DAG: cir.global external @members = #cir.const_array<[#cir.const_record<{#cir.int<0>, #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>}>, #cir.const_record<{#cir.int<0>, #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>}>]> : !cir.array<!rec_Member x 2>
// LLVM-DAG: @members = global [2 x %struct.Member] [%struct.Member { i64 0, [2 x i64] [i64 -1, i64 -1] }, %struct.Member { i64 0, [2 x i64] [i64 -1, i64 -1] }]

Member partial = {7};
// CIR-DAG: cir.global external @partial = #cir.const_record<{#cir.int<7>, #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>
// LLVM-DAG: @partial = global %struct.Member { i64 7, [2 x i64] [i64 -1, i64 -1] }

// Padding is zero.
struct Padded {
  char c;
  int S::*p;
};
Padded padded;
// CIR-DAG: cir.global external @padded = #cir.const_record<{#cir.int<0>, #cir.zero, #cir.data_member<null>}> : !rec_anon_struct
// LLVMCIR-DAG: @padded = global { i8, [7 x i8], i64 } { i8 0, [7 x i8] zeroinitializer, i64 -1 }
// OGCG-DAG: @padded = global %struct.Padded { i8 0, i64 -1 }

struct Derived : Member {
  long y;
};
Derived derived;
// CIR-DAG: cir.global external @derived = #cir.const_record<{#cir.const_record<{#cir.int<0>, #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>}> : !rec_Member, #cir.int<0>}> : !rec_Derived
// LLVM-DAG: @derived = global %struct.Derived { %struct.Member { i64 0, [2 x i64] [i64 -1, i64 -1] }, i64 0 }

// Zero-initialization initializes the first named member of a union.
union First {
  int S::*p;
  char c[13];
};
First first;
// CIR-DAG: cir.global external @first = #cir.const_record<{#cir.data_member<null>, #cir.zero}> : !rec_anon_struct
// LLVMCIR-DAG: @first = global { i64, [8 x i8] } { i64 -1, [8 x i8] zeroinitializer }
// OGCG-DAG: @first = global %union.First { i64 -1, [8 x i8] zeroinitializer }

union Second {
  long l;
  int S::*p;
};
Second second;
// CIR-DAG: cir.global external @second = #cir.zero : !rec_Second
// LLVM-DAG: @second = global %union.Second zeroinitializer

// A null pointer to member function is all zeros.
int (S::*methods[2])();
// CIR-DAG: cir.global external @methods = #cir.zero : !cir.array<!cir.method<{{.*}}> x 2>
// LLVM-DAG: @methods = global [2 x { i64, i64 }] zeroinitializer

thread_local int S::*threadLocal[2];
// CIR-DAG: cir.global external tls_dyn {{.*}}@threadLocal = #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>
// LLVM-DAG: @threadLocal = thread_local global [2 x i64] [i64 -1, i64 -1]

// Before its dynamic initialization, the object is zero-initialized.
int S::*get();
int S::*dynamic[2] = {get(), get()};
// LLVM-DAG: @dynamic = global [2 x i64] [i64 -1, i64 -1]

struct Virtual : virtual Padded {
  long z;
};
Virtual virtualBase;
// LLVMCIR-DAG: @virtualBase = global { ptr, i64, { i8, [7 x i8], i64 } } { ptr null, i64 0, { i8, [7 x i8], i64 } { i8 0, [7 x i8] zeroinitializer, i64 -1 } }
// OGCG-DAG: @virtualBase = global %struct.Virtual { ptr null, i64 0, %struct.Padded { i8 0, i64 -1 } }

int S::*staticLocal(int i) {
  static int S::*s[2];
  return s[i];
}
// CIR-DAG: cir.global "private" internal dso_local @_ZZ11staticLocaliE1s = #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>
// LLVM-DAG: @_ZZ11staticLocaliE1s = internal global [2 x i64] [i64 -1, i64 -1]

void use(Member);
void temporary() { use(Member()); }
// CIR-LABEL: cir.func {{.*}}@_Z9temporaryv()
// CIR:         %[[NULL:.*]] = cir.const #cir.const_record<{#cir.int<0>, #cir.const_array<[#cir.data_member<null>, #cir.data_member<null>]>}> : !rec_Member
// CIR:         cir.store{{.*}} %[[NULL]], %{{.*}} : !rec_Member, !cir.ptr<!rec_Member>

struct Base {
  Base() = default;
  Base(int);
  int S::*p;
};
struct FromBase : Base {
  FromBase() : Base() {}
};
FromBase fromBase() { return FromBase(); }
// CIR-LABEL: cir.func {{.*}}@_ZN8FromBaseC2Ev(
// CIR:         %[[BASE:.*]] = cir.base_class_addr %{{.*}} : !cir.ptr<!rec_FromBase> nonnull [0] -> !cir.ptr<!rec_Base>
// CIR:         %[[NULL:.*]] = cir.const #cir.const_record<{#cir.data_member<null>}> : !rec_Base
// CIR:         cir.store{{.*}} %[[NULL]], %[[BASE]] : !rec_Base, !cir.ptr<!rec_Base>

int S::**newArray(unsigned long n) { return new int S::*[n]{&S::b}; }
// CIR-LABEL: cir.func {{.*}}@_Z8newArraym(
// CIR:         %[[CURSOR:.*]] = cir.alloca "arrayinit.cursor"
// CIR:         %[[COUNT:.*]] = cir.load{{.*}} : !cir.ptr<!u64i>, !u64i
// CIR:         cir.store{{.*}} %{{.*}}, %[[BEGIN:.*]] : !cir.data_member<!s32i in !rec_S>, !cir.ptr<!cir.data_member<!s32i in !rec_S>>
// CIR:         %[[SECOND:.*]] = cir.ptr_stride %[[BEGIN]], %{{.*}} :
// CIR:         %[[DONE:.*]] = cir.const #cir.int<1> : !u64i
// CIR:         %[[REST:.*]] = cir.sub{{.*}} %[[COUNT]], %[[DONE]] : !u64i
// CIR:         %[[END:.*]] = cir.ptr_stride %[[SECOND]], %[[REST]] :
// CIR:         cir.store{{.*}} %[[SECOND]], %[[CURSOR]]
// CIR:         cir.while {
// CIR:           %[[CUR:.*]] = cir.load{{.*}} %[[CURSOR]]
// CIR:           %[[MORE:.*]] = cir.cmp ne %[[CUR]], %[[END]]
// CIR:           cir.condition(%[[MORE]])
// CIR:         } do {
// CIR:           %[[CUR:.*]] = cir.load{{.*}} %[[CURSOR]]
// CIR:           %[[NULL:.*]] = cir.const #cir.data_member<null>
// CIR:           cir.store{{.*}} %[[NULL]], %[[CUR]]
// CIR:           %[[NEXT:.*]] = cir.ptr_stride %[[CUR]], %{{.*}}
// CIR:           cir.store{{.*}} %[[NEXT]], %[[CURSOR]]
