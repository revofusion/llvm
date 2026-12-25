//===--- CIRGenModule.h - Per-Module state for CIR gen ----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This is the internal per-translation-unit state used for CIR translation.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_CIR_CODEGEN_CIRGENMODULE_H
#define LLVM_CLANG_LIB_CIR_CODEGEN_CIRGENMODULE_H

#include "CIRGenBuilder.h"
#include "CIRGenCUDARuntime.h"
#include "CIRGenCall.h"
#include "CIRGenOpenMPRuntime.h"
#include "CIRGenTypeCache.h"
#include "CIRGenTypes.h"
#include "CIRGenVTables.h"
#include "CIRGenValue.h"

#include "clang/AST/CharUnits.h"
#include "clang/CIR/Dialect/IR/CIRDataLayout.h"
#include "clang/CIR/Dialect/IR/CIRDialect.h"

#include "TargetInfo.h"
#include "mlir/Dialect/Ptr/IR/MemorySpaceInterfaces.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Mangle.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Basic/TargetInfo.h"
#include "clang/CIR/Dialect/IR/CIROpsEnums.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Triple.h"

namespace clang {
class ASTContext;
class Sema;
class CodeGenOptions;
class Decl;
class GlobalDecl;
class ObjCCategoryDecl;
class ObjCInterfaceDecl;
class ObjCProtocolDecl;
class LangOptions;
class TargetInfo;
class VarDecl;

namespace CIRGen {

class CIRGenFunction;
class CIRGenCXXABI;

enum ForDefinition_t : bool { NotForDefinition = false, ForDefinition = true };

/// Exact lowering decisions retained until deferred declarations have their
/// final identities. Slots are storage, not source declaration order.
struct CIRRecordStorageLayout {
  struct Slot {
    mlir::Type type;
    uint64_t offsetBytes;
    uint64_t sizeBytes;
    llvm::StringRef kind;
  };
  struct Member {
    const FieldDecl *field = nullptr;
    const CXXRecordDecl *base = nullptr;
    llvm::StringRef kind;
    std::optional<unsigned> storageIndex;
    uint64_t offsetBits = 0;
    uint64_t sizeBits = 0;
    bool bitfieldSigned = false;
    uint64_t storageBitOffset = 0;
    uint64_t storageSizeBits = 0;
    uint64_t storageBitSize = 0;
  };
  struct Padding {
    uint64_t offsetBytes;
    uint64_t sizeBytes;
  };
  const RecordDecl *decl = nullptr;
  cir::RecordType type;
  bool baseRepresentation = false;
  bool zeroInitializable = false;
  uint64_t sizeBytes = 0;
  uint64_t alignmentBytes = 0;
  mlir::Type unionStorageType;
  llvm::SmallVector<Slot> slots;
  llvm::SmallVector<Member> members;
  llvm::SmallVector<Padding> padding;
};

/// This class organizes the cross-function state that is used while generating
/// CIR code.
class CIRGenModule : public CIRGenTypeCache {
  CIRGenModule(CIRGenModule &) = delete;
  CIRGenModule &operator=(CIRGenModule &) = delete;

public:
  CIRGenModule(mlir::MLIRContext &mlirContext, clang::ASTContext &astContext,
               const clang::CodeGenOptions &cgo,
               clang::DiagnosticsEngine &diags);

  ~CIRGenModule();

  clang::Sema *sema = nullptr;

private:
  mutable std::unique_ptr<TargetCIRGenInfo> theTargetCIRGenInfo;

  CIRGenBuilderTy builder;

  /// Hold Clang AST information.
  clang::ASTContext &astContext;

  const clang::LangOptions &langOpts;

  const clang::CodeGenOptions &codeGenOpts;

  /// A "module" matches a c/cpp source file: containing a list of functions.
  mlir::ModuleOp theModule;
  /// Immutable DLTI layout and its type-query caches. Initialized after the
  /// module receives its target data-layout specification.
  mutable std::optional<cir::CIRDataLayout> dataLayout;

  clang::DiagnosticsEngine &diags;

  const clang::TargetInfo &target;
  mutable std::unique_ptr<llvm::raw_fd_ostream> diagnosticCensus;
  const clang::Decl *currentDiagnosticDecl = nullptr;

  void recordNYI(SourceRange, std::optional<mlir::Location>,
                 llvm::StringRef shape, llvm::StringRef message) const;

  template <typename T>
  std::string formatNYIShape(llvm::StringRef feature, const T &name) const {
    std::string shape;
    llvm::raw_string_ostream stream(shape);
    stream << feature << ": " << name;
    stream.flush();
    return shape;
  }

  template <typename T>
  std::string formatNYIMessage(llvm::StringRef feature, const T &name) const {
    return "ClangIR code gen Not Yet Implemented: " +
           formatNYIShape(feature, name);
  }

  std::unique_ptr<CIRGenCXXABI> abi;

  CIRGenTypes genTypes;

  /// Holds information about C++ vtables.
  CIRGenVTables vtables;

  /// Holds the CUDA runtime
  std::unique_ptr<CIRGenCUDARuntime> cudaRuntime;

  /// Holds the OpenMP runtime
  std::unique_ptr<CIRGenOpenMPRuntime> openMPRuntime;

  /// Per-function codegen information. Updated everytime emitCIR is called
  /// for FunctionDecls's.
  CIRGenFunction *curCGF = nullptr;

  llvm::SmallVector<mlir::Attribute> globalScopeAsm;

  bool selectedDeclRootMode = false;
  bool emittingSelectedDeclDependency = false;
  llvm::StringSet<> selectedDeclRoots;
  llvm::StringSet<> selectedDeclRootUSRs;
  llvm::StringMap<std::string> selectedDeclRootUSRBySymbol;
  /// Exact Clang instantiation-pattern USR for a concrete variable root whose
  /// specialization may not be materialized by the producer parse.
  llvm::StringMap<std::string> selectedDeclRootPatternUSRBySymbol;
  /// Exact expansion spans captured by the authority-producing AST pass,
  /// mapped to every exact variable ABI symbol selected at that span. Concrete
  /// variable-template specializations share the pattern's source range.
  /// Keeping the full set preserves each producer identity while still
  /// allowing a unique span to bridge stateful preprocessing differences.
  llvm::StringMap<llvm::StringSet<>> selectedDeclRootSymbolsBySourceSpan;
  bool selectedSourceRootCandidatesPrepared = false;
  llvm::StringMap<unsigned> selectedSourceRootVariableCandidatesBySpan;
  struct SelectedLambdaRoot {
    std::string declarationUSR;
    std::string contextUSR;
    unsigned index = 0;
  };
  llvm::StringMap<SelectedLambdaRoot> selectedDeclLambdaRoots;
  llvm::StringSet<> selectedDeclParseSymbols;
  llvm::StringSet<> selectedDeclParseUSRs;
  llvm::StringSet<> selectedDeclSkippedBodySymbols;
  llvm::StringMap<llvm::StringSet<>>
      emittedSelectedDeclRootDefinitionsBySelector;
  llvm::DenseSet<clang::GlobalDecl> selectedDeclDependencies;
  llvm::DenseSet<clang::GlobalDecl> emittedSelectedDeclDependencies;
  llvm::DenseSet<clang::GlobalDecl> attemptedSelectedDeclDependencies;
  llvm::SmallVector<clang::GlobalDecl, 16> selectedDeclDependencyWorklist;
  llvm::DenseSet<const clang::CXXConstructorDecl *> selectedConstructorFamilies;
  llvm::DenseSet<const clang::CXXDestructorDecl *> selectedDestructorFamilies;
  llvm::StringSet<> emittedFunctionBodySymbols;
  size_t selectedDeclDependencyCursor = 0;

  bool isSelectedDeclDependency(clang::GlobalDecl gd) const {
    return selectedDeclDependencies.contains(gd.getCanonicalDecl());
  }

