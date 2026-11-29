//===--- AeneasRecordIdentity.cpp - Canonical Aeneas record identity ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Single source of truth for Aeneas canonical record identity, shared by
// ClangIR codegen (CIRGenRecordLayoutBuilder.cpp) and clang_exporter
// (symbol_identity.cpp).
//
//===----------------------------------------------------------------------===//

#include "clang/CIR/AeneasRecordIdentity.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/DynamicRecursiveASTVisitor.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/GlobalDecl.h"
#include "clang/AST/Mangle.h"
#include "clang/AST/ODRHash.h"
#include "clang/AST/Type.h"
#include "clang/Basic/FileManager.h"
#include "clang/Basic/SourceManager.h"
#include "clang/UnifiedSymbolResolution/USRGeneration.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SHA256.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <vector>

namespace cir::aeneas {

namespace {

std::string hashSha256(const RecordIdentityCallbacks &callbacks,
                       std::initializer_list<llvm::StringRef> parts) {
  llvm::ArrayRef<llvm::StringRef> ref(parts.begin(), parts.size());
  if (callbacks.sha256Hex)
    return callbacks.sha256Hex(ref);
  return defaultSha256Hex(ref);
}

std::string generateUSR(const clang::NamedDecl *decl,
                        const RecordIdentityCallbacks &callbacks) {
  if (!decl)
    return {};
  if (callbacks.generateUSR)
    return callbacks.generateUSR(decl);
  return defaultGenerateUSR(decl);
}

uint64_t fnv1a64(llvm::StringRef value) {
  uint64_t hash = 1469598103934665603ULL;
  for (unsigned char c : value) {
    hash ^= static_cast<uint64_t>(c);
    hash *= 1099511628211ULL;
  }
  return hash;
}

std::string hex64(uint64_t value) {
  static constexpr char kHex[] = "0123456789abcdef";
  char buf[16];
  for (int i = 15; i >= 0; --i) {
    buf[i] = kHex[value & 0xfU];
    value >>= 4U;
  }
  return std::string(buf, 16);
}

const clang::FunctionTemplateDecl *
getEnclosingFunctionTemplatePattern(const clang::RecordDecl *record,
                                    bool &isLocalRecord) {
  for (const clang::DeclContext *context = record->getDeclContext(); context;
       context = context->getParent()) {
    const auto *function = clang::dyn_cast<clang::FunctionDecl>(context);
    if (!function)
      continue;

    isLocalRecord = true;
    const clang::FunctionDecl *pattern =
        function->getTemplateInstantiationPattern();
    if (!pattern)
      pattern = function;
    if (const auto *functionTemplate = pattern->getDescribedFunctionTemplate())
      return functionTemplate;
  }
  return nullptr;
}

const clang::FunctionDecl *
enclosingFunctionForRecord(const clang::RecordDecl *record) {
  if (!record)
    return nullptr;
  for (const clang::DeclContext *context = record->getDeclContext(); context;
       context = context->getParent()) {
    if (const auto *function = clang::dyn_cast<clang::FunctionDecl>(context))
      return function;
  }
  return nullptr;
}

struct StableSourceRecordLocation final {
  std::string file;
  unsigned offset = 0;
  unsigned line = 0;
  unsigned column = 0;
};

std::optional<StableSourceRecordLocation>
stableSourceRecordLocation(const clang::SourceManager &sourceManager,
                           clang::SourceLocation location,
                           const RecordIdentityCallbacks &callbacks) {
  if (location.isInvalid() || location.isMacroID())
    return std::nullopt;
  const clang::FileIDAndOffset decomposed =
      sourceManager.getDecomposedLoc(location);
  if (decomposed.first.isInvalid())
    return std::nullopt;
  const clang::PresumedLoc presumed = sourceManager.getPresumedLoc(location);
  if (!presumed.isValid() || !presumed.getFilename())
    return std::nullopt;

  llvm::SmallString<256> normalizedFile(presumed.getFilename());
  if (!llvm::sys::path::is_absolute(normalizedFile)) {
    if (callbacks.resolveRelativePath) {
      if (!callbacks.resolveRelativePath(sourceManager, normalizedFile))
        return std::nullopt;
    } else {
      sourceManager.getFileManager().makeAbsolutePath(normalizedFile);
    }
  }
  llvm::sys::path::remove_dots(normalizedFile, /*remove_dot_dot=*/true);
  if (normalizedFile.empty() || !llvm::sys::path::is_absolute(normalizedFile))
    return std::nullopt;

  return StableSourceRecordLocation{normalizedFile.str().str(),
                                    decomposed.second, presumed.getLine(),
                                    presumed.getColumn()};
}

std::optional<llvm::StringRef>
stableSourceRecordTagKind(const clang::RecordDecl *record) {
  if (record->isStruct())
    return "struct";
  if (record->isClass())
    return "class";
  if (record->isUnion())
    return "union";
  return std::nullopt;
}

std::optional<std::string>
stableSourceRecordPatternUSR(const clang::FunctionTemplateDecl *enclosingTemplate,
                             const RecordIdentityCallbacks &callbacks) {
  if (!enclosingTemplate)
    return std::string();
  std::string usr = generateUSR(enclosingTemplate->getTemplatedDecl(), callbacks);
  if (usr.empty())
    return std::nullopt;
  return usr;
}

std::optional<std::string>
localRecordSourceIdentity(const clang::RecordDecl *record,
                          const RecordIdentityCallbacks &callbacks) {
  bool isLocalRecord = false;
  const clang::FunctionTemplateDecl *enclosingTemplate =
      getEnclosingFunctionTemplatePattern(record, isLocalRecord);
  const clang::SourceLocation recordLocation = record->getLocation();
  if (!isLocalRecord || recordLocation.isInvalid() ||
      recordLocation.isMacroID())
    return std::nullopt;

  const clang::SourceManager &sourceManager =
      record->getASTContext().getSourceManager();
  const auto sourceLocation = stableSourceRecordLocation(
      sourceManager, sourceManager.getSpellingLoc(recordLocation), callbacks);
  const auto tagKind = stableSourceRecordTagKind(record);
  const auto patternUSR =
      stableSourceRecordPatternUSR(enclosingTemplate, callbacks);
  if (!sourceLocation || !tagKind || !patternUSR)
    return std::nullopt;

  std::string identity;
  llvm::raw_string_ostream stream(identity);
  stream << "cxx-source-record:v1:" << sourceLocation->file.size() << ':'
         << sourceLocation->file << ':' << sourceLocation->offset << ':'
         << sourceLocation->line << ':' << sourceLocation->column << ':'
         << *tagKind << ':' << patternUSR->size() << ':' << *patternUSR;
  stream.flush();
  return identity;
}

std::optional<std::string>
localMacroRecordSourceIdentity(const clang::RecordDecl *record,
                               const RecordIdentityCallbacks &callbacks) {
  bool isLocalRecord = false;
  const clang::FunctionTemplateDecl *enclosingTemplate =
      getEnclosingFunctionTemplatePattern(record, isLocalRecord);
  const clang::SourceLocation recordLocation = record->getLocation();
  if (!isLocalRecord || recordLocation.isInvalid() ||
      !recordLocation.isMacroID())
    return std::nullopt;

  const clang::SourceManager &sourceManager =
      record->getASTContext().getSourceManager();
  const auto expansionLocation = stableSourceRecordLocation(
      sourceManager, sourceManager.getExpansionLoc(recordLocation), callbacks);
  const auto spellingLocation = stableSourceRecordLocation(
      sourceManager, sourceManager.getSpellingLoc(recordLocation), callbacks);
  const auto tagKind = stableSourceRecordTagKind(record);
  const auto patternUSR =
      stableSourceRecordPatternUSR(enclosingTemplate, callbacks);
  if (!expansionLocation || !spellingLocation || !tagKind || !patternUSR)
    return std::nullopt;

  std::string identity;
  llvm::raw_string_ostream stream(identity);
  stream << "cxx-source-record:v2:" << expansionLocation->file.size() << ':'
         << expansionLocation->file << ':' << expansionLocation->offset << ':'
         << expansionLocation->line << ':' << expansionLocation->column << ':'
         << spellingLocation->file.size() << ':' << spellingLocation->file
         << ':' << spellingLocation->offset << ':' << spellingLocation->line
         << ':' << spellingLocation->column << ':' << *tagKind << ':'
         << patternUSR->size() << ':' << *patternUSR;
  stream.flush();
  return identity;
}

std::optional<std::string>
anonymousRecordSourceDiscriminator(const clang::RecordDecl *record,
                                   const RecordIdentityCallbacks &callbacks) {
  if (!record || record->getIdentifier())
    return std::string();
  const clang::SourceLocation location = record->getLocation();
  if (location.isInvalid())
    return std::nullopt;
  const clang::SourceManager &sourceManager =
      record->getASTContext().getSourceManager();
  const auto expansion = stableSourceRecordLocation(
      sourceManager, sourceManager.getExpansionLoc(location), callbacks);
  const auto spelling = stableSourceRecordLocation(
      sourceManager, sourceManager.getSpellingLoc(location), callbacks);
  const auto tagKind = stableSourceRecordTagKind(record);
  if (!expansion || !spelling || !tagKind)
    return std::nullopt;
  std::ostringstream payload;
  payload << expansion->file.size() << ':' << expansion->file << ':'
          << expansion->offset << ':' << expansion->line << ':'
          << expansion->column << ':' << spelling->file.size() << ':'
          << spelling->file << ':' << spelling->offset << ':' << spelling->line
          << ':' << spelling->column << ':' << tagKind->str();
  const std::string payloadStr = payload.str();
  return hashSha256(callbacks, {"anonymous-record-source-v1", payloadStr});
}

struct UnnamedTagCollector : clang::DynamicRecursiveASTVisitor {
  llvm::SmallVector<const clang::TagDecl *, 16> tags;
  llvm::SmallPtrSet<const clang::TagDecl *, 16> seen;

