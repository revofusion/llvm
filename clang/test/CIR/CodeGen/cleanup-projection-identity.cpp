// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --check-prefix=SCOPED --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=MEMBER --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=RETURN --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=ARRAY --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=TEMPORARY --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=SCALAR --input-file=%t.cir %s
// RUN: FileCheck --check-prefix=MIXED --input-file=%t.cir %s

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

// Array elements use their indexed receiver identity and the exact automatic
// owner, rather than scalar temporary-cleanup tuples on the backing alloca.
// ARRAY-LABEL: cir.func{{.*}} @automatic_array
// ARRAY: [[STORAGE:%[0-9]+]] = cir.alloca "values"
// ARRAY-SAME: ast_automatic_object_identity
// ARRAY-NOT: ast_temporary_object_identities
// ARRAY: [[FIRST:%[0-9]+]] = cir.cast array_to_ptrdecay [[STORAGE]]
// ARRAY-SAME: ast_array_element_init = {extent = 2 : i64, index = 0 : i64}
// ARRAY: cir.call @_ZN12ArrayElementC1Ei([[FIRST]],
// ARRAY-NOT: constructed_object_identity
// ARRAY: [[SECOND:%[0-9]+]] = cir.ptr_stride [[FIRST]],
// ARRAY-SAME: ast_array_element_init = {extent = 2 : i64, index = 1 : i64}
// ARRAY: cir.call @_ZN12ArrayElementC1Ei([[SECOND]],
// ARRAY-NOT: constructed_object_identity
// ARRAY: cir.return

extern "C" int temporary_call_result_array() {
  const ScopedMember (&values)[2] = {make_member(1), make_member(2)};
  return values[0].value + values[1].value;
}

// An independently destructed temporary array must not collapse element
// registrations onto its materialization token or activate only the first one.
// TEMPORARY-LABEL: cir.func{{.*}} @temporary_call_result_array
// TEMPORARY-NOT: requires_observed_cleanup_activation
// TEMPORARY: cir.call @_Z11make_memberi
// TEMPORARY-NOT: requires_observed_cleanup_activation
// TEMPORARY: cir.call @_Z11make_memberi
// TEMPORARY-NOT: requires_observed_cleanup_activation
// TEMPORARY: cir.return

void consume_member(const ScopedMember &);
extern "C" void conditional_call_result(bool choose) {
  consume_member(choose ? make_member(1) : make_member(2));
}

// Both value alternatives belong to one whole-object lifetime. Their actual
// producing stores complete it on each path, without a post-join activation
// which would lose the distinction between the branch producers.
// SCALAR-LABEL: cir.func{{.*}} @conditional_call_result
// SCALAR: ast_temporary_object_identities = {{\[\{[^}]+\}, \{[^}]+\}\]}}
// SCALAR-NOT: requires_observed_cleanup_activation
// SCALAR: cir.call @_Z11make_memberi
// SCALAR: cir.call @_Z11make_memberi
// SCALAR-NOT: requires_observed_cleanup_activation
// SCALAR: cir.return

struct Choice {
  int value;
  Choice(const Choice &);
  ~Choice();
};
Choice make_choice();
void consume_choices(const Choice (&)[2]);
extern "C" void conditional_array(bool choose, const Choice &fallback) {
  consume_choices({choose ? make_choice() : fallback,
                   choose ? fallback : make_choice()});
}

// Factory and copy alternatives complete the exact indexed array elements.
// Whole-array destruction must not activate them as one scalar temporary.
// MIXED-LABEL: cir.func{{.*}} @conditional_array
// MIXED-NOT: requires_observed_cleanup_activation
// MIXED: [[ELEMENT0:%[0-9]+]] = cir.cast array_to_ptrdecay
// MIXED-SAME: ast_array_element_init = {extent = 2 : i64, index = 0 : i64}
// MIXED: [[RESULT0:%[0-9]+]] = cir.call @_Z11make_choicev()
// MIXED: cir.store {{.*}}[[RESULT0]], [[ELEMENT0]]
// MIXED: cir.call @_ZN6ChoiceC1ERKS_([[ELEMENT0]],
// MIXED-NOT: constructed_object_identity
// MIXED-NOT: requires_observed_cleanup_activation
// MIXED: [[ELEMENT1:%[0-9]+]] = cir.ptr_stride [[ELEMENT0]],
// MIXED-SAME: ast_array_element_init = {extent = 2 : i64, index = 1 : i64}
// MIXED: cir.call @_ZN6ChoiceC1ERKS_([[ELEMENT1]],
// MIXED-NOT: constructed_object_identity
// MIXED: [[RESULT1:%[0-9]+]] = cir.call @_Z11make_choicev()
// MIXED: cir.store {{.*}}[[RESULT1]], [[ELEMENT1]]
// MIXED-NOT: requires_observed_cleanup_activation
// MIXED: cir.return
