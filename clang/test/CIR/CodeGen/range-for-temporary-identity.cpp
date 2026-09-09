// RUN: %clang_cc1 -std=c++14 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cir
// RUN: FileCheck --input-file=%t.cir %s
// RUN: %clang_cc1 -std=c++17 -triple x86_64-unknown-linux-gnu -fclangir -emit-cir %s -o %t.cxx17.cir
// RUN: FileCheck --input-file=%t.cxx17.cir %s

// Like ParamGenerator's iterator, this iterator has a nontrivial destructor
// and is returned by value. The begin/end bound temporaries are in synthesized
// VarDecl initializers, not in the range-for's written expression children.
struct Iterator {
  Iterator(const Iterator &);
  ~Iterator();
  const int &operator*() const;
  Iterator &operator++();
  bool operator!=(const Iterator &) const;
};
struct Generator {
  Iterator begin() const;
  Iterator end() const;
};
struct BodyTemporary {
  BodyTemporary();
  ~BodyTemporary();
};
void consume(const int &, const BodyTemporary &);

void synthesized_iterator_temporaries(const Generator &generator) {
  for (const auto &param : generator)
    consume(param, BodyTemporary{});
}

// The implicit begin/end temporaries precede the written body temporary. All
// three identities must use this exact function owner and distinct ordinals.
// CHECK-LABEL: cir.func{{.*}} @_Z32synthesized_iterator_temporariesRK9Generator(
// CHECK-DAG: ast_temporary_object_identities = [{{.*}}declaration_ordinal = 0 : i64{{.*}}function = @_Z32synthesized_iterator_temporariesRK9Generator
// CHECK-DAG: ast_temporary_object_identities = [{{.*}}declaration_ordinal = 1 : i64{{.*}}function = @_Z32synthesized_iterator_temporariesRK9Generator
// CHECK-DAG: ast_temporary_object_identities = [{{.*}}declaration_ordinal = 2 : i64{{.*}}function = @_Z32synthesized_iterator_temporariesRK9Generator