  bool isSelectedDeclBodySkipped(clang::GlobalDecl gd);
  bool hasEmitCapableSelectedDeclDefinition(clang::GlobalDecl gd) const;
  void addSelectedDeclDependency(clang::GlobalDecl gd);
  clang::GlobalDecl getEmitCapableSelectedDecl(clang::GlobalDecl gd) const;
  bool isSelectedStaticDataMemberDeclaration(const clang::VarDecl *variable);
  bool isSelectedVariableTemplatePattern(const clang::VarDecl *variable) const;

  llvm::SmallVector<clang::GlobalDecl, 16>
  takeSelectedDeclDependencyFrontier() {
    llvm::SmallVector<clang::GlobalDecl, 16> frontier;
    frontier.append(selectedDeclDependencyWorklist.begin() +
                        selectedDeclDependencyCursor,
                    selectedDeclDependencyWorklist.end());
    selectedDeclDependencyCursor = selectedDeclDependencyWorklist.size();
    return frontier;
  }

  void emitSelectedDependencies(llvm::ArrayRef<clang::GlobalDecl> dependencies);

  void loadSelectedDeclRoots();
  bool isSelectedDeclRoot(clang::GlobalDecl gd);
  llvm::StringRef selectedLambdaRootSelector(clang::GlobalDecl gd) const;
  llvm::StringRef selectedSourceRootSymbol(clang::GlobalDecl gd);
  void prepareSelectedSourceRootCandidates(const clang::DeclContext *context);
  void noteSelectedDeclRootDefinition(clang::GlobalDecl gd,
                                      mlir::Operation *definition = nullptr);
  void diagnoseUnemittedSelectedDeclRoots();
  void diagnoseUnemittedSelectedDeclDependencies();
  void emitObjCProtocolDecl(const clang::ObjCProtocolDecl *protocol);
  void emitObjCInterfaceDecl(const clang::ObjCInterfaceDecl *interface);
  void emitObjCCategoryDecl(const clang::ObjCCategoryDecl *category);
  void addObjCCategory(mlir::DictionaryAttr attr) {
    objcCategoryEntries.push_back(attr);
  }
  void addObjCInterface(mlir::DictionaryAttr attr) {
    objcInterfaceEntries.push_back(attr);
  }
  void addObjCProtocol(mlir::DictionaryAttr attr) {
    objcProtocolEntries.push_back(attr);
  }

  /// Immutable path-and-content-digest prefixes for declaration source
  /// anchors. One source file can own thousands of local/template records;
  /// hashing its complete buffer for every record is quadratic in file size.
  llvm::DenseMap<clang::FileID, std::string>
      layoutSourceFileAnchorPrefixes;
  /// Accumulated record layout entries, materialized in release().
  llvm::SmallVector<mlir::NamedAttribute> recordLayoutEntries;
  /// Exact Clang RecordDecl identities keyed by module-unique CIR record name.
  llvm::SmallVector<mlir::NamedAttribute> recordDeclIdentityEntries;
  llvm::SmallVector<CIRRecordStorageLayout, 0> recordStorageLayouts;
  void emitRecordStorageLayouts();
  /// Records whose AST definition has no projected fields, bases, or vptr.
  llvm::SmallVector<mlir::NamedAttribute> emptyRecordSchemaEntries;
  /// Typed Objective-C protocol definition facts, materialized in release().
  llvm::SmallVector<mlir::Attribute> objcProtocolEntries;
  /// Typed Objective-C interface definition facts, materialized in release().
  llvm::SmallVector<mlir::Attribute> objcInterfaceEntries;
  /// Typed Objective-C category declaration facts, materialized in release().
  llvm::SmallVector<mlir::Attribute> objcCategoryEntries;
  /// Exact producer declarations keyed by the CIR schema TypeAttr carried on
  /// early operation metadata. Their identities are refreshed after deferred
  /// template instantiation completes.
  llvm::DenseMap<mlir::Type, const clang::RecordDecl *>
      exactRecordDeclByCIRType;
  /// Exact FieldDecl owners for member operations. Template instantiation can
  /// finalize a record identity after the operation is emitted, so refresh the
  /// field and declaring-record identities together during release().
  llvm::DenseMap<mlir::Operation *, const clang::FieldDecl *>
      exactFieldDeclByOperation;
  /// Exact derived/base RecordDecls behind ast_derived_record_usr and
  /// ast_base_record_usr. These are minted when the class-address operation
  /// is created, before deferred instantiation can finalize either identity.
  llvm::DenseMap<mlir::Operation *,
                 std::pair<const clang::RecordDecl *, const clang::RecordDecl *>>
      classAddrIdentityDeclsByOperation;
  /// Exact instantiation decls behind ast_decl_specialization_identity.
  /// A pattern USR spelled at emission can come from an earlier
  /// redeclaration; release() re-derives it from the final AST.
  llvm::DenseMap<mlir::Operation *, const clang::FunctionDecl *>
      specializationIdentityDeclByOperation;
  void refreshExactRecordOperationIdentities();


  /// -------
  /// Annotations
  /// -------

  /// We store each annotation as an attribute of GlobalOp and FuncOp rather
  /// than collecting them into a single module-level list.  The deferred map
  /// lets us attach annotations at the end of codegen so the most up-to-date
  /// ValueDecl (which carries all inherited annotations) is used.

  /// Used for uniquing of annotation arguments.
  llvm::DenseMap<unsigned, mlir::ArrayAttr> annotationArgs;

  /// Store deferred function annotations so they can be emitted at the end
  /// with the most up to date ValueDecl that will have all the inherited
  /// annotations.
  llvm::DenseMap<llvm::StringRef, const clang::ValueDecl *> deferredAnnotations;

  /// A queue of (optional) vtables to consider emitting.
  std::vector<const CXXRecordDecl *> deferredVTables;

  /// A queue of (optional) vtables that may be emitted opportunistically.
  std::vector<const CXXRecordDecl *> opportunisticVTables;

  void createCUDARuntime();
  void createOpenMPRuntime();

  /// A helper for constructAttributeList that handles return attributes.
  void constructFunctionReturnAttributes(const CIRGenFunctionInfo &info,
                                         const Decl *targetDecl, bool isThunk,
                                         mlir::NamedAttrList &retAttrs);
  /// A helper for constructAttributeList that handles argument attributes.
  void constructFunctionArgumentAttributes(
      const CIRGenFunctionInfo &info, const clang::Decl *targetDecl,
      bool isThunk, bool attrOnCallSite,
      llvm::MutableArrayRef<mlir::NamedAttrList> argAttrs);
  /// A helper function for constructAttributeList that determines whether a
  /// return value might have been discarded.
  bool mayDropFunctionReturn(const ASTContext &context, QualType retTy);
  /// A helper function for constructAttributeList that determines whether
  /// `noundef` on a return is possible.
  bool hasStrictReturn(QualType retTy, const Decl *targetDecl);

  struct ExactRecordEndpoint {
    cir::RecordType schema;
    mlir::StringAttr identity;
    const RecordDecl *record;
  };
  std::optional<ExactRecordEndpoint> getExactRecordEndpoint(QualType type);
  mlir::ArrayAttr buildCastEndpointSourceType(QualType type);
  mlir::StringAttr getSourceTypeSpelling(QualType type);
  mlir::StringAttr getRecordUSRAttr(const RecordDecl *record);
  llvm::DenseMap<QualType, mlir::ArrayAttr> castEndpointSourceTypeCache;
  llvm::DenseMap<QualType, mlir::StringAttr> sourceTypeSpellingCache;
  llvm::DenseMap<const RecordDecl *, mlir::StringAttr> recordUSRCache;
  /// Dedicated mangler for exact record identities. Identity computation must
  /// never mint anonymous ids on the ABI mangler: that would renumber $_N
  /// symbols behind the emitter's back in request order. Its anonymous ids are
  /// always deterministic (AST order), independent of selected-root mode, so
  /// the exporter's deterministic mangler recomputes every $_N it spells.
  std::unique_ptr<clang::MangleContext> identityMangleContext;

