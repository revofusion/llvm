// RUN: %clang_cc1 -x c -ffreestanding -triple x86_64-unknown-linux -fclangir -emit-cir -o %t.cir %s
// RUN: FileCheck --check-prefix=CIR --input-file=%t.cir %s
// RUN: %clang_cc1 -x c -ffreestanding -triple x86_64-unknown-linux -fclangir -emit-llvm -o %t.ll %s
// RUN: FileCheck --check-prefix=LLVM --input-file=%t.ll %s

unsigned char test_addcarryx_u32(unsigned char cf, unsigned int x,
                                 unsigned int y, unsigned int *out) {
  // CIR-LABEL: cir.func {{.*}}@test_addcarryx_u32
  // CIR: cir.cmp ne %{{.*}}, %{{.*}} : !u8i
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u32i
  // CIR: cir.add.overflow %{{.*}}, %{{.*}} : !u32i -> !u32i
  // CIR: cir.add.overflow %{{.*}}, %{{.*}} : !u32i -> !u32i
  // CIR: cir.store %{{.*}}, %{{.*}} : !u32i, !cir.ptr<!u32i>
  // CIR: cir.or %{{.*}}, %{{.*}} : !cir.bool
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u8i
  // LLVM-LABEL: define {{.*}}i8 @test_addcarryx_u32
  // LLVM: call { i32, i1 } @llvm.uadd.with.overflow.i32
  // LLVM: call { i32, i1 } @llvm.uadd.with.overflow.i32
  return __builtin_ia32_addcarryx_u32(cf, x, y, out);
}

unsigned char test_addcarryx_u64(unsigned char cf, unsigned long long x,
                                 unsigned long long y,
                                 unsigned long long *out) {
  // CIR-LABEL: cir.func {{.*}}@test_addcarryx_u64
  // CIR: cir.cmp ne %{{.*}}, %{{.*}} : !u8i
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u64i
  // CIR: cir.add.overflow %{{.*}}, %{{.*}} : !u64i -> !u64i
  // CIR: cir.add.overflow %{{.*}}, %{{.*}} : !u64i -> !u64i
  // CIR: cir.store %{{.*}}, %{{.*}} : !u64i, !cir.ptr<!u64i>
  // CIR: cir.or %{{.*}}, %{{.*}} : !cir.bool
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u8i
  // LLVM-LABEL: define {{.*}}i8 @test_addcarryx_u64
  // LLVM: call { i64, i1 } @llvm.uadd.with.overflow.i64
  // LLVM: call { i64, i1 } @llvm.uadd.with.overflow.i64
  return __builtin_ia32_addcarryx_u64(cf, x, y, out);
}

unsigned char test_subborrow_u32(unsigned char cf, unsigned int x,
                                 unsigned int y, unsigned int *out) {
  // CIR-LABEL: cir.func {{.*}}@test_subborrow_u32
  // CIR: cir.cmp ne %{{.*}}, %{{.*}} : !u8i
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u32i
  // CIR: cir.sub.overflow %{{.*}}, %{{.*}} : !u32i -> !u32i
  // CIR: cir.sub.overflow %{{.*}}, %{{.*}} : !u32i -> !u32i
  // CIR: cir.store %{{.*}}, %{{.*}} : !u32i, !cir.ptr<!u32i>
  // CIR: cir.or %{{.*}}, %{{.*}} : !cir.bool
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u8i
  // LLVM-LABEL: define {{.*}}i8 @test_subborrow_u32
  // LLVM: call { i32, i1 } @llvm.usub.with.overflow.i32
  // LLVM: call { i32, i1 } @llvm.usub.with.overflow.i32
  return __builtin_ia32_subborrow_u32(cf, x, y, out);
}

unsigned char test_subborrow_u64(unsigned char cf, unsigned long long x,
                                 unsigned long long y,
                                 unsigned long long *out) {
  // CIR-LABEL: cir.func {{.*}}@test_subborrow_u64
  // CIR: cir.cmp ne %{{.*}}, %{{.*}} : !u8i
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u64i
  // CIR: cir.sub.overflow %{{.*}}, %{{.*}} : !u64i -> !u64i
  // CIR: cir.sub.overflow %{{.*}}, %{{.*}} : !u64i -> !u64i
  // CIR: cir.store %{{.*}}, %{{.*}} : !u64i, !cir.ptr<!u64i>
  // CIR: cir.or %{{.*}}, %{{.*}} : !cir.bool
  // CIR: cir.cast bool_to_int %{{.*}} : !cir.bool -> !u8i
  // LLVM-LABEL: define {{.*}}i8 @test_subborrow_u64
  // LLVM: call { i64, i1 } @llvm.usub.with.overflow.i64
  // LLVM: call { i64, i1 } @llvm.usub.with.overflow.i64
  return __builtin_ia32_subborrow_u64(cf, x, y, out);
}

unsigned char test_subborrow_u64_volatile(unsigned char cf,
                                          unsigned long long x,
                                          unsigned long long y,
                                          volatile unsigned long long *out) {
  // CIR-LABEL: cir.func {{.*}}@test_subborrow_u64_volatile
  // CIR: cir.store volatile %{{.*}}, %{{.*}} : !u64i, !cir.ptr<!u64i>
  // LLVM-LABEL: define {{.*}}i8 @test_subborrow_u64_volatile
  // LLVM: store volatile i64
  return __builtin_ia32_subborrow_u64(cf, x, y, out);
}