  void add(const clang::TagDecl *tag) {
    if (!tag)
      return;
    tag = clang::cast<clang::TagDecl>(tag->getCanonicalDecl());
    if (tag->getIdentifier() || tag->getTypedefNameForAnonDecl())
      return;
    if (seen.insert(tag).second)
      tags.push_back(tag);
  }
  bool VisitLambdaExpr(clang::LambdaExpr *expr) override {
    add(expr->getLambdaClass());
    return true;
  }
  bool VisitTagDecl(clang::TagDecl *tag) override {
    const auto *record = clang::dyn_cast<clang::CXXRecordDecl>(tag);
    if (!record || !record->isLambda())
      add(tag);
    return true;
  }
  bool TraverseCXXDefaultArgExpr(clang::CXXDefaultArgExpr *expr) override {
    if (expr && expr->hasRewrittenInit())
      TraverseStmt(expr->getExpr());
    return true;
  }
  std::optional<unsigned> ordinal(const clang::RecordDecl *record) const {
    const auto *canonical =
        clang::cast<clang::TagDecl>(record->getCanonicalDecl());
    for (unsigned index = 0; index < tags.size(); ++index)
      if (tags[index] == canonical)
        return index;
    return std::nullopt;
  }
};

std::optional<std::string>
namespaceInitializerOwnerDiscriminator(const clang::RecordDecl *record,
                                       const RecordIdentityCallbacks &callbacks) {
  const clang::VarDecl *owner = nullptr;
  unsigned ownerOrdinal = 0;
  for (const clang::Decl *decl : record->getLexicalDeclContext()->decls()) {
    const auto *variable = clang::dyn_cast<clang::VarDecl>(decl);
    if (!variable || !variable->hasInit() ||
        variable->getDescribedVarTemplate() ||
        clang::isa<clang::VarTemplateSpecializationDecl>(variable))
      continue;
    UnnamedTagCollector collector;
    collector.TraverseStmt(const_cast<clang::Expr *>(variable->getInit()));
    const std::optional<unsigned> ordinal = collector.ordinal(record);
    if (!ordinal)
      continue;
    if (owner)
      return std::nullopt;
    owner = variable;
    ownerOrdinal = *ordinal;
  }
  if (!owner)
    return std::string();

  // A structured binding's DecompositionDecl has no name, so it has no Clang
  // USR. Its binding names are source spellings that no other variable in the
  // same lexical context may reuse, and they cannot alias a USR ("c:" prefix).
  std::string usr;
  if (const auto *decomposition =
          clang::dyn_cast<clang::DecompositionDecl>(owner)) {
    usr = "decomposition:";
    bool first = true;
    for (const clang::BindingDecl *binding : decomposition->bindings()) {
      if (!binding->getIdentifier())
        return std::nullopt;
      if (!first)
        usr += ",";
      first = false;
      usr += binding->getName().str();
    }
    if (first)
      return std::nullopt;
  } else {
    usr = generateUSR(owner, callbacks);
    if (usr.empty())
      return std::nullopt;
  }
  const std::string ordinalStr = std::to_string(ownerOrdinal);
  return hashSha256(callbacks, {"record-namespace-initializer-owner-v1", usr,
                                ":", ordinalStr});
}

void collectTemplateArgumentRecordOwners(
    clang::QualType type, std::vector<const clang::RecordDecl *> &owners) {
  if (type.isNull())
    return;
  type = type.getCanonicalType();
  if (const auto *recordType = type->getAs<clang::RecordType>()) {
    owners.push_back(recordType->getDecl());
    return;
  }
  if (const auto *memberPointer = type->getAs<clang::MemberPointerType>()) {
    if (const clang::Type *classType =
            memberPointer->getQualifier().getAsType())
      collectTemplateArgumentRecordOwners(clang::QualType(classType, 0),
                                          owners);
    collectTemplateArgumentRecordOwners(memberPointer->getPointeeType(),
                                        owners);
    return;
  }
  if (const auto *function = type->getAs<clang::FunctionProtoType>()) {
    collectTemplateArgumentRecordOwners(function->getReturnType(), owners);
    for (clang::QualType parameter : function->param_types())
      collectTemplateArgumentRecordOwners(parameter, owners);
    return;
  }
  if (const auto *function = type->getAs<clang::FunctionNoProtoType>()) {
    collectTemplateArgumentRecordOwners(function->getReturnType(), owners);
    return;
  }
  if (const auto *array = type->getAsArrayTypeUnsafe()) {
    collectTemplateArgumentRecordOwners(array->getElementType(), owners);
    return;
  }
  if (const auto *atomic = type->getAs<clang::AtomicType>()) {
    collectTemplateArgumentRecordOwners(atomic->getValueType(), owners);
    return;
  }
  if (const auto *pack = type->getAs<clang::PackExpansionType>()) {
    collectTemplateArgumentRecordOwners(pack->getPattern(), owners);
    return;
  }
  const clang::QualType pointee = type->getPointeeType();
  if (!pointee.isNull())
    collectTemplateArgumentRecordOwners(pointee, owners);
}

const clang::CXXRecordDecl *stableSpecializationODROwner(
    const clang::CXXRecordDecl *record,
    const clang::ClassTemplateSpecializationDecl *specialization) {
  if (!record || !specialization)
    return record;
  // An instantiated specialization's selected partial pattern and completeness
  // can change during lazy instantiation. Exact TemplateArgs and recursively
  // owned argument identities already distinguish it. Only source-owned
  // specialization declarations contribute their parsed ODR fact: explicit
  // concrete specializations and partial-specialization patterns. Primary
  // template declarations continue through the record path.
  if (specialization->getSpecializationKind() !=
          clang::TSK_ExplicitSpecialization &&
      !clang::isa<clang::ClassTemplatePartialSpecializationDecl>(
          specialization))
    return nullptr;
  return record->getDefinition();
}

std::optional<std::string>
computeCanonicalRecordIdentityImpl(const clang::RecordDecl *decl,
                                   const RecordIdentityCallbacks &callbacks,
                                   RecordIdentityState &state);

// Deterministic anchor for the owning function. Constructors and destructors
// need an explicit structor variant to have one mangling.
//
// A mangled name is only usable as an anchor while it is a pure function of
// the source. Clang spells an unnamed type by its position in the mangler's
// own request sequence ($_0, $_1, Ut0_, ...), so a specialization on an
// unnamed type mangles differently depending on what was mangled before it,
// and two readers of the same source disagree. Those owners anchor on their
// USR instead, which names the unnamed type through its first enumerator or
// declaration and is therefore recomputable by any reader.
std::string mangledFunctionAnchor(const clang::FunctionDecl *function,
                                  const RecordIdentityCallbacks &callbacks,
                                  RecordIdentityState &state) {
  if (!function || !callbacks.mangleContext)
    return {};
  clang::MangleContext &mangleContext = *callbacks.mangleContext;
  // A declaration the ABI never mangles (C linkage, main, ...) must not reach
  // MangleContext::mangleName: it asserts. Its USR is still a unique,
  // source-derived anchor, so closures inside such functions keep their
  // lexical-ordinal identity instead of failing closed.
  if (!mangleContext.shouldMangleDeclName(function) ||
      functionManglingEmbedsUnnamedTypeCounter(function)) {
    const std::string usr = generateUSR(function, callbacks);
    if (usr.empty())
      return {};
    std::string anchor = "usr:" + usr;
    // Raw USRs can erase distinct closure arguments of a specialization.
    // Keep their exact structural owners without using mangler-local counters.
    std::string argumentOwners;
    bool complete = true;
    bool hasOwner = false;
    auto appendArgument = [&](const clang::TemplateArgument &argument,
                              auto &self) -> void {
      if (argument.getKind() == clang::TemplateArgument::Pack) {
        argumentOwners += "[";
        for (const auto &element : argument.pack_elements())
          self(element, self);
        argumentOwners += "]";
        return;
      }
      argumentOwners += "(";
      if (argument.getKind() == clang::TemplateArgument::Type) {
        std::vector<const clang::RecordDecl *> owners;
        collectTemplateArgumentRecordOwners(argument.getAsType(), owners);
        for (const auto *owner : owners) {
          auto identity =
              computeCanonicalRecordIdentityImpl(owner, callbacks, state);
          if (!identity || identity->empty()) {
            complete = false;
            continue;
          }
          hasOwner = true;
          argumentOwners += std::to_string(identity->size()) + ":" + *identity;
        }
      }
      argumentOwners += ")";
    };
    if (const auto *arguments = function->getTemplateSpecializationArgs())
      for (const auto &argument : arguments->asArray())
        appendArgument(argument, appendArgument);
    if (!complete)
      return {};
    if (hasOwner)
      anchor += "#function-argowners:" +
                hashSha256(callbacks, {"function-template-record-owners-v1",
                                       argumentOwners});
    // A method's raw USR can erase the identity of its enclosing closure.
    // Follow the actual lexical record owner, not a mangler-local ordinal;
    // each enclosing lambda is owned outside the current method body.
    if (const auto *method = clang::dyn_cast<clang::CXXMethodDecl>(function)) {
      auto parentIdentity = computeCanonicalRecordIdentityImpl(
          method->getParent(), callbacks, state);
      if (!parentIdentity || parentIdentity->empty())
        return {};
      anchor += "#function-record-owner:" +
                hashSha256(callbacks, {"function-lexical-record-owner-v1",
                                       *parentIdentity});
    }
    return anchor;
  }
  clang::GlobalDecl target;
  if (const auto *ctor = clang::dyn_cast<clang::CXXConstructorDecl>(function))
    target = clang::GlobalDecl(ctor, clang::Ctor_Complete);
  else if (const auto *dtor =
               clang::dyn_cast<clang::CXXDestructorDecl>(function))
    target = clang::GlobalDecl(dtor, clang::Dtor_Complete);
  else
    target = clang::GlobalDecl(function);
  std::string anchor;
  llvm::raw_string_ostream stream(anchor);
  mangleContext.mangleName(target, stream);
  stream.flush();
  return anchor;
}

std::optional<std::string>
computeCanonicalRecordIdentityImpl(const clang::RecordDecl *decl,
                                   const RecordIdentityCallbacks &callbacks,
                                   RecordIdentityState &state) {
  if (!decl)
    return std::nullopt;
  const clang::RecordDecl *definition = decl->getDefinition();
  const clang::RecordDecl *record = definition ? definition : decl;
  // A concrete specialization's definition owns its exact substituted
  // TemplateArgument sequence. Canonicalizing through a retained partial-
  // specialization pattern erases distinct packs before identity hashing.
  if (!clang::isa<clang::ClassTemplateSpecializationDecl>(record)) {
    if (const auto *canonical = clang::dyn_cast_or_null<clang::RecordDecl>(
            record->getCanonicalDecl())) {
      record =
          canonical->getDefinition() ? canonical->getDefinition() : canonical;
    }
  }
  const bool identityIsFinal =
      record->getDefinition() &&
      record->getDefinition()->isCompleteDefinition();
  if (state.cache && identityIsFinal) {
    if (const auto found = state.cache->find(record);
        found != state.cache->end()) {
      if (found->second.empty())
        return std::nullopt;
      return found->second;
    }
  }
  if (!state.inProgress.insert(record).second) {
    ++state.cycleSuppressions;
    return std::nullopt;
  }
  const unsigned entryCycleSuppressions = state.cycleSuppressions;
  llvm::scope_exit eraseRecord([&] { state.inProgress.erase(record); });
  auto finish =
      [&](std::optional<std::string> result) -> std::optional<std::string> {
    const bool observedCycleSuppression =
        state.cycleSuppressions != entryCycleSuppressions;
    if (state.cache && identityIsFinal && !observedCycleSuppression)
      state.cache->insert_or_assign(record, result.value_or(std::string()));
    return result;
  };

  // Clang's source and layout views can disagree on whether an injected
  // anonymous aggregate has a USR. Its containing record, exact injected-field
  // ordinal, and source location provide one identity for both views.
  if (!record->getIdentifier()) {
    const clang::DeclContext *context = record->getDeclContext();
    const auto *parent =
        context ? clang::dyn_cast<clang::RecordDecl>(
                      clang::Decl::castFromDeclContext(context))
                : nullptr;
    std::optional<unsigned> injectedFieldIndex;
    if (parent) {
      for (const clang::FieldDecl *field : parent->fields()) {
        const auto *fieldRecord =
            field->getType()->getAsCanonical<clang::RecordType>();
        if (fieldRecord && fieldRecord->getDecl()->getCanonicalDecl() ==
                               record->getCanonicalDecl()) {
          injectedFieldIndex = field->getFieldIndex();
          break;
        }
      }
    }
    auto parentIdentity =
        parent ? computeCanonicalRecordIdentityImpl(parent, callbacks, state)
               : std::nullopt;
    auto sourceDiscriminator =
        anonymousRecordSourceDiscriminator(record, callbacks);
    if (parentIdentity && !parentIdentity->empty() && injectedFieldIndex &&
        sourceDiscriminator) {
      return finish("clang-anonymous-record:v1:" +
                    std::to_string(parentIdentity->size()) + ":" +
                    *parentIdentity + ":" +
                    std::to_string(*injectedFieldIndex) + ":" +
                    *sourceDiscriminator);
    }
  }

  std::string identity = generateUSR(record, callbacks);
  if (!identity.empty()) {
    const auto *cxxRecord = clang::dyn_cast<clang::CXXRecordDecl>(record);
    const auto *concreteSpecialization =
        clang::dyn_cast_or_null<clang::ClassTemplateSpecializationDecl>(
            cxxRecord);
    // Referenced-only concrete specializations can remain incomplete while
    // still owning an exact substituted TemplateArgument sequence.
    const bool specializationBearing =
        concreteSpecialization ||
        (cxxRecord && cxxRecord->isCompleteDefinition() &&
         cxxRecord->getDescribedClassTemplate() != nullptr);
    if (specializationBearing) {
      clang::ODRHash argumentHash;
      if (concreteSpecialization) {
        const auto *specialization = concreteSpecialization;
        for (const clang::TemplateArgument &argument :
             specialization->getTemplateArgs().asArray())
          argumentHash.AddTemplateArgument(argument);
        std::ostringstream exactArgumentOwners;
        bool hasExactArgumentOwner = false;
        bool exactArgumentOwnersComplete = true;
        std::size_t argumentIndex = 0;
        // A pack argument names its element types: a variadic trait such as
        // std::conjunction<B...> distinguishes sibling closures only through
        // the pack, so owner identities come from the flattened leaf sequence.
        // Leaves are indexed in visit order; a sequence without packs
        // enumerates exactly as before.
        auto visitArgument = [&](const clang::TemplateArgument &argument,
                                 auto &self) -> void {
          if (argument.getKind() == clang::TemplateArgument::Pack) {
            for (const clang::TemplateArgument &element :
                 argument.pack_elements())
              self(element, self);
            return;
          }
          if (argument.getKind() == clang::TemplateArgument::Type) {
            std::vector<const clang::RecordDecl *> argumentRecords;
            collectTemplateArgumentRecordOwners(argument.getAsType(),
                                                argumentRecords);
            for (std::size_t ownerIndex = 0;
                 ownerIndex < argumentRecords.size(); ++ownerIndex) {
              const clang::RecordDecl *argumentRecord =
                  argumentRecords[ownerIndex];
              // Identity observation must not instantiate a referenced-only
              // argument specialization: doing so conditionally adds its ODR
              // suffix and makes the enclosing owner depend on lowering order
              // rather than the compiler TemplateArgument graph.
              auto argumentOwner = computeCanonicalRecordIdentityImpl(
                  argumentRecord, callbacks, state);
              if (!argumentOwner || argumentOwner->empty()) {
                exactArgumentOwnersComplete = false;
                continue;
              }
              hasExactArgumentOwner = true;
              exactArgumentOwners << argumentIndex;
              if (ownerIndex != 0)
                exactArgumentOwners << "." << ownerIndex;
              exactArgumentOwners << ':' << argumentOwner->size() << ':'
                                  << *argumentOwner << ';';
            }
          }
          ++argumentIndex;
        };
        for (const clang::TemplateArgument &argument :
             specialization->getTemplateArgs().asArray())
          visitArgument(argument, visitArgument);
        if (!exactArgumentOwnersComplete) {
          identity.clear();
        } else if (hasExactArgumentOwner) {
          const std::string owners = exactArgumentOwners.str();
          identity += "#argowners:" +
                      hashSha256(callbacks,
                                 {"record-template-argument-owners-v1",
                                  owners});
        }
      } else {
        argumentHash.AddQualType(
            cxxRecord->getASTContext().getCanonicalTagType(cxxRecord));
      }
      if (!identity.empty()) {
        std::ostringstream suffix;
        const clang::CXXRecordDecl *odrOwner =
            stableSpecializationODROwner(cxxRecord, concreteSpecialization);
        if (odrOwner && odrOwner->isCompleteDefinition()) {
          suffix << "#odr:" << std::hex << std::nouppercase
                 << std::setfill('0') << std::setw(8)
                 << odrOwner->getODRHash();
        }
        suffix << "#args:" << std::hex << std::nouppercase << std::setfill('0')
               << std::setw(8) << argumentHash.CalculateHash();
        identity += suffix.str();
      }
    }
    if (!identity.empty() && !record->getIdentifier()) {
      auto sourceDiscriminator =
          anonymousRecordSourceDiscriminator(record, callbacks);
      if (!sourceDiscriminator) {
        identity.clear();
      } else {
        identity += "#anonymous-source:" + *sourceDiscriminator;
      }
    }
    if (!identity.empty() && !record->getIdentifier()) {
      // A location discriminator cannot separate sibling closures spelled by
      // one macro argument that is evaluated twice, and Clang's lambda USR can
      // erase the distinguishing template argument of the enclosing
      // specialization. A function-local anonymous record therefore also binds
      // the mangled name of its enclosing function plus its lexical ordinal
      // among that function's local unnamed tags. The ordinal walk descends
      // into rewritten default-argument initializers because those materialize
      // fresh per-callsite closures whose mangled $_N ids are request-order
      // state of one mangler instance and therefore not identity evidence.
      const auto *localCxxRecord = clang::dyn_cast<clang::CXXRecordDecl>(record);
      const clang::FunctionDecl *owningFunction =
          enclosingFunctionForRecord(record);
      if (localCxxRecord && owningFunction && !owningFunction->isTemplated()) {
        const std::optional<unsigned> ordinal =
            functionLocalUnnamedTagLexicalOrdinal(owningFunction, record);
        const std::string anchor =
            mangledFunctionAnchor(owningFunction, callbacks, state);
        if (!ordinal.has_value() || anchor.empty()) {
          if (std::getenv("AENEAS_FNLOCAL_TRACE")) {
            llvm::errs() << "AENEAS_FNLOCAL cleared record="
                         << record->getQualifiedNameAsString() << " owner="
                         << owningFunction->getQualifiedNameAsString()
                         << " owner_has_def="
                         << (owningFunction->getDefinition() != nullptr)
                         << " ordinal=" << (ordinal ? int(*ordinal) : -1)
                         << " anchor_empty=" << anchor.empty() << " loc="
                         << record->getLocation().printToString(
                                record->getASTContext().getSourceManager())
                         << "\n";
          }
          identity.clear();
        } else {
          const std::string ordinalStr = std::to_string(*ordinal);
          identity += "#fnlocal:" +
                      hashSha256(callbacks, {"record-function-local-owner-v2",
                                             anchor, ":", ordinalStr});
        }
      }
      if (!owningFunction &&
          record->getLexicalDeclContext()->isFileContext()) {
        // Namespace-scope initializer closures have no stored variable owner.
        // Recover it by the same lexical walk used for function-local tags.
        const auto owner =
            namespaceInitializerOwnerDiscriminator(record, callbacks);
        if (!owner)
          identity.clear();
        else if (!owner->empty())
          identity += "#nsinit:" + *owner;
      }
    }
    if (!identity.empty() && record->getIdentifier()) {
      if (const clang::FunctionDecl *owningFunction =
              enclosingFunctionForRecord(record)) {
        const std::string anchor =
            mangledFunctionAnchor(owningFunction, callbacks, state);
        if (anchor.empty()) {
          identity.clear();
        } else {
          identity += "#fnowner:" +
                      hashSha256(callbacks,
                                 {"record-exact-function-owner-v1", anchor});
        }
      }
    }
    if (!identity.empty()) {
      const clang::DeclContext *context = record->getDeclContext();
      const auto *parent =
          context ? clang::dyn_cast<clang::CXXRecordDecl>(
                        clang::Decl::castFromDeclContext(context))
                  : nullptr;
      if (parent) {
        if (const clang::CXXRecordDecl *parentDefinition =
                parent->getDefinition())
          parent = parentDefinition;
        const bool specializationParent =
            parent->isCompleteDefinition() &&
            (clang::isa<clang::ClassTemplateSpecializationDecl>(parent) ||
             parent->getDescribedClassTemplate() != nullptr);
        if (specializationParent) {
          auto parentIdentity =
              computeCanonicalRecordIdentityImpl(parent, callbacks, state);
          if (!parentIdentity || parentIdentity->empty()) {
            identity.clear();
          } else {
            identity += "#owner:" +
                        hashSha256(callbacks,
                                   {"record-specialization-owner-v1",
                                    *parentIdentity});
          }
        }
      }
    }
    if (!identity.empty() && record->getIdentifier() &&
        recordNeedsLayoutSourceDiscriminator(record)) {
      const std::optional<std::string> source =
          callbacks.layoutSourcePayload
              ? callbacks.layoutSourcePayload(record)
              : std::nullopt;
      if (!source)
        return finish(std::nullopt);
      identity += "#decl." + hex64(fnv1a64(*source));
    }
    if (!identity.empty())
      return finish(std::move(identity));
  }

  // Local records without a direct Clang USR need an identity that survives
  // ABI lambda discriminator changes. A nonmacro definition uses v1 source
  // provenance; a macro definition uses v2's expansion-and-spelling pair so
  // repeated macro expansions cannot collide. Both variants require the exact
  // enclosing function-template pattern USR and otherwise fail closed to RTTI.
  if (auto sourceIdentity = localRecordSourceIdentity(record, callbacks))
    return finish(std::move(sourceIdentity));
  if (auto macroSourceIdentity =
          localMacroRecordSourceIdentity(record, callbacks))
    return finish(std::move(macroSourceIdentity));
  const auto *cxxRecord = clang::dyn_cast<clang::CXXRecordDecl>(record);
  if (!cxxRecord || !callbacks.mangleContext)
    return finish(std::nullopt);

  std::string rttiName;
  llvm::raw_string_ostream rttiNameStream(rttiName);
  const clang::QualType canonicalType =
      cxxRecord->getASTContext().getCanonicalTagType(cxxRecord);
  callbacks.mangleContext->mangleCXXRTTIName(canonicalType, rttiNameStream);
  rttiNameStream.flush();
  if (rttiName.empty())
    return finish(std::nullopt);
  return finish("cxx-rtti-name:" + rttiName);
}

} // namespace

std::string defaultSha256Hex(llvm::ArrayRef<llvm::StringRef> parts) {
  llvm::SHA256 hasher;
  for (llvm::StringRef part : parts)
    hasher.update(part);
  const auto digest = hasher.final();
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(digest.size() * 2);
  for (uint8_t byte : digest) {
    out.push_back(kHex[byte >> 4]);
    out.push_back(kHex[byte & 0x0f]);
  }
  return out;
}

std::string defaultGenerateUSR(const clang::NamedDecl *decl) {
  if (!decl)
    return {};
  llvm::SmallString<256> usr;
  if (clang::index::generateUSRForDecl(decl, usr))
    return {};
  return usr.str().str();
}

bool recordNeedsLayoutSourceDiscriminator(const clang::RecordDecl *record) {
  return record && (record->getIdentifier() == nullptr ||
                    record->getParentFunctionOrMethod() != nullptr ||
                    !record->isExternallyVisible());
}

bool typeEmbedsUnnamedTypeCounter(clang::QualType type, unsigned depth) {
  if (type.isNull() || depth > 8)
    return false;
  const clang::Type *canonical = type.getCanonicalType().getTypePtrOrNull();
  if (!canonical)
    return false;
  if (const auto *tag = canonical->getAsTagDecl()) {
    if (!tag->getIdentifier() && !tag->getTypedefNameForAnonDecl()) {
      // A closure with a nonzero lambda mangling number mangles as
      // Ul...E<n>_ from a source-stable per-context counter. Only unnamed
      // types without such a number fall back to the mangler-instance
      // $_N/UtN_ ids.
      const auto *closure = clang::dyn_cast<clang::CXXRecordDecl>(tag);
      if (!closure || !closure->isLambda() ||
          closure->getLambdaManglingNumber() == 0)
        return true;
      // A numbered closure still spells its lexical owner chain in the mangled
      // name (Z<owner>E...Ul...E<n>_). Any enclosing closure without a
      // mangling number, or an enclosing unnamed non-closure record,
      // reintroduces the mangler-instance $_N/UtN_ id into that owner
      // spelling, so the whole name remains request-order state.
      for (const clang::DeclContext *ctx = closure->getDeclContext(); ctx;
           ctx = ctx->getParent()) {
        const auto *owner = clang::dyn_cast<clang::CXXRecordDecl>(ctx);
        if (!owner)
          continue;
        if (owner->isLambda()) {
          if (owner->getLambdaManglingNumber() == 0)
            return true;
          continue;
        }
        if (!owner->getIdentifier() && !owner->getTypedefNameForAnonDecl())
          return true;
      }
    }
    // A named specialization still spells every template argument, so a
    // closure or unnamed enum anywhere in the argument tree reaches the
    // mangled name (tuple<..., $_0> and friends).
    if (const auto *specialization =
            clang::dyn_cast<clang::ClassTemplateSpecializationDecl>(tag)) {
      auto argumentEmbeds = [&](const clang::TemplateArgument &argument,
                                auto &self) -> bool {
        switch (argument.getKind()) {
        case clang::TemplateArgument::Type:
          return typeEmbedsUnnamedTypeCounter(argument.getAsType(), depth + 1);
        case clang::TemplateArgument::Integral:
          return typeEmbedsUnnamedTypeCounter(argument.getIntegralType(),
                                              depth + 1);
        case clang::TemplateArgument::Pack:
          for (const clang::TemplateArgument &element :
               argument.pack_elements())
            if (self(element, self))
              return true;
          return false;
        default:
          return false;
        }
      };
      for (const clang::TemplateArgument &argument :
           specialization->getTemplateArgs().asArray())
        if (argumentEmbeds(argument, argumentEmbeds))
          return true;
    }
    return false;
  }
  if (const auto *pointer = canonical->getAs<clang::PointerType>())
    return typeEmbedsUnnamedTypeCounter(pointer->getPointeeType(), depth + 1);
  if (const auto *reference = canonical->getAs<clang::ReferenceType>())
    return typeEmbedsUnnamedTypeCounter(reference->getPointeeType(), depth + 1);
  if (const auto *array = canonical->getAsArrayTypeUnsafe())
    return typeEmbedsUnnamedTypeCounter(array->getElementType(), depth + 1);
  if (const auto *memberPointer =
          canonical->getAs<clang::MemberPointerType>()) {
    if (const clang::CXXRecordDecl *owner =
            memberPointer->getMostRecentCXXRecordDecl()) {
      const clang::QualType ownerType =
          owner->getASTContext().getCanonicalTagType(owner);
      if (typeEmbedsUnnamedTypeCounter(ownerType, depth + 1))
        return true;
    }
    return typeEmbedsUnnamedTypeCounter(memberPointer->getPointeeType(),
                                        depth + 1);
  }
  if (const auto *function = canonical->getAs<clang::FunctionProtoType>()) {
    if (typeEmbedsUnnamedTypeCounter(function->getReturnType(), depth + 1))
      return true;
    for (clang::QualType parameter : function->param_types())
      if (typeEmbedsUnnamedTypeCounter(parameter, depth + 1))
        return true;
    return false;
  }
  if (const auto *function = canonical->getAs<clang::FunctionNoProtoType>())
    return typeEmbedsUnnamedTypeCounter(function->getReturnType(), depth + 1);
  return false;
}

bool functionManglingEmbedsUnnamedTypeCounter(
    const clang::FunctionDecl *function) {
  if (!function)
    return false;
  if (const clang::TemplateArgumentList *arguments =
          function->getTemplateSpecializationArgs()) {
    for (const clang::TemplateArgument &argument : arguments->asArray()) {
      if (argument.getKind() == clang::TemplateArgument::Type &&
          typeEmbedsUnnamedTypeCounter(argument.getAsType()))
        return true;
      if (argument.getKind() == clang::TemplateArgument::Integral &&
          typeEmbedsUnnamedTypeCounter(argument.getIntegralType()))
        return true;
    }
  }
  for (const clang::ParmVarDecl *parameter : function->parameters())
    if (parameter && typeEmbedsUnnamedTypeCounter(parameter->getType()))
      return true;
  if (const auto *method = clang::dyn_cast<clang::CXXMethodDecl>(function))
    if (const clang::CXXRecordDecl *parent = method->getParent())
      if (typeEmbedsUnnamedTypeCounter(
              method->getASTContext().getCanonicalTagType(parent)))
        return true;
  return false;
}

std::optional<unsigned>
functionLocalUnnamedTagLexicalOrdinal(const clang::FunctionDecl *function,
                                      const clang::RecordDecl *record) {
  if (!function || !record)
    return std::nullopt;
  const clang::FunctionDecl *definition = function->getDefinition();
  if (!definition)
    definition = function;

  UnnamedTagCollector collector;
  for (const clang::ParmVarDecl *param : definition->parameters())
    if (param->hasDefaultArg() && !param->hasUnparsedDefaultArg() &&
        !param->hasUninstantiatedDefaultArg())
      collector.TraverseStmt(const_cast<clang::Expr *>(param->getDefaultArg()));
  if (const auto *ctor = clang::dyn_cast<clang::CXXConstructorDecl>(definition))
    for (const clang::CXXCtorInitializer *init : ctor->inits())
      if (init->getInit())
        collector.TraverseStmt(const_cast<clang::Expr *>(init->getInit()));
  if (clang::Stmt *body = definition->getBody())
    collector.TraverseStmt(body);

  return collector.ordinal(record);
}

std::optional<std::string>
computeCanonicalRecordIdentity(const clang::RecordDecl *decl,
                               const RecordIdentityCallbacks &callbacks,
                               RecordIdentityState *state) {
  if (state)
    return computeCanonicalRecordIdentityImpl(decl, callbacks, *state);
  RecordIdentityState localState;
  return computeCanonicalRecordIdentityImpl(decl, callbacks, localState);
}

std::optional<std::string>
formatFieldDeclIdentity(llvm::StringRef ownerIdentity,
                        const clang::FieldDecl *decl,
                        llvm::StringRef memberUSR) {
  if (!decl || ownerIdentity.empty())
    return std::nullopt;
  if (memberUSR.empty()) {
    return "clang-field-ordinal:" + std::to_string(ownerIdentity.size()) + ":" +
           ownerIdentity.str() + ":" + std::to_string(decl->getFieldIndex());
  }
  return "clang-field:" + std::to_string(ownerIdentity.size()) + ":" +
         ownerIdentity.str() + ":" + memberUSR.str();
}

} // namespace cir::aeneas