  llvm::DenseMap<const Expr *, mlir::Operation *>
      materializedGlobalTemporaryMap;

public:
  mlir::ModuleOp getModule() const { return theModule; }
  CIRGenBuilderTy &getBuilder() { return builder; }
  mlir::StringAttr exactRecordUSRAttr(const RecordDecl *record) {
    return getRecordUSRAttr(record);
  }
  /// Bind a CIR record type to its exact RecordDecl. An identity minted while
  /// the specialization was still incomplete is undecorated; release() can
  /// only re-derive it when this name-to-decl binding exists.
  /// Record the exact derived/base decls behind a class-address operation's
  /// identity attributes so release() can reconcile them.
  void rememberClassAddrIdentityDecls(mlir::Operation *op,
                                      const clang::RecordDecl *derived,
                                      const clang::RecordDecl *base) {
    if (op && derived && base)
      classAddrIdentityDeclsByOperation[op] = {derived, base};
  }
  void rememberExactRecordDeclForCIRType(mlir::Type type,
                                         const clang::RecordDecl *record) {
    if (type && record)
      exactRecordDeclByCIRType[type] = record;
  }
  clang::MangleContext &getIdentityMangleContext() {
    if (!identityMangleContext) {
      identityMangleContext.reset(astContext.createMangleContext());
      identityMangleContext->enableDeterministicAnonymousStructIds();
    }
    return *identityMangleContext;
  }
  void prepareSelectedSourceRoots(const clang::DeclContext *context) {
    prepareSelectedSourceRootCandidates(context);
  }
  bool shouldEmitSelectedDeclRoot(clang::GlobalDecl gd) {
    return !selectedDeclRootMode || isSelectedDeclRoot(gd);
  }
  bool shouldParseSelectedDeclBody(const clang::FunctionDecl *fd);
  bool shouldEmitSelectedMethod(const clang::FunctionDecl *fd);
  void emitSelectedMethods(
      const clang::DeclContext *context,
      llvm::function_ref<void(llvm::MutableArrayRef<clang::GlobalDecl>)>
          prepareForEmission);
  void emitSelectedDeclDependencyClosure(
      llvm::function_ref<void(llvm::MutableArrayRef<clang::GlobalDecl>)>
          prepareForEmission);
  void emitSelectedVariables(const clang::DeclContext *context);
  /// Record that the ABI producer is emitting a complete selected constructor
  /// family, before it schedules either ABI variant.
  void noteSelectedConstructorFamily(const clang::CXXConstructorDecl *ctor) {
    if (selectedDeclRootMode && ctor)
      selectedConstructorFamilies.insert(ctor->getCanonicalDecl());
  }
  /// Record that the ABI producer is emitting a complete selected destructor
  /// family, before it schedules any individual ABI variants.
  void noteSelectedDestructorFamily(const clang::CXXDestructorDecl *dtor) {
    if (selectedDeclRootMode && dtor)
      selectedDestructorFamilies.insert(dtor->getCanonicalDecl());
  }
  /// Queue a record layout entry for materialization in release().
  void addRecordLayout(mlir::StringAttr name, cir::RecordLayoutAttr attr) {
    recordLayoutEntries.push_back(mlir::NamedAttribute(name, attr));
  }
  void addRecordStorageLayout(CIRRecordStorageLayout layout) {
    recordStorageLayouts.push_back(std::move(layout));
  }
  void addRecordDeclIdentity(mlir::StringAttr name, mlir::StringAttr identity) {
    // A record can first be materialized while an implicit specialization is
    // incomplete and acquire its final exact identity later in CIRGen. Keep
    // the module binding synchronized instead of retaining the first,
    // potentially pre-instantiation identity for the CIR record name.
    for (mlir::NamedAttribute &entry : recordDeclIdentityEntries) {
      if (entry.getName() != name)
        continue;
      entry = mlir::NamedAttribute(name, identity);
      return;
    }
    recordDeclIdentityEntries.push_back(mlir::NamedAttribute(name, identity));
  }
  void addEmptyRecordSchema(mlir::StringAttr name) {
    emptyRecordSchemaEntries.push_back(
        mlir::NamedAttribute(name, mlir::UnitAttr::get(&getMLIRContext())));
  }
  std::optional<llvm::StringRef>
  layoutSourceFileAnchorPrefix(clang::FileID file) const {
    auto found = layoutSourceFileAnchorPrefixes.find(file);
    if (found == layoutSourceFileAnchorPrefixes.end())
      return std::nullopt;
    return llvm::StringRef(found->second);
  }
  llvm::StringRef rememberLayoutSourceFileAnchorPrefix(
      clang::FileID file, std::string prefix) {
    auto [found, inserted] =
        layoutSourceFileAnchorPrefixes.try_emplace(file, std::move(prefix));
    return llvm::StringRef(found->second);
  }
  clang::ASTContext &getASTContext() const { return astContext; }
  const clang::TargetInfo &getTarget() const { return target; }
  const clang::CodeGenOptions &getCodeGenOpts() const { return codeGenOpts; }
  /// Aeneas producer metadata is an opt-in extension of textual CIR, so
  /// ordinary Clang CIR invocations remain byte-for-byte compatible.
  bool shouldEmitAeneasMetadata() const {
    return codeGenOpts.EmitAeneasCIRMetadata;
  }
  clang::DiagnosticsEngine &getDiags() const { return diags; }
  CIRGenTypes &getTypes() { return genTypes; }
  const clang::LangOptions &getLangOpts() const { return langOpts; }

  CIRGenCXXABI &getCXXABI() const { return *abi; }
  mlir::MLIRContext &getMLIRContext() { return *builder.getContext(); }

  void initializeDataLayout() {
    assert(!dataLayout && "data layout initialized multiple times");
    dataLayout.emplace(theModule);
  }

  const cir::CIRDataLayout &getDataLayout() const {
    assert(dataLayout && "data layout queried before initialization");
    return *dataLayout;
  }

  /// -------
  /// Handling globals
  /// -------

  mlir::Operation *lastGlobalOp = nullptr;

  /// Keep a map between lambda fields and names, this needs to be per module
  /// since lambdas might get generated later as part of defered work, and since
  /// the pointers are supposed to be uniqued, should be fine. Revisit this if
  /// it ends up taking too much memory.
  llvm::DenseMap<const clang::FieldDecl *, llvm::StringRef> lambdaFieldToName;
  /// Map BlockAddrInfoAttr (function name, label name) to the corresponding CIR
  /// LabelOp. This provides the main lookup table used to resolve block
  /// addresses into their label operations.
  llvm::DenseMap<cir::BlockAddrInfoAttr, cir::LabelOp> blockAddressInfoToLabel;
  /// Map CIR BlockAddressOps directly to their resolved LabelOps.
  /// Used once a block address has been successfully lowered to a label.
  llvm::MapVector<cir::BlockAddressOp, cir::LabelOp> blockAddressToLabel;
  /// Block addresses emitted as constant attributes rather than SSA ops.
  llvm::DenseSet<cir::BlockAddrInfoAttr> constantBlockAddresses;
  /// Track CIR BlockAddressOps that cannot be resolved immediately
  /// because their LabelOp has not yet been emitted. These entries
  /// are solved later once the corresponding label is available.
  llvm::DenseSet<cir::BlockAddressOp> unresolvedBlockAddressToLabel;
  cir::LabelOp lookupBlockAddressInfo(cir::BlockAddrInfoAttr blockInfo);
  void mapBlockAddress(cir::BlockAddrInfoAttr blockInfo, cir::LabelOp label);
  void mapConstantBlockAddress(cir::BlockAddrInfoAttr blockInfo);
  void mapUnresolvedBlockAddress(cir::BlockAddressOp op);
  void mapResolvedBlockAddress(cir::BlockAddressOp op, cir::LabelOp);
  void updateResolvedBlockAddress(cir::BlockAddressOp op,
                                  cir::LabelOp newLabel);

  /// Add a global value to the llvmUsed list.
  void addUsedGlobal(cir::CIRGlobalValueInterface gv);

  /// Add a global value to the llvmCompilerUsed list.
  void addCompilerUsedGlobal(cir::CIRGlobalValueInterface gv);

