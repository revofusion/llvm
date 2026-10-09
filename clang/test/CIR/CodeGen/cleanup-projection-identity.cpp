// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --check-prefix=SCOPED --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=MEMBER --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=RETURN --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=ARRAY --input-file=%t.cir %s

struct ScopedMember {
  ~ScopedMember();
  int value;
};
ScopedMember make_member(int);
struct ScopedAggregate {
  unsigned offset;
  ScopedMember member;
};
void consume(const ScopedAggregate &);

extern "C" void single_scoped_cleanup(unsigned count) {
  for (unsigned i = 0; i < count; ++i)
    consume({i, make_member(11)});
}

// A projected call-result member shares the root allocation, not its normal
// cleanup activation. Register and destroy the complete aggregate exactly once.
// SCOPED-LABEL: cir.func{{.*}} @single_scoped_cleanup
// SCOPED: cir.alloca "ref.tmp
// SCOPED-SAME: ast_temporary_object_identities = [{{.*}}[[ROOT:\{[^}]*constructor_kind = "implicit_aggregate_initialization"[^}]*\}]]
// SCOPED: cir.call @_Z7consumeRK15ScopedAggregate
// SCOPED: cir.call @_ZN15ScopedAggregateD{{[12]}}Ev
// SCOPED-NOT: cir.call @_ZN15ScopedAggregateD
// SCOPED: cir.ast_temporary_cleanup_activation = {{\[}}[[ROOT]]{{\]}}
// SCOPED-NOT: cir.call @_ZN15ScopedAggregateD
// SCOPED: cir.return

// Destruction of that aggregate performs precisely one member destruction.
// MEMBER-LABEL: cir.func{{.*}} @_ZN15ScopedAggregateD2Ev
// MEMBER: cir.call @_ZN12ScopedMemberD1Ev
// MEMBER-NOT: cir.call @_ZN12ScopedMemberD
// MEMBER: cir.return

struct ArrayElement {
  explicit ArrayElement(int value) : value(value) {}
  ~ArrayElement() {}
  int value;
};
struct ReturnedArray {
  ArrayElement values[2];
};
ReturnedArray return_array() {
  return {{ArrayElement(4), ArrayElement(5)}};
}

// Array decay and element projection retain the return-storage root: these
// caller-owned objects must not acquire local temporary cleanup identities.
// RETURN-LABEL: cir.func{{.*}} @_Z12return_arrayv
// RETURN-NOT: constructed_object_identity
// RETURN-NOT: ast_temporary_object_identities
// RETURN: cir.call @_ZN12ArrayElementC1Ei
// RETURN-NOT: constructed_object_identity
// RETURN: cir.call @_ZN12ArrayElementC1Ei
// RETURN-NOT: constructed_object_identity
// RETURN: cir.return

extern "C" int automatic_array(int value) {
  ArrayElement values[] = {ArrayElement(0), ArrayElement(value)};
  return values[1].value;
}

// Conversely each directly initialized automatic array element has an exact
// temporary tuple on the backing alloca, with the same declaration transfer.
// ARRAY-LABEL: cir.func{{.*}} @automatic_array
// ARRAY: cir.alloca "values"
// ARRAY-SAME: ast_temporary_object_identities = [{{.*}}declaration_ordinal = [[FIRST:[0-9]+]] : i64{{.*}}instance_token = [[FIRST_TOKEN:"[^"]+"]]{{.*}}transferred_to_automatic_decl_ordinal = [[DEST:[0-9]+]] : i64{{.*}}declaration_ordinal = [[SECOND:[0-9]+]] : i64{{.*}}instance_token = [[SECOND_TOKEN:"[^"]+"]]{{.*}}transferred_to_automatic_decl_ordinal = [[DEST]] : i64
// ARRAY: cir.call @_ZN12ArrayElementC1Ei
// ARRAY-SAME: constructed_object_identity = {declaration_ordinal = [[FIRST]] : i64, instance_token = [[FIRST_TOKEN]], owner = @automatic_array}
// ARRAY: cir.call @_ZN12ArrayElementC1Ei
// ARRAY-SAME: constructed_object_identity = {declaration_ordinal = [[SECOND]] : i64, instance_token = [[SECOND_TOKEN]], owner = @automatic_array}
