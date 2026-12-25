// RUN: %clang_cc1 -triple=x86_64-linux-gnu -fclangir -emit-cir -o %t.cir %s
// RUN: FileCheck -check-prefix=CIR --input-file=%t.cir %s
// RUN: cir-opt %t.cir | FileCheck -check-prefix=CIR %s
// RUN: %clang_cc1 -triple=x86_64-linux-gnu -fclangir -emit-llvm -o %t-cir.ll %s
// RUN: FileCheck -check-prefix=LLVM --input-file=%t-cir.ll %s
// RUN: %clang_cc1 -triple=x86_64-linux-gnu -emit-llvm -o %t.ll %s
// RUN: FileCheck -check-prefix=LLVM --input-file=%t.ll %s

// Addresses in static initializers that no list of indices can express.

typedef __UINTPTR_TYPE__ uintptr_t;

int x[4];
char bytes[4];
int f(void) { return 0; }
struct S { char a; int b; long c; char d; } s;
struct Inner { short h; char c; };
struct Outer { char a; struct Inner i; long l; } o;
union U { char c; struct { short a; double d; } s; } u;
extern struct Unknown unknown;
struct Flexible { int n; int tail[]; } flexible = {2, {8, 9}};

char *in_scalar = (char *)&x[1] + 2;
char *in_double = (char *)&u.s.d + 3;
char *in_padding = (char *)&s + 2;
char *in_inner_padding = (char *)&o + 1;
char *in_tail_padding = (char *)&s + 20;
struct S *record_end = &s + 1;
char *in_unknown = (char *)&unknown + 5;
int *in_tail = &flexible.tail[1];
uintptr_t before_record = (uintptr_t)&s - 3;
uintptr_t far = (uintptr_t)&x[1] + (1UL << 33) + 2;
uintptr_t last_index = (uintptr_t)bytes + (1UL << 28) - 1;
uintptr_t after_last_index = (uintptr_t)bytes + (1UL << 28);
uintptr_t far_before = (uintptr_t)&x[1] - (1UL << 40);
char *after_function = (char *)f + 1;
uintptr_t function_int = (uintptr_t)f + 16;

// The types of these two change when the definition gets its initializer.
struct R { int a; int b; long c; };
extern struct R r;
int *second = &r.b;
char *in_third = (char *)&r.c + 3;
struct R r = {1, 2, 3};
union W { int i; long l; };
struct Q { char k; union W w; int after; };
extern struct Q q;
int *after_union = &q.after;
char *in_union = (char *)&q.w + 5;
struct Q q = {1, {.i = 2}, 3};

// CIR-DAG: @in_scalar = #cir.global_view<@x, [1 : i32] offset 2> : !cir.ptr<!s8i>
// CIR-DAG: @in_double = #cir.global_view<@u offset 11> : !cir.ptr<!s8i>
// CIR-DAG: @in_padding = #cir.global_view<@s offset 2> : !cir.ptr<!s8i>
// CIR-DAG: @in_inner_padding = #cir.global_view<@o offset 1> : !cir.ptr<!s8i>
// CIR-DAG: @in_tail_padding = #cir.global_view<@s offset 20> : !cir.ptr<!s8i>
// CIR-DAG: @record_end = #cir.global_view<@s offset 24> : !cir.ptr<!rec_S>
// CIR-DAG: @in_unknown = #cir.global_view<@unknown offset 5> : !cir.ptr<!s8i>
// CIR-DAG: @in_tail = #cir.global_view<@flexible, [1 : i32, 1 : i32]> : !cir.ptr<!s32i>
// CIR-DAG: @before_record = #cir.global_view<@s offset -3> : !u64i
// CIR-DAG: @far = #cir.global_view<@x offset 8589934598> : !u64i
// CIR-DAG: @last_index = #cir.global_view<@bytes, [268435455 : i32]> : !u64i
// CIR-DAG: @after_last_index = #cir.global_view<@bytes offset 268435456> : !u64i
// CIR-DAG: @far_before = #cir.global_view<@x offset -1099511627772> : !u64i
// CIR-DAG: @after_function = #cir.global_view<@f offset 1> : !cir.ptr<!s8i>
// CIR-DAG: @function_int = #cir.global_view<@f offset 16> : !u64i
// CIR-DAG: @second = #cir.global_view<@r, [1 : i32]> : !cir.ptr<!s32i>
// CIR-DAG: @in_third = #cir.global_view<@r, [2 : i32] offset 3> : !cir.ptr<!s8i>
// CIR-DAG: @after_union = #cir.global_view<@q, [3]> : !cir.ptr<!s32i>
// CIR-DAG: @in_union = #cir.global_view<@q, [2, 1, 1]> : !cir.ptr<!s8i>

// LLVM-DAG: @in_scalar = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @x, i64 6)
// LLVM-DAG: @in_double = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @u, i64 11)
// LLVM-DAG: @in_padding = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @s, i64 2)
// LLVM-DAG: @in_inner_padding = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @o, i64 1)
// LLVM-DAG: @in_tail_padding = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @s, i64 20)
// LLVM-DAG: @record_end = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @s, i64 24)
// LLVM-DAG: @in_unknown = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @unknown, i64 5)
// LLVM-DAG: @in_tail = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @flexible, i64 8)
// LLVM-DAG: @last_index = global i64 ptrtoint (ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @bytes, i64 268435455) to i64)
// LLVM-DAG: @after_last_index = global i64 ptrtoint (ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @bytes, i64 268435456) to i64)
// LLVM-DAG: @before_record = global i64 ptrtoint (ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @s, i64 -3) to i64)
// LLVM-DAG: @far = global i64 ptrtoint (ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @x, i64 8589934598) to i64)
// LLVM-DAG: @far_before = global i64 ptrtoint (ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @x, i64 -1099511627772) to i64)
// LLVM-DAG: @after_function = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @f, i64 1)
// LLVM-DAG: @function_int = global i64 ptrtoint (ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @f, i64 16) to i64)
// LLVM-DAG: @second = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @r, i64 4)
// LLVM-DAG: @in_third = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @r, i64 11)
// LLVM-DAG: @after_union = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @q, i64 16)
// LLVM-DAG: @in_union = global ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @q, i64 13)

// A variable whose type changes for its own initializer, which points into it.
struct Link { struct Link *next; };
struct Node { union W w; int pad; struct Link link; };
struct Node node = {{1}, 2, {&node.link}};
void *local_node(void) {
  static struct Node local = {{1}, 2, {&local.link}};
  return &local;
}

// CIR-DAG: @node = {{.*}}#cir.global_view<@node, [3]>}> : !rec_Link}>
// CIR-DAG: @local_node.local = {{.*}}#cir.global_view<@local_node.local, [3]>}> : !rec_Link}>
// LLVM-DAG: @node = {{.*}}%struct.Link { ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @node, i64 16) }
// LLVM-DAG: @local_node.local = {{.*}}%struct.Link { ptr getelementptr{{( inbounds)?( nuw)?}} (i8, ptr @local_node.local, i64 16) }