  /// Add a global to a list to be added to the llvm.compiler.used metadata.
  void addUsedOrCompilerUsedGlobal(cir::CIRGlobalValueInterface gv);

  /// Emit llvm.used and llvm.compiler.used globals.
  void emitLLVMUsed();

  /// Tell the consumer that this variable has been instantiated.
  void handleCXXStaticMemberVarInstantiation(VarDecl *vd);

  llvm::DenseMap<const Decl *, cir::GlobalOp> staticLocalDeclMap;
  llvm::DenseMap<const VarDecl *, cir::GlobalOp> initializerConstants;

  /// Cache for O(1) symbol lookups by name, replacing the O(N) linear scan
  /// in SymbolTable::lookupSymbolIn that getGlobalValue used previously.
  llvm::StringMap<mlir::Operation *> symbolLookupCache;

  /// Exact canonical declarations claiming a parameter-identity ABI endpoint.
  /// Distinct declarations may share an endpoint only via an explicit
  /// builtin-table alias edge, a system-header exact-type asm redirect, or a
  /// system-header ISO C++ const-overloaded library declaration pair.
  struct ParameterIdentityOwner {
    const FunctionDecl *declaration;
    // Zero if any registered actual redeclaration lacks builtin authority.
    unsigned builtinID;
  };
  llvm::StringMap<ParameterIdentityOwner> parameterIdentityOwners;

  mlir::Operation *getGlobalValue(llvm::StringRef ref);

  /// O(1) lookup of a FuncOp by name in the symbol cache.
  /// Returns nullptr if the name is not found or is not a FuncOp.
  cir::FuncOp lookupFuncOp(llvm::StringRef name) {
    auto *op = getGlobalValue(name);
    return op ? mlir::dyn_cast<cir::FuncOp>(op) : cir::FuncOp{};
  }

  void insertGlobalSymbol(mlir::Operation *op) {
    if (auto sym = mlir::dyn_cast<mlir::SymbolOpInterface>(op))
      symbolLookupCache[sym.getName()] = op;
  }
  void eraseGlobalSymbol(mlir::Operation *op) {
    if (auto sym = mlir::dyn_cast<mlir::SymbolOpInterface>(op)) {
      auto it = symbolLookupCache.find(sym.getName());
      if (it != symbolLookupCache.end() && it->second == op)
        symbolLookupCache.erase(it);
    }
  }

  cir::GlobalOp getStaticLocalDeclAddress(const VarDecl *d) {
    return staticLocalDeclMap[d];
  }

  void setStaticLocalDeclAddress(const VarDecl *d, cir::GlobalOp c) {
    staticLocalDeclMap[d] = c;
  }

  cir::GlobalOp getOrCreateStaticVarDecl(const VarDecl &d,
                                         cir::GlobalLinkageKind linkage);

  Address createUnnamedGlobalFrom(const VarDecl &d, mlir::Attribute constAttr,
                                  CharUnits align);

  /// If the specified mangled name is not in the module, create and return an
  /// mlir::GlobalOp value
  cir::GlobalOp getOrCreateCIRGlobal(llvm::StringRef mangledName, mlir::Type ty,
                                     LangAS langAS, const VarDecl *d,
                                     ForDefinition_t isForDefinition);

  cir::GlobalOp getOrCreateCIRGlobal(const VarDecl *d, mlir::Type ty,
                                     ForDefinition_t isForDefinition);

  cir::GlobalOp
  createGlobalOp(mlir::Location loc, llvm::StringRef name, mlir::Type t,
                 bool isConstant = false,
                 mlir::ptr::MemorySpaceAttrInterface addrSpace = {},
                 mlir::Operation *insertPoint = nullptr);

  /// Attach Clang's canonical identity and typed role to VarDecl-origin storage.
  void setGlobalVarDeclIdentity(cir::GlobalOp global, const VarDecl *decl,
                                llvm::StringRef storageKind = "variable");
  void setGlobalVarDeclLifecycle(cir::GlobalOp global, const VarDecl *decl,
                                 llvm::StringRef initializerKind);

  /// Add a global constructor or destructor to the module.
  /// The priority is optional, if not specified, the default priority is used.
  void addGlobalCtor(cir::FuncOp ctor,
                     std::optional<int> priority = std::nullopt);
  void addGlobalDtor(cir::FuncOp dtor,
                     std::optional<int> priority = std::nullopt);

  bool shouldZeroInitPadding() const {
    // In C23 (N3096) $6.7.10:
    // """
    // If any object is initialized with an empty initializer, then it is
    // subject to default initialization:
    //  - if it is an aggregate, every member is initialized (recursively)
    //  according to these rules, and any padding is initialized to zero bits;
    //  - if it is a union, the first named member is initialized (recursively)
    //  according to these rules, and any padding is initialized to zero bits.
    //
    // If the aggregate or union contains elements or members that are
    // aggregates or unions, these rules apply recursively to the subaggregates
    // or contained unions.
    //
    // If there are fewer initializers in a brace-enclosed list than there are
    // elements or members of an aggregate, or fewer characters in a string
    // literal used to initialize an array of known size than there are elements
    // in the array, the remainder of the aggregate is subject to default
    // initialization.
    // """
    //
    // The standard seems ambiguous in the following two areas:
    // 1. For a union type with empty initializer, if the first named member is
    // not the largest member, then the bytes comes after the first named member
    // but before padding are left unspecified. An example is:
    //    union U { int a; long long b;};
    //    union U u = {};  // The first 4 bytes are 0, but 4-8 bytes are left
    //    unspecified.
    //
    // 2. It only mentions padding for empty initializer, but doesn't mention
    // padding for a non empty initialization list. And if the aggregation or
    // union contains elements or members that are aggregates or unions, and
    // some are non empty initializers, while others are empty initializers,
    // the padding initialization is unclear. An example is:
    //    struct S1 { int a; long long b; };
    //    struct S2 { char c; struct S1 s1; };
    //    // The values for paddings between s2.c and s2.s1.a, between s2.s1.a
    //    and s2.s1.b are unclear.
    //    struct S2 s2 = { 'c' };
    //
    // Here we choose to zero initiailize left bytes of a union type because
    // projects like the Linux kernel are relying on this behavior. If we don't
    // explicitly zero initialize them, the undef values can be optimized to
    // return garbage data. We also choose to zero initialize paddings for
    // aggregates and unions, no matter they are initialized by empty
    // initializers or non empty initializers. This can provide a consistent
    // behavior. So projects like the Linux kernel can rely on it.
    return !getLangOpts().CPlusPlus;
  }

  llvm::StringMap<unsigned> cgGlobalNames;
  std::string getUniqueGlobalName(const std::string &baseName);

  /// Return the mlir::Value for the address of the given global variable.
  /// If Ty is non-null and if the global doesn't exist, then it will be created
  /// with the specified type instead of whatever the normal requested type
  /// would be. If IsForDefinition is true, it is guaranteed that an actual
  /// global with type Ty will be returned, not conversion of a variable with
  /// the same mangled name but some other type.
  mlir::Value
  getAddrOfGlobalVar(const VarDecl *d, mlir::Type ty = {},
                     ForDefinition_t isForDefinition = NotForDefinition);

  /// Get or create a thunk function with the given name and type.
  cir::FuncOp getAddrOfThunk(StringRef name, mlir::Type fnTy, GlobalDecl gd);

  /// Return the mlir::GlobalViewAttr for the address of the given global.
  cir::GlobalViewAttr getAddrOfGlobalVarAttr(const VarDecl *d);

  /// Get the GlobalOp of a template parameter object.
  cir::GlobalOp
  getAddrOfTemplateParamObject(const TemplateParamObjectDecl *tpo);
  // Get the GlobalOp of a source_location object.
  cir::GlobalOp
  getAddrOfUnnamedGlobalConstantDecl(const UnnamedGlobalConstantDecl *gcd);

  CharUnits computeNonVirtualBaseClassOffset(
      const CXXRecordDecl *derivedClass,
      llvm::iterator_range<CastExpr::path_const_iterator> path);

