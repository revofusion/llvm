//===--- AeneasRecordIdentity.h - Canonical Aeneas record identity -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Single source of truth for Aeneas canonical record identity, unnamed-tag
// lexical ordinals, counter-dependent mangling detection, and producer field
// identity formatting. Shared by ClangIR codegen (producer) and clang_exporter
// (consumer) so the two sides cannot diverge.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_CIR_AENEASRECORDIDENTITY_H
#define LLVM_CLANG_CIR_AENEASRECORDIDENTITY_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"

#include <optional>
#include <string>

namespace clang {
class FieldDecl;
class FunctionDecl;
class MangleContext;
class NamedDecl;
class QualType;
class RecordDecl;
class SourceManager;
} // namespace clang

namespace cir::aeneas {

/// Optional per-ASTContext cache and cycle-guard state shared across recursive
/// calls to `computeCanonicalRecordIdentity`.
///
/// When `cache` is non-null, identities for complete record definitions whose
/// computation observed no cycle suppressions are memoized in `cache`;
/// provisional cycle-suppressed results are left uncached so subsequent
/// queries recompute the complete identity.
struct RecordIdentityState {
  llvm::DenseMap<const clang::RecordDecl *, std::string> *cache = nullptr;
  llvm::DenseSet<const clang::RecordDecl *> inProgress;
  unsigned cycleSuppressions = 0;
};

/// Environment-specific callbacks allowing both ClangIR codegen and
/// clang_exporter to execute the exact same canonical record-identity
/// algorithm while reusing their own caches, VFS/path resolution, and SHA-256
/// implementations.
struct RecordIdentityCallbacks {
  /// Deterministic MangleContext for the ASTContext (configured with
  /// `enableDeterministicAnonymousStructIds()`). May be null if unavailable.
  clang::MangleContext *mangleContext = nullptr;

  /// Optional lowercase hex SHA-256 digest over concatenated string parts.
  /// Defaults to `defaultSha256Hex` (backed by `llvm::SHA256`) when unset.
  llvm::function_ref<std::string(llvm::ArrayRef<llvm::StringRef>)> sha256Hex;

  /// Optional Clang USR generator (e.g., backed by a per-ASTContext USR
  /// cache). Defaults to `defaultGenerateUSR` when unset.
  llvm::function_ref<std::string(const clang::NamedDecl *)> generateUSR;

  /// Returns the canonical `"path:<real>\nsha256:<digest>\noffset:<n>"`
  /// physical layout source payload for `record`, or `std::nullopt` if
  /// unavailable. Consulted when a named record requires `#decl.<fnv1a64>`.
  llvm::function_ref<std::optional<std::string>(const clang::RecordDecl *)>
      layoutSourcePayload;

  /// Optional relative-path resolver for anonymous/local source locations.
  /// Resolves non-absolute `path` in place and returns true on success.
  /// Defaults to `sourceManager.getFileManager().makeAbsolutePath(path)`.
  llvm::function_ref<bool(const clang::SourceManager &,
                          llvm::SmallVectorImpl<char> &)>
      resolveRelativePath;
};

/// Default lowercase hex SHA-256 implementation backed by `llvm::SHA256`.
std::string defaultSha256Hex(llvm::ArrayRef<llvm::StringRef> parts);

/// Default Clang USR helper returning empty string on failure.
std::string defaultGenerateUSR(const clang::NamedDecl *decl);

/// True when `record` requires a physical layout source discriminator
/// (`#decl.<hash>` when named): anonymous, function-local, or not externally
/// visible.
bool recordNeedsLayoutSourceDiscriminator(const clang::RecordDecl *record);

/// True when any type the ABI must spell for `type` / `function` is an unnamed
/// type whose mangled spelling comes from a mangler-instance counter
/// (`$_N` / `UtN_`), making mangling order-dependent.
bool typeEmbedsUnnamedTypeCounter(clang::QualType type, unsigned depth = 0);
bool functionManglingEmbedsUnnamedTypeCounter(
    const clang::FunctionDecl *function);

/// Lexical ordinal of a function-local unnamed tag (closure or anonymous
/// struct/union/enum) among every unnamed tag its owning function's definition
/// spells, in traversal order (including rewritten default-argument
/// initializers).
std::optional<unsigned>
functionLocalUnnamedTagLexicalOrdinal(const clang::FunctionDecl *function,
                                      const clang::RecordDecl *record);

/// Compute the canonical Aeneas record identity string for `decl`.
/// Returns `std::nullopt` when no exact identity can be established (including
/// cycle suppression or missing required source provenance).
std::optional<std::string>
computeCanonicalRecordIdentity(const clang::RecordDecl *decl,
                               const RecordIdentityCallbacks &callbacks,
                               RecordIdentityState *state = nullptr);

/// Format the canonical Aeneas producer field identity from an already-computed
/// canonical owner record identity and the field's Clang USR (empty if none).
std::optional<std::string>
formatFieldDeclIdentity(llvm::StringRef ownerIdentity,
                        const clang::FieldDecl *decl,
                        llvm::StringRef memberUSR);

} // namespace cir::aeneas

namespace cir {
/// The name for users outside of this repository.
namespace record_identity = aeneas;
} // namespace cir

#endif // LLVM_CLANG_CIR_AENEASRECORDIDENTITY_H
