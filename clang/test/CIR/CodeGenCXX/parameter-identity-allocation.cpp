// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++17 -fsized-deallocation -fclangir -emit-cir %s -o %t
// RUN: FileCheck %s --input-file=%t --check-prefix=ALIGNED-NEW
// RUN: FileCheck %s --input-file=%t --check-prefix=ALIGNED-ARRAY-NEW
// RUN: FileCheck %s --input-file=%t --check-prefix=SIZED-DELETE
// RUN: FileCheck %s --input-file=%t --check-prefix=SIZED-ARRAY-DELETE
// RUN: FileCheck %s --input-file=%t --check-prefix=ALIGNED-DELETE
// RUN: FileCheck %s --input-file=%t --check-prefix=ALIGNED-ARRAY-DELETE
// RUN: FileCheck %s --input-file=%t --check-prefix=CLASS-NEW
// RUN: FileCheck %s --input-file=%t --check-prefix=CLASS-DELETE

// Do not declare the global allocation functions: their parameters must come
// from Sema::DeclareGlobalAllocationFunction, not source declarations.
struct Plain { int value; ~Plain(); };
struct alignas(64) Aligned { int value; ~Aligned(); };
Plain *make_plain() { return new Plain; }
Plain *make_plain_array() { return new Plain[2]; }
void destroy_plain(Plain *p) { delete p; }
void destroy_plain_array(Plain *p) { delete[] p; }
Aligned *make_aligned() { return new Aligned; }
Aligned *make_aligned_array() { return new Aligned[2]; }
void destroy_aligned(Aligned *p) { delete p; }
void destroy_aligned_array(Aligned *p) { delete[] p; }

// ALIGNED-NEW: cir.func{{.*}} @_ZnwmSt11align_val_t(
// ALIGNED-NEW-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// ALIGNED-NEW-SAME: owner = "_ZnwmSt11align_val_t", role = "source"
// ALIGNED-NEW-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// ALIGNED-NEW-SAME: owner = "_ZnwmSt11align_val_t", role = "source"
// ALIGNED-ARRAY-NEW: cir.func{{.*}} @_ZnamSt11align_val_t(
// ALIGNED-ARRAY-NEW-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// ALIGNED-ARRAY-NEW-SAME: owner = "_ZnamSt11align_val_t", role = "source"
// ALIGNED-ARRAY-NEW-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// ALIGNED-ARRAY-NEW-SAME: owner = "_ZnamSt11align_val_t", role = "source"
// SIZED-DELETE: cir.func{{.*}} @_ZdlPvm(
// SIZED-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// SIZED-DELETE-SAME: owner = "_ZdlPvm", role = "source"
// SIZED-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// SIZED-DELETE-SAME: owner = "_ZdlPvm", role = "source"
// SIZED-ARRAY-DELETE: cir.func{{.*}} @_ZdaPvm(
// SIZED-ARRAY-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// SIZED-ARRAY-DELETE-SAME: owner = "_ZdaPvm", role = "source"
// SIZED-ARRAY-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// SIZED-ARRAY-DELETE-SAME: owner = "_ZdaPvm", role = "source"
// ALIGNED-DELETE: cir.func{{.*}} @_ZdlPvmSt11align_val_t(
// ALIGNED-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// ALIGNED-DELETE-SAME: owner = "_ZdlPvmSt11align_val_t", role = "source"
// ALIGNED-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// ALIGNED-DELETE-SAME: owner = "_ZdlPvmSt11align_val_t", role = "source"
// ALIGNED-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 2 : i64
// ALIGNED-DELETE-SAME: owner = "_ZdlPvmSt11align_val_t", role = "source"
// ALIGNED-ARRAY-DELETE: cir.func{{.*}} @_ZdaPvmSt11align_val_t(
// ALIGNED-ARRAY-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// ALIGNED-ARRAY-DELETE-SAME: owner = "_ZdaPvmSt11align_val_t", role = "source"
// ALIGNED-ARRAY-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// ALIGNED-ARRAY-DELETE-SAME: owner = "_ZdaPvmSt11align_val_t", role = "source"
// ALIGNED-ARRAY-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 2 : i64
// ALIGNED-ARRAY-DELETE-SAME: owner = "_ZdaPvmSt11align_val_t", role = "source"

// Source-declared class operators must retain their own coordinates, separately
// from the implicit global operators above. These static methods have no this.
struct Local {
  static void *operator new(__SIZE_TYPE__);
  static void operator delete(void *, __SIZE_TYPE__);
  int value;
};
Local *make_local() { return new Local; }
void destroy_local(Local *p) { delete p; }
// CLASS-NEW: cir.func{{.*}} @_ZN5LocalnwEm(
// CLASS-NEW-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// CLASS-NEW-SAME: owner = "_ZN5LocalnwEm", role = "source"
// CLASS-DELETE: cir.func{{.*}} @_ZN5LocaldlEPvm(
// CLASS-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 0 : i64
// CLASS-DELETE-SAME: owner = "_ZN5LocaldlEPvm", role = "source"
// CLASS-DELETE-SAME: function_scope_depth = 0 : i64, function_scope_index = 1 : i64
// CLASS-DELETE-SAME: owner = "_ZN5LocaldlEPvm", role = "source"

// The constructed duplicate-identity negative remains in
// CIR/Transforms/abi-lowering/parameter-identity-invalid.cir (duplicate.cir).
// It checks the native ABI-pass refusal, not the distinct CIRGen AST guard,
// and does not introduce fabricated AST IDs in these positive tests.