  /// Get the CIR attributes and calling convention to use for a particular
  /// function type.
  ///
  /// \param name - The function name.
  /// \param info - The function type information.
  /// \param calleeInfo - The callee information these attributes are being
  /// constructed for. If valid, the attributes applied to this decl may
  /// contribute to the function attributes and calling convention.
  /// \param attrs [out] - On return, the attribute list to use.
  /// \param callingConv [out] - On return, the calling convention to use.
  /// \param sideEffect [out] - On return, the side effect type of the
  /// attributes.
  /// \param attrOnCallSite - Whether or not the attributes are on a call site.
  /// \param isThunk - Whether the function is a thunk.
  void constructAttributeList(
      llvm::StringRef name, const CIRGenFunctionInfo &info,
      CIRGenCalleeInfo calleeInfo, mlir::NamedAttrList &attrs,
      llvm::MutableArrayRef<mlir::NamedAttrList> argAttrs,
      mlir::NamedAttrList &retAttrs, cir::CallingConv &callingConv,
      cir::SideEffect &sideEffect, bool attrOnCallSite, bool isThunk);
  /// Helper function for constructAttributeList/others.  Builds a set of
  /// function attributes to add to a function based on language opts, codegen
  /// opts, and some small properties.
  void addDefaultFunctionAttributes(StringRef name, bool hasOptNoneAttr,
                                    bool attrOnCallSite,
                                    mlir::NamedAttrList &attrs);

  /// Will return a global variable of the given type. If a variable with a
  /// different type already exists then a new variable with the right type
  /// will be created and all uses of the old variable will be replaced with a
  /// bitcast to the new variable.
  cir::GlobalOp createOrReplaceCXXRuntimeVariable(
      mlir::Location loc, llvm::StringRef name, mlir::Type ty,
      cir::GlobalLinkageKind linkage, clang::CharUnits alignment);

  void emitVTable(const CXXRecordDecl *rd);

  /// Return the appropriate linkage for the vtable, VTT, and type information
  /// of the given class.
  cir::GlobalLinkageKind getVTableLinkage(const CXXRecordDecl *rd);

  /// Get the address of the RTTI descriptor for the given type.
  mlir::Attribute getAddrOfRTTIDescriptor(mlir::Location loc, QualType ty,
                                          bool forEH = false);

  static mlir::SymbolTable::Visibility getMLIRVisibility(Visibility v) {
    switch (v) {
    case DefaultVisibility:
      return mlir::SymbolTable::Visibility::Public;
    case HiddenVisibility:
      return mlir::SymbolTable::Visibility::Private;
    case ProtectedVisibility:
      // The distinction between ProtectedVisibility and DefaultVisibility is
      // that symbols with ProtectedVisibility, while visible to the dynamic
      // linker like DefaultVisibility, are guaranteed to always dynamically
      // resolve to a symbol in the current shared object. There is currently no
      // equivalent MLIR visibility, so we fall back on the fact that the symbol
      // is visible.
      return mlir::SymbolTable::Visibility::Public;
    }
    llvm_unreachable("unknown visibility!");
  }

  static cir::VisibilityKind getCIRVisibilityKind(Visibility v) {
    switch (v) {
    case DefaultVisibility:
      return cir::VisibilityKind::Default;
    case HiddenVisibility:
      return cir::VisibilityKind::Hidden;
    case ProtectedVisibility:
      return cir::VisibilityKind::Protected;
    }

    llvm_unreachable("unknown visibility!");
  }

  llvm::DenseMap<mlir::Attribute, cir::GlobalOp> constantStringMap;
  llvm::DenseMap<const UnnamedGlobalConstantDecl *, cir::GlobalOp>
      unnamedGlobalConstantDeclMap;
  llvm::DenseMap<const CompoundLiteralExpr *, cir::GlobalOp>
      emittedCompoundLiterals;

  cir::GlobalOp
  getAddrOfConstantCompoundLiteralIfEmitted(const CompoundLiteralExpr *e) {
    return emittedCompoundLiterals.lookup(e);
  }
  void setAddrOfConstantCompoundLiteral(const CompoundLiteralExpr *e,
                                        cir::GlobalOp gv) {
    [[maybe_unused]] bool ok = emittedCompoundLiterals.insert({e, gv}).second;
    assert(ok && "compound literal global already emitted");
  }

  /// Return a constant array for the given string.
  mlir::Attribute getConstantArrayFromStringLiteral(const StringLiteral *e);

  /// Return a global symbol reference to a constant array for the given string
  /// literal.
  cir::GlobalOp getGlobalForStringLiteral(const StringLiteral *s,
                                          llvm::StringRef name = ".str");

  /// Return a global symbol reference to a constant array for the given string
  /// literal.
  cir::GlobalViewAttr
  getAddrOfConstantStringFromLiteral(const StringLiteral *s,
                                     llvm::StringRef name = ".str");

  /// Returns the address space for temporary allocations in the language. This
  /// ensures that the allocated variable's address space matches the
  /// expectations of the AST, rather than using the target's allocation address
  /// space, which may lead to type mismatches in other parts of the IR.
  LangAS getLangTempAllocaAddressSpace() const;

  /// Set attributes which are common to any form of a global definition (alias,
  /// Objective-C method, function, global variable).
  ///
  /// NOTE: This should only be called for definitions.
  void setCommonAttributes(GlobalDecl gd, mlir::Operation *op);

  const TargetCIRGenInfo &getTargetCIRGenInfo();

  /// Helpers to convert the presumed location of Clang's SourceLocation to an
  /// MLIR Location.
  mlir::Location getLoc(clang::SourceLocation cLoc);
  mlir::Location getLoc(clang::SourceRange cRange);

  /// Return the best known alignment for an unknown pointer to a
  /// particular class.
  clang::CharUnits getClassPointerAlignment(const clang::CXXRecordDecl *rd);

  /// FIXME: this could likely be a common helper and not necessarily related
  /// with codegen.
  clang::CharUnits getNaturalTypeAlignment(clang::QualType t,
                                           LValueBaseInfo *baseInfo = nullptr,
                                           bool forPointeeType = false);
  clang::CharUnits
  getNaturalPointeeTypeAlignment(clang::QualType t,
                                 LValueBaseInfo *baseInfo = nullptr);

  /// Returns the minimum object size for an object of the given class type
  /// (or a class derived from it).
  CharUnits getMinimumClassObjectSize(const CXXRecordDecl *cd);

  /// Returns the minimum object size for an object of the given type.
  CharUnits getMinimumObjectSize(QualType ty) {
    if (CXXRecordDecl *rd = ty->getAsCXXRecordDecl())
      return getMinimumClassObjectSize(rd);
    return getASTContext().getTypeSizeInChars(ty);
  }

  /// TODO: Add TBAAAccessInfo
  CharUnits getDynamicOffsetAlignment(CharUnits actualBaseAlign,
                                      const CXXRecordDecl *baseDecl,
                                      CharUnits expectedTargetAlign);

  /// Returns the assumed alignment of a virtual base of a class.
  CharUnits getVBaseAlignment(CharUnits derivedAlign,
                              const CXXRecordDecl *derived,
                              const CXXRecordDecl *vbase);

  cir::FuncOp
  getAddrOfCXXStructor(clang::GlobalDecl gd,
                       const CIRGenFunctionInfo *fnInfo = nullptr,
                       cir::FuncType fnType = nullptr, bool dontDefer = false,
                       ForDefinition_t isForDefinition = NotForDefinition) {
    return getAddrAndTypeOfCXXStructor(gd, fnInfo, fnType, dontDefer,
                                       isForDefinition)
        .second;
  }

  std::pair<cir::FuncType, cir::FuncOp> getAddrAndTypeOfCXXStructor(
      clang::GlobalDecl gd, const CIRGenFunctionInfo *fnInfo = nullptr,
      cir::FuncType fnType = nullptr, bool dontDefer = false,
      ForDefinition_t isForDefinition = NotForDefinition);

  /// List of global values which are required to be present in the object file;
  /// This is used for forcing visibility of symbols which may otherwise be
  /// optimized out.
  std::vector<cir::CIRGlobalValueInterface> llvmUsed;
  std::vector<cir::CIRGlobalValueInterface> llvmCompilerUsed;

  mlir::Type getVTableComponentType();
  CIRGenVTables &getVTables() { return vtables; }

  ItaniumVTableContext &getItaniumVTableContext() {
    return vtables.getItaniumVTableContext();
  }
  const ItaniumVTableContext &getItaniumVTableContext() const {
    return vtables.getItaniumVTableContext();
  }

  /// This contains all the decls which have definitions but which are deferred
  /// for emission and therefore should only be output if they are actually
  /// used. If a decl is in this, then it is known to have not been referenced
  /// yet.
  std::map<llvm::StringRef, clang::GlobalDecl> deferredDecls;

  // This is a list of deferred decls which we have seen that *are* actually
  // referenced. These get code generated when the module is done.
  std::vector<clang::GlobalDecl> deferredDeclsToEmit;
  void addDeferredDeclToEmit(clang::GlobalDecl gd);

  void emitTopLevelDecl(clang::Decl *decl);

  /// Determine whether the definition must be emitted; if this returns \c
  /// false, the definition can be emitted lazily if it's used.
  bool mustBeEmitted(const clang::ValueDecl *d);

  /// Determine whether the definition can be emitted eagerly, or should be
  /// delayed until the end of the translation unit. This is relevant for
  /// definitions whose linkage can change, e.g. implicit function
  /// instantiations which may later be explicitly instantiated.
  bool mayBeEmittedEagerly(const clang::ValueDecl *d);

  bool verifyModule() const;

  /// Return the address of the given function. If funcType is non-null, then
  /// this function will use the specified type if it has to create it.
  // TODO: this is a bit weird as `GetAddr` given we give back a FuncOp?
  cir::FuncOp
  getAddrOfFunction(clang::GlobalDecl gd, mlir::Type funcType = nullptr,
                    bool forVTable = false, bool dontDefer = false,
                    ForDefinition_t isForDefinition = NotForDefinition);

  mlir::Operation *
  getAddrOfGlobal(clang::GlobalDecl gd,
                  ForDefinition_t isForDefinition = NotForDefinition);

  // Return whether RTTI information should be emitted for this target.
  bool shouldEmitRTTI(bool forEH = false) {
    return (forEH || getLangOpts().RTTI) && !getLangOpts().CUDAIsDevice &&
           !(getLangOpts().OpenMP && getLangOpts().OpenMPIsTargetDevice &&
             getTriple().isNVPTX());
  }

  /// Emit type info if type of an expression is a variably modified
  /// type. Also emit proper debug info for cast types.
  void emitExplicitCastExprType(const ExplicitCastExpr *e,
                                CIRGenFunction *cgf = nullptr);
  /// Preserve exact AST-owned endpoint and syntax facts on the CIR operation
  /// that implements a CastExpr.
  void setCastExprMetadata(mlir::Operation *op, const CastExpr *e);
  /// Authenticate the exact scalar new-expression result bitcast. Only
  /// reserved global placement also identifies the placement argument.
  void setScalarNewResultMetadata(cir::CastOp op, const CXXNewExpr *e);
  /// Preserve the exact AST result endpoint and, for aggregate emission, the
  /// producer-selected destination storage on a CIR conditional operation.
  void setConditionalExprMetadata(
      mlir::Operation *op, const AbstractConditionalOperator *e,
      mlir::Value aggregateDestination = {},
      llvm::StringRef aggregateDestinationInstanceToken = {});

  /// Preserve the owning class identity of a data- or function-member pointer
  /// on storage and constant producers. A non-null data-member constant passes
  /// its exact AST FieldDecl so no CIR field ordinal is used as identity.
  void setMemberPointerTargetMetadata(
      mlir::Operation *op, QualType type,
      const FieldDecl *constantDataMember = nullptr);

  /// Preserve the exact AST source/declared types and physical CIR storage
  /// type of a bit-field assignment.
  void setBitfieldStoreMetadata(mlir::Operation *op, QualType sourceType,
                                QualType fieldType, mlir::Type storageType);

  /// Preserve the exact fixed-array QualType and terminal RecordDecl identity
  /// on automatic-variable and compiler-created object-array storage.
  void setObjectArrayAllocationMetadata(mlir::Operation *op, QualType type);
  /// Exact pointer-to-array-element transform for compiler-owned fill cursors.
  void setArrayInitCursorMetadata(mlir::Operation *op, QualType arrayType,
                                  QualType pointerType,
                                  mlir::FlatSymbolRefAttr function,
                                  uint64_t expressionOrdinal);
  /// Preserve the exact QualType and terminal RecordDecl identity on
  /// compiler-created materialized-temporary storage.
  void setObjectStorageMetadata(mlir::Operation *op, QualType type);

  /// Preserve the exact FieldDecl, declaring RecordDecl, and terminal member
  /// RecordDecl schema on a source-derived cir.get_member operation.
  void setFieldEndpointMetadata(mlir::Operation *op,
                                const clang::FieldDecl *field);

  /// Preserve the exact source, destination, and replacement RecordDecl
  /// schemas on an aggregate copy.
  void setAggregateCopyMetadata(mlir::Operation *op, QualType destinationType,
                                QualType sourceType, QualType replacementType);

  void addDeferredVTable(const CXXRecordDecl *rd) {
    deferredVTables.push_back(rd);
  }

  /// Emit code for a single global function or variable declaration. Forward
  /// declarations are emitted lazily.
  void emitGlobal(clang::GlobalDecl gd);

  void emitAliasForGlobal(llvm::StringRef mangledName, mlir::Operation *op,
                          GlobalDecl aliasGD, cir::FuncOp aliasee,
                          cir::GlobalLinkageKind linkage);

  /// Emit a definition for an `__attribute__((alias))` declaration.
  void emitAliasDefinition(GlobalDecl gd);

  mlir::Type convertType(clang::QualType type);

  /// Set the visibility for the given global.
  void setGlobalVisibility(cir::CIRGlobalValueInterface gv,
                           const NamedDecl *d) const;
  void setDSOLocal(mlir::Operation *op) const;
  void setDSOLocal(cir::CIRGlobalValueInterface gv) const;

  /// Set visibility, dllimport/dllexport and dso_local.
  /// This must be called after dllimport/dllexport is set.
  void setGVProperties(mlir::Operation *op, const NamedDecl *d) const;
  void setGVPropertiesAux(mlir::Operation *op, const NamedDecl *d) const;

  /// Set TLS mode for the given operation based on the given variable
  /// declaration. If `isExtendingDecl` is true, then the operation is a
  /// temporary whose lifetime is extended by the variable declared by `d`.
  void setTLSMode(mlir::Operation *op, const VarDecl &d,
                  bool isExtendingDecl = false);

  /// Get TLS mode from CodeGenOptions.
  cir::TLS_Model getDefaultCIRTLSModel() const;

  /// Set function attributes for a function declaration.
  void setFunctionAttributes(GlobalDecl gd, cir::FuncOp f,
                             bool isIncompleteFunction, bool isThunk);

  /// Set the CIR function attributes (Sext, zext, etc).
  void setCIRFunctionAttributes(GlobalDecl gd, const CIRGenFunctionInfo &info,
                                cir::FuncOp func, bool isThunk);

  /// Set extra attributes (inline, etc.) for a function.
  void setCIRFunctionAttributesForDefinition(const clang::FunctionDecl *fd,
                                             cir::FuncOp f);

  void emitGlobalDefinition(clang::GlobalDecl gd,
                            mlir::Operation *op = nullptr);
  cir::FuncOp emitGlobalFunctionDefinition(clang::GlobalDecl gd,
                                           mlir::Operation *op);
  void emitGlobalVarDefinition(const clang::VarDecl *vd,
                               bool isTentative = false);

  /// Helper function for the below two that will create the
  /// constructor/destructor in specified regions, rather than in the GlobalOp.
  void emitCXXSpecialVarDeclInit(const VarDecl *varDecl, cir::GlobalOp addr,
                                 bool performInit, mlir::Region &ctorRegion,
                                 mlir::Region &dtorRegion);
  /// Emit the function that initializes the specified static-local variable.
  void emitCXXStaticLocalVarDeclInit(const VarDecl *varDecl, cir::GlobalOp addr,
                                     bool performInit);
  /// Emit the function that initializes the specified global
  void emitCXXGlobalVarDeclInit(const VarDecl *varDecl, cir::GlobalOp addr,
                                bool performInit);

  void setGlobalTlsReferences(const VarDecl &vd, cir::GlobalOp globalOp);
  void emitCXXGlobalVarDeclInitFunc(const VarDecl *vd, cir::GlobalOp addr,
                                    bool performInit);

  void emitGlobalOpenACCDecl(const clang::OpenACCConstructDecl *cd);
  void emitGlobalOpenACCRoutineDecl(const clang::OpenACCRoutineDecl *cd);
  void emitGlobalOpenACCDeclareDecl(const clang::OpenACCDeclareDecl *cd);
  template <typename BeforeOpTy, typename DataClauseTy>
  void emitGlobalOpenACCDeclareDataOperands(const Expr *varOperand,
                                            DataClauseTy dataClause,
                                            OpenACCModifierKind modifiers,
                                            bool structured, bool implicit,
                                            bool requiresDtor);
  // Each of the acc.routine operations must have a unique name, so we just use
  // an integer counter.  This is how Flang does it, so it seems reasonable.
  unsigned routineCounter = 0;
  void emitOpenACCRoutineDecl(const clang::FunctionDecl *funcDecl,
                              cir::FuncOp func, SourceLocation pragmaLoc,
                              ArrayRef<const OpenACCClause *> clauses);

  void emitOMPThreadPrivateDecl(const OMPThreadPrivateDecl *d);
  void emitOMPGroupPrivateDecl(const OMPGroupPrivateDecl *d);
  void emitOMPCapturedExpr(const OMPCapturedExprDecl *d);
  void emitOMPAllocateDecl(const OMPAllocateDecl *d);
  void emitOMPDeclareReduction(const OMPDeclareReductionDecl *d);
  void emitOMPDeclareMapper(const OMPDeclareMapperDecl *d);
  void emitOMPRequiresDecl(const OMPRequiresDecl *d);

  // C++ related functions.
  void emitDeclContext(const DeclContext *dc);

  /// Return the result of value-initializing the given type, i.e. a null
  /// expression of the given type.
  mlir::Value emitNullConstant(QualType t, mlir::Location loc);

  mlir::TypedAttr emitNullConstantAttr(QualType t);

  /// Return a null constant appropriate for zero-initializing a base class with
  /// the given type. This is usually, but not always, an LLVM null constant.
  mlir::TypedAttr emitNullConstantForBase(const CXXRecordDecl *record);

  mlir::Value emitMemberPointerConstant(const UnaryOperator *e);
  /// Returns a null attribute to represent either a null method or null data
  /// member, depending on the type of mpt.
  mlir::TypedAttr emitNullMemberAttr(QualType t, const MemberPointerType *mpt);

  llvm::StringRef getMangledName(clang::GlobalDecl gd);
  // This function is to support the OpenACC 'bind' clause, which names an
  // alternate name for the function to be called by. This function mangles
  // `attachedFunction` as-if its name was actually `bindName` (that is, with
  // the same signature).  It has some additional complications, as the 'bind'
  // target is always going to be a global function, so member functions need an
  // explicit instead of implicit 'this' parameter, and thus gets mangled
  // differently.
  std::string getOpenACCBindMangledName(const IdentifierInfo *bindName,
                                        const FunctionDecl *attachedFunction);

  void emitTentativeDefinition(const VarDecl *d);

  // Make sure that this type is translated.
  void updateCompletedType(const clang::TagDecl *td);

  // Produce code for this constructor/destructor. This method doesn't try to
  // apply any ABI rules about which other constructors/destructors are needed
  // or if they are alias to each other.
  cir::FuncOp codegenCXXStructor(clang::GlobalDecl gd);

  bool lookupRepresentativeDecl(llvm::StringRef mangledName,
                                clang::GlobalDecl &gd) const;

  bool supportsCOMDAT() const;
  void maybeSetTrivialComdat(const clang::Decl &d, mlir::Operation *op);

  static void setInitializer(cir::GlobalOp &op, mlir::Attribute value);

  // Whether a global variable should be emitted by CUDA/HIP host/device
  // related attributes.
  bool shouldEmitCUDAGlobalVar(const VarDecl *global) const;

  /// Print the postfix for externalized static variable or kernels for single
  /// source offloading languages CUDA and HIP. The unique postfix is created
  /// using either the CUID argument, or the file's UniqueID and active macros.
  /// The fallback method without a CUID requires that the offloading toolchain
  /// does not define separate macros via the -cc1 options.
  void printPostfixForExternalizedDecl(llvm::raw_ostream &os, const Decl *d);

  /// Replace all uses of the old global with the new global, updating types
  /// and references as needed. Erases the old global when done.
  void replaceGlobal(cir::GlobalOp oldGV, cir::GlobalOp newGV);

  /// Adapt the views on \p global in its own initializer \p init, which was
  /// emitted while the global had the type \p oldTy.
  mlir::Attribute updateSelfReferences(cir::GlobalOp global, mlir::Type oldTy,
                                       mlir::Attribute init);

  void replaceUsesOfNonProtoTypeWithRealFunction(mlir::Operation *old,
                                                 cir::FuncOp newFn);

  cir::FuncOp
  getOrCreateCIRFunction(llvm::StringRef mangledName, mlir::Type funcType,
                         clang::GlobalDecl gd, bool forVTable,
                         bool dontDefer = false, bool isThunk = false,
                         ForDefinition_t isForDefinition = NotForDefinition,
                         mlir::NamedAttrList extraAttrs = {});

  cir::FuncOp getOrCreateCIRFunction(llvm::StringRef mangledName,
                                     mlir::Type funcType, clang::GlobalDecl gd,
                                     bool forVTable,
                                     mlir::NamedAttrList extraAttrs) {
    return getOrCreateCIRFunction(mangledName, funcType, gd, forVTable,
                                  /*dontDefer=*/false, /*isThunk=*/false,
                                  NotForDefinition, extraAttrs);
  }

  cir::FuncOp createCIRFunction(mlir::Location loc, llvm::StringRef name,
                                cir::FuncType funcType,
                                const clang::FunctionDecl *funcDecl);

  /// Create a CIR function with builtin attribute set.
  cir::FuncOp createCIRBuiltinFunction(mlir::Location loc, llvm::StringRef name,
                                       cir::FuncType ty,
                                       const clang::FunctionDecl *fd);

  /// Mark the function as a special member (e.g. constructor, destructor)
  void setCXXSpecialMemberAttr(cir::FuncOp funcOp,
                               const clang::FunctionDecl *funcDecl);

  cir::FuncOp createRuntimeFunction(cir::FuncType ty, llvm::StringRef name,
                                    mlir::NamedAttrList extraAttrs = {},
                                    bool isLocal = false,
                                    bool assumeConvergent = false);

  static constexpr const char *builtinCoroId = "__builtin_coro_id";
  static constexpr const char *builtinCoroAlloc = "__builtin_coro_alloc";
  static constexpr const char *builtinCoroBegin = "__builtin_coro_begin";
  static constexpr const char *builtinCoroEnd = "__builtin_coro_end";
  static constexpr const char *builtinCoroFree = "__builtin_coro_free";

  /// Given a builtin id for a function like "__builtin_fabsf", return a
  /// Function* for "fabsf".
  cir::FuncOp getBuiltinLibFunction(const FunctionDecl *fd, unsigned builtinID);

  CIRGenCUDARuntime &getCUDARuntime() {
    assert(cudaRuntime != nullptr);
    return *cudaRuntime;
  }

  CIRGenOpenMPRuntime &getOpenMPRuntime() {
    assert(openMPRuntime != nullptr);
    return *openMPRuntime;
  }

  mlir::IntegerAttr getSize(CharUnits size) {
    return builder.getSizeFromCharUnits(size);
  }

  /// Emit any needed decls for which code generation was deferred.
  void emitDeferred();

  bool shouldOpportunisticallyEmitVTables();
  /// Emit any vtables which we deferred and still have a use for.
  void emitDeferredVTables();

  /// Try to emit external vtables as available_externally if they have emitted
  /// all inlined virtual functions.  It runs after EmitDeferred() and therefore
  /// is not allowed to create new references to things that need to be emitted
  /// lazily.
  void emitVTablesOpportunistically();

  /// Helper for `emitDeferred` to apply actual codegen.
  void emitGlobalDecl(const clang::GlobalDecl &d);

  const llvm::Triple &getTriple() const { return target.getTriple(); }

  // Finalize CIR code generation.
  void release();

  /// Returns a pointer to a global variable representing a temporary with
  /// static or thread storage duration.
  mlir::Operation *getAddrOfGlobalTemporary(const MaterializeTemporaryExpr *mte,
                                            const Expr *init);

  /// -------
  /// Visibility and Linkage
  /// -------

  static mlir::SymbolTable::Visibility
  getMLIRVisibilityFromCIRLinkage(cir::GlobalLinkageKind GLK);
  static cir::VisibilityKind getGlobalVisibilityKindFromClangVisibility(
      clang::VisibilityAttr::VisibilityType visibility);
  cir::VisibilityAttr getGlobalVisibilityAttrFromDecl(const Decl *decl);
  cir::GlobalLinkageKind getFunctionLinkage(GlobalDecl gd);
  bool isTriviallyRecursive(const FunctionDecl *fd) const;
  bool shouldEmitFunction(GlobalDecl gd) const;
  static mlir::SymbolTable::Visibility getMLIRVisibility(cir::GlobalOp op);
  cir::GlobalLinkageKind getCIRLinkageForDeclarator(const DeclaratorDecl *dd,
                                                    GVALinkage linkage);
  void setFunctionLinkage(GlobalDecl gd, cir::FuncOp f) {
    cir::GlobalLinkageKind l = getFunctionLinkage(gd);
    f.setLinkageAttr(cir::GlobalLinkageKindAttr::get(&getMLIRContext(), l));
    mlir::SymbolTable::setSymbolVisibility(
        f, f.isDeclaration() ? mlir::SymbolTable::Visibility::Private
                             : getMLIRVisibilityFromCIRLinkage(l));
  }

  cir::GlobalLinkageKind getCIRLinkageVarDefinition(const VarDecl *vd);

  void addReplacement(llvm::StringRef name, mlir::Operation *op);

  /// Helpers to emit "not yet implemented" error diagnostics
  DiagnosticBuilder errorNYI(SourceLocation, llvm::StringRef);

  template <typename T>
  DiagnosticBuilder errorNYI(SourceLocation loc, llvm::StringRef feature,
                             const T &name) {
    if (diagnosticCensus) {
      std::string shape = formatNYIShape(feature, name);
      recordNYI(SourceRange(loc), std::nullopt, shape,
                "ClangIR code gen Not Yet Implemented: " + shape);
    }
    unsigned diagID =
        diags.getCustomDiagID(DiagnosticsEngine::Error,
                              "ClangIR code gen Not Yet Implemented: %0: %1");
    return diags.Report(loc, diagID) << feature << name;
  }

  DiagnosticBuilder errorNYI(mlir::Location loc, llvm::StringRef feature) {
    if (diagnosticCensus)
      recordNYI(SourceRange(), loc, feature,
                ("ClangIR code gen Not Yet Implemented: " + feature).str());
    unsigned diagID = diags.getCustomDiagID(
        DiagnosticsEngine::Error, "ClangIR code gen Not Yet Implemented: %0");
    return diags.Report(diagID) << feature;
  }

  DiagnosticBuilder errorNYI(llvm::StringRef feature) const {
    if (diagnosticCensus)
      recordNYI(SourceRange(), std::nullopt, feature,
                ("ClangIR code gen Not Yet Implemented: " + feature).str());
    unsigned diagID = diags.getCustomDiagID(
        DiagnosticsEngine::Error, "ClangIR code gen Not Yet Implemented: %0");
    return diags.Report(diagID) << feature;
  }

  DiagnosticBuilder errorNYI(SourceRange, llvm::StringRef);

  template <typename T>
  DiagnosticBuilder errorNYI(SourceRange loc, llvm::StringRef feature,
                             const T &name) {
    if (diagnosticCensus) {
      std::string shape = formatNYIShape(feature, name);
      recordNYI(loc, std::nullopt, shape,
                "ClangIR code gen Not Yet Implemented: " + shape);
    }
    unsigned diagID =
        diags.getCustomDiagID(DiagnosticsEngine::Error,
                              "ClangIR code gen Not Yet Implemented: %0: %1");
    return diags.Report(loc.getBegin(), diagID) << feature << name << loc;
  }

  /// Emit a general error that something can't be done.
  void error(SourceLocation loc, llvm::StringRef error);

  /// Print out an error that codegen doesn't support the specified stmt yet.
  void errorUnsupported(const Stmt *s, llvm::StringRef type);

  /// Print out an error that codegen doesn't support the specified decl yet.
  void errorUnsupported(const Decl *d, llvm::StringRef type);

  /// Emits AMDGPU specific Metadata.
  void emitAMDGPUMetadata();

  /// Add global annotations for a global value (GlobalOp or FuncOp).
  void addGlobalAnnotations(const clang::ValueDecl *d, mlir::Operation *gv);

private:
  // An ordered map of canonical GlobalDecls to their mangled names.
  llvm::MapVector<clang::GlobalDecl, llvm::StringRef> mangledDeclNames;
  llvm::StringMap<clang::GlobalDecl, llvm::BumpPtrAllocator> manglings;
  // When distinct specializations of the same primary template collide on the
  // target ABI mangling (e.g. GNU vector_size vs Clang ext_vector_type), CIR
  // emits a deterministic disambiguated symbol while recording the true ABI
  // linker symbol here so consumers preserve both identities.
  llvm::StringMap<std::string> abiLinkerSymbolByCirSymbol;

  // Store replacement targets by exact symbol name: the corresponding
  // operation may be recreated or erased before replacements are applied.
  llvm::StringMap<mlir::StringAttr> replacements;
  /// Resolve replacement chains and rewrite all module-scope symbol uses in
  /// one batched traversal before erasing any source functions.
  void applyReplacements();

  bool getCPUAndFeaturesAttributes(GlobalDecl gd,
                                   llvm::StringMap<std::string> &attrs,
                                   bool setTargetFeatures = true);
  void setNonAliasAttributes(GlobalDecl gd, mlir::Operation *op);

  /// Map source language used to a CIR attribute.
  std::optional<cir::SourceLanguage> getCIRSourceLanguage() const;

  /// Emit all the global annotations.
  void emitGlobalAnnotations();

  /// Build (or fetch from the dedup cache) the args ArrayAttr for an
  /// annotation. Returns the empty ArrayAttr when the annotation has none.
  mlir::ArrayAttr getOrCreateAnnotationArgs(const clang::AnnotateAttr *attr);

  /// Create cir::AnnotationAttr for a single AnnotateAttr on a global.
  cir::AnnotationAttr emitAnnotateAttr(const clang::AnnotateAttr *aa);

  /// Return the AST address space of the underlying global variable for D, as
  /// determined by its declaration. Normally this is the same as the address
  /// space of D's type, but in CUDA, address spaces are associated with
  /// declarations, not types. If D is nullptr, return the default address
  /// space for global variable.
  ///
  /// For languages without explicit address spaces, if D has default address
  /// space, target-specific global or constant address space may be returned.
  LangAS getGlobalVarAddressSpace(const VarDecl *decl);
};
} // namespace CIRGen

} // namespace clang

#endif // LLVM_CLANG_LIB_CIR_CODEGEN_CIRGENMODULE_H
