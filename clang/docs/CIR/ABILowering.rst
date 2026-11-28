====================================
ClangIR ABI Lowering Design Document
====================================

.. contents::
   :local:

Introduction
============

This design describes calling convention lowering that builds on the LLVM ABI
Lowering Library in ``llvm/lib/ABI/``: we use its ``abi::Type*`` and target ABI
logic and add an MLIR integration layer (ABITypeMapper, ABI lowering pass, and
dialect rewriters).  The framework relies on the LLVM ABI library as the single
source of truth for ABI classification.  MLIR dialects use it via an adapter
layer.  The design provides a way to perform ABI-compliant calling convention
lowering that can be used by any MLIR dialect that implements the necessary
interfaces.  Inputs are high-level function signatures in CIR, FIR, or other
MLIR dialect.  Outputs are ABI-lowered signatures and call sites.  Lowering
runs as an MLIR pass in the compilation pipeline.

Native parameter declaration identity
-------------------------------------

CIRGen attaches ``cir.parameter_identity`` dictionaries using the actual
``FunctionArgList`` association, shared by declarations and definition entry
arguments. Source type and member-pointer metadata use that same association,
including hidden object-size parameters, never positional offsets.
``owner`` is the exact
``ast_decl_linkage_name`` ABI endpoint; distinct canonical instantiated function
declarations claiming that endpoint are rejected, except for an explicit
builtin-table alias edge described below (ordinary redeclarations are allowed).
``role`` is ``source``, ``implicit_object``, ``virtual_base``, or
``pass_object_size``. Source and object-size arguments carry a ``declaration``
dictionary with Clang's integer ``function_scope_depth`` and
``function_scope_index`` and an optional USR ``source_anchor``. The anchor is
evidence, not part of equality. Object-size arguments refer to the actual
originating parameter and are distinguished by role. Other implicit arguments
have no declaration. Unknown implicit declarations are errors.
Depth and index must be nonnegative signless ``i64`` attributes; other integer
types and unknown dictionary fields are rejected. Equality uses only the
primitive owner, role, depth, and index values, never dictionary equality.
The parameter home alloca receives the same dictionary directly from that
association; local shadows never receive it. CIRGen also authenticates the
prolog initialization store with ``cir.parameter_initialization``. When Ignore
removes an entry argument, its aggregate home retains its source identity and
receives the unit attribute ``cir.abi_ignored_parameter``. It remains addressable
local storage, not a fabricated physical parameter. Lowering erases only the
authenticated initialization store, leaving the storage uninitialized as in
Classic CodeGen. Duplicate homes, non-aggregate homes, mismatched stores, and
unsupported remaining argument uses are refused rather than replaced by poison.

Nonvoid source-owned declarations also publish ``cir.return_slot_identity`` with owner and
``return_slot`` role. Indirect-return lowering attaches that role to the new
sret argument. Direct/coerced and Extend arguments retain their dictionaries;
Ignore removes the physical argument and its argument dictionary together,
not the surviving source home's provenance. All functions carrying native AST
ownership reject missing, mismatched, or duplicate declaration identities before
rewriting. Source-less runtime declarations and standalone CIR without AST
ownership do not claim source identity.

Expand/split and indirect-byval arguments remain unsupported and are explicitly
rejected by argument index and ABI classification, rather than synthesizing
declaration associations or component offsets.

Structural Fix Gate: inline builtin clones and thunk declarations
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Invariant: every source-owned native function, including a private inline
builtin body or a declaration-only virtual thunk, carries parameter identities
bound to its exact originating ``GlobalDecl`` and ``FunctionArgList``. CIRGen
owns that association when it creates the function; consumers cannot recover it
from a private symbol suffix or a thunk mangling.

Both inline builtin producers create a fresh ``FuncOp``: ``generateCode`` when
emitting the body, and ``emitDirectCallee`` when a call first needs a forward
declaration. The latter is reused by body emission, which skips its creation
branch. Installing attributes only in that branch therefore leaves call-created
clones without their owner at the prolog. Each creation site must publish the
ordinary function attributes from its actual ``GlobalDecl`` immediately; body
emission must not recover a missing declaration association.

Thunk attribute emission explicitly skipped argument-list construction and
identity publication, so thunk declarations reached producer validation without
identities. Publish the actual argument-list association for thunk declarations
as well as ordinary declarations. Preserve the originating ABI endpoint rather
than substituting the emitted clone or thunk symbol. Missing associations and
duplicate declaration coordinates remain errors. The asm-label inline builtin
fixture exercises the call-created forward declaration and its later body,
including parameter-home and return identities.

Structural Fix Gate: builtin library aliases
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Invariant: distinct canonical functions may share a parameter owner only when
the compiler's builtin table explicitly relates the prefixed builtin to the
library builtin, and both declarations carry the corresponding ``BuiltinAttr``
IDs and compatible function types. ``LibBuiltin.AddBuiltinPrefixedAlias`` owns
this relation. Previously TableGen created both IDs without publishing their
edge, and CIRGen passed the prefixed declaration to the library endpoint. The
canonical-owner guard then correctly refused the subsequent library declaration.

Publish the ID-to-ID edge directly from that TableGen record. At CIRGen's
endpoint-owner registry, prefer the actual library canonical declaration in
either arrival order. Upgrading a builtin-first declaration republishes all
source and parameter attributes from the library's actual ``FunctionArgList``;
changing only the registry pointer would leave stale provenance. No declaration
is synthesized or selected by symbol spelling. Without a library declaration,
the builtin's own implicit declaration remains the owner:
``Sema::CreateBuiltin`` already assigns its parameters depth zero and their
prototype indices. Unrelated canonical declarations, absent builtin attributes,
and mismatched types retain the strict collision refusal.

Compatibility follows Sema's builtin-attribute admission:
``hasSameFunctionTypeIgnoringExceptionSpec``. In C++17 and later, a prefixed
builtin can have a ``noexcept`` function type while an explicit ``extern "C"``
library declaration carries only ``NoThrowAttr``. Requiring identical exception
specifications would reject a relation Sema has already authenticated. Ignore
only that source-type distinction; retain the generated alias edge, canonical
builtin attributes and eligibility checks, and exact native function type at
the owner-upgrade boundary. C++ regressions exercise both arrival orders in
separate translation units.

The C and C++ fixtures intentionally differ in parameter-anchor expectations.
``Sema::LookupBuiltin`` lazily creates predefined library declarations in C,

Structural Fix Gate: PR9614 and system-header ABI aliases
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Two glibc system-header patterns also share ABI endpoints across distinct
canonical declarations:

1. ``available_externally`` GNU-inline wrappers that call themselves through an
   ``asm`` label or ``__builtin_<name>`` alias (glibc ``_FORTIFY_SOURCE``
   wrappers such as ``read``/``poll`` and ``<string.h>`` ``extern "C++"``
   ``strstr``/``strchr`` wrappers). Matching classic CodeGen (PR9614),
   ``CIRGenModule::shouldEmitFunction`` declines to emit trivially recursive
   ``available_externally`` non-builtin definitions, keeping the public ABI
   endpoint as an external declaration.
2. System-header exact-type ``__asm`` redirects (e.g. ``_FILE_OFFSET_BITS=64``
   ``mmap`` redirecting to ``mmap64``) and system-header ISO C++
   ``[cstring.syn]``/``[cwchar.syn]`` const-overloaded ``extern "C++"`` library
   declarations (differing only in top-level pointee ``const`` qualification,
   with each other or with their matching prefixed ``__builtin_*``). CIRGen
   retains a single deterministic canonical owner (preferring the un-aliased
   declaration for redirects, and the system-header declaration with more
   top-level ``const`` pointee parameters for const overloads) and republishes
   all attributes on upgrade. User-code collisions, conflicting builtins,
   non-matching names, and non-const qualifier mismatches remain errors.
including redeclaration lookup, but not in C++. In C the library's canonical
parameter is therefore the unnamed implicit ``ParmVarDecl`` with depth zero,
index zero and no USR, even when a later redeclaration names its parameter.
The C fixture checks that exact dictionary; the C++ fixture checks the named
canonical parameter's anchor. Neither substitutes the most recent declaration
to obtain an anchor.

Owner registration must also retain the actual redeclaration's Sema eligibility.
In C an incompatible library redeclaration can lack ``BuiltinAttr`` while its
implicit canonical predecessor still has the valid builtin type and attribute.
Canonicalizing before checking that actual declaration loses the refusal.
Record the authenticated builtin ID alongside the canonical owner only when
both declarations agree and the actual type satisfies Sema's compatibility
rule. A registered ineligible redeclaration clears that authority for the
endpoint; a later ordinary redeclaration cannot restore it. Both arrival
orders of the incompatible-library case must reach the canonical-collision
refusal, not attempt an owner upgrade and fail only on native function type.

Structural Fix Gate: Sema prototype coordinates
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Invariant: every ``ParmVarDecl`` that reaches CIRGen carries its actual
function-prototype depth and index. Sema owns those coordinates, including
compiler-created declarations. CIRGen consumes them and refuses duplicate
identities; it must not reconstruct a missing coordinate from names, locations,
or the later ABI argument order.

The first lossy producer is a Sema declaration constructor that creates
parameters without assigning scope information. In particular,
``DeclareGlobalAllocationFunction`` creates multiple implicit parameters with
unset coordinates. ``FunctionDecl::setParams`` only installs the pointer array;
it does not assign those coordinates. This breaks ordinary C++ deletion when
the implicit sized/aligned deallocation declarations reach CIRGen.

The existing owner convention is ``Sema::CreateBuiltin`` in ``SemaDecl.cpp``:
its parameter-construction loop calls ``parm->setScopeInfo(0, i)`` before adding
the parameter to its function. Apply that same convention at each reachable
implicit Sema producer, preserving copied coordinates for transformed source
parameters. Keep the CIRGen duplicate-identity refusal unchanged. Inventory
every ``ParmVarDecl::Create`` site in ``clang/lib/Sema`` by producer and reachable
declaration class; a language mode is not an exclusion without a CIRGen
boundary proving it cannot reach parameter publication.

The complete direct-construction inventory below uses line numbers from
``65a55400cf7b8f78b5c283172c9a2e25ad0e4c3a``. ``Set`` means the producer or
its mandatory caller already assigns coordinates. ``Fix`` means this change
repairs a reachable producer. ``Excluded`` cites a current emission boundary,
not an assumption about the language mode.

.. list-table:: All 35 Sema ``ParmVarDecl::Create`` sites
   :header-rows: 1

   * - File and original line
     - Producer
     - Classification
   * - SemaDecl.cpp:2436
     - CreateBuiltin
     - Set: ``(0, i)`` at 2439.
   * - SemaDecl.cpp:4408
     - Builtin prototype redeclaration
     - Set: ``(0, Params.size())`` at 4411.
   * - SemaDecl.cpp:15820
     - BuildParmVarDeclForTypedef
     - Set by callers; missing reachable instantiation caller fixed below.
   * - SemaDecl.cpp:15914
     - CheckParameter
     - Set by parsed, instantiated, or ObjC callers described below.
   * - SemaDeclCXX.cpp:14479
     - findInheritingConstructor
     - Set: ``(0, I)`` at 14482.
   * - SemaDeclCXX.cpp:15267
     - DeclareImplicitCopyAssignment
     - Fix: sole prototype parameter ``(0, 0)``.
   * - SemaDeclCXX.cpp:15621
     - DeclareImplicitMoveAssignment
     - Fix: sole prototype parameter ``(0, 0)``.
   * - SemaDeclCXX.cpp:16031
     - DeclareImplicitCopyConstructor
     - Fix: sole prototype parameter ``(0, 0)``.
   * - SemaDeclCXX.cpp:16167
     - DeclareImplicitMoveConstructor
     - Fix: sole prototype parameter ``(0, 0)``.
   * - SemaExpr.cpp:6583
     - Overloaded builtin declaration
     - Set: ``(0, i)`` at 6586.
   * - SemaExprCXX.cpp:3613
     - DeclareGlobalAllocationFunction
     - Fix: ``(0, ParamDecls.size())`` before insertion.
   * - SemaLambda.cpp:1788
     - addFunctionPointerConversion static invoker
     - Fix: preserve source call-operator depth/index.
   * - SemaLambda.cpp:2404
     - BuildBlockForLambdaConversion
     - Excluded: block-expression emission boundary below.
   * - SemaLookup.cpp:893
     - OpenCL builtin declaration
     - Set: ``(0, IParm)`` at 896.
   * - SemaOpenMP.cpp:7247
     - Prototype-derived function declaration
     - Set: ``(0, Params.size())`` at 7250.
   * - SemaRISCV.cpp:458
     - RVV intrinsic declaration
     - Set: ``(0, IParm)`` at 460.
   * - SemaTemplateDeductionGuide.cpp:732
     - buildSimpleDeductionGuide
     - Set: ``(0, Params.size())`` at 734.
   * - SemaTemplateDeductionGuide.cpp:874
     - transformFunctionTypeParam
     - Set: copied source coordinates at 878-879.
   * - SemaTemplateDeductionGuide.cpp:1508
     - DeclareImplicitDeductionGuidesForTypeAlias
     - Set: ``(0, I)`` at 1512.
   * - TreeTransform.h:6365
     - TransformFunctionTypeParam
     - Set: source depth and adjusted source index at 6370-6371.
   * - HLSLBuiltinTypeDeclBuilder.cpp:574
     - BuiltinTypeMethodBuilder::createDecl
     - Fix: replace lexical scope depth with prototype depth zero; retain index.
   * - HLSLExternalSemaSource.cpp:730
     - buildAtomicOverload
     - Set: ``(0, I++)`` at 734.
   * - SemaExprObjC.cpp:303
     - getNSNumberFactoryMethod value
     - Excluded: ObjC method/boxed-expression boundaries below.
   * - SemaExprObjC.cpp:634
     - BuildObjCBoxedExpr NSString value
     - Excluded: ObjC method/boxed-expression boundaries.
   * - SemaExprObjC.cpp:743
     - BuildObjCBoxedExpr NSValue bytes
     - Excluded: ObjC method/boxed-expression boundaries.
   * - SemaExprObjC.cpp:753
     - BuildObjCBoxedExpr NSValue type
     - Excluded: ObjC method/boxed-expression boundaries.
   * - SemaExprObjC.cpp:879
     - BuildObjCArrayLiteral objects
     - Excluded: ObjC method/array-expression boundaries.
   * - SemaExprObjC.cpp:887
     - BuildObjCArrayLiteral count
     - Excluded: ObjC method/array-expression boundaries.
   * - SemaExprObjC.cpp:1068
     - BuildObjCDictionaryLiteral objects
     - Excluded: ObjC method/dictionary-expression boundaries.
   * - SemaExprObjC.cpp:1076
     - BuildObjCDictionaryLiteral keys
     - Excluded: ObjC method/dictionary-expression boundaries.
   * - SemaExprObjC.cpp:1084
     - BuildObjCDictionaryLiteral count
     - Excluded: ObjC method/dictionary-expression boundaries.
   * - SemaObjCProperty.cpp:2522
     - ProcessPropertyDecl setter argument
     - Excluded: ObjC method emission boundary.
   * - SemaPseudoObject.cpp:1123
     - findAtIndexGetter index/key
     - Excluded: ObjC method/message emission boundaries.
   * - SemaPseudoObject.cpp:1226
     - findAtIndexSetter object
     - Excluded: ObjC method/message emission boundaries.
   * - SemaPseudoObject.cpp:1234
     - findAtIndexSetter index/key
     - Excluded: ObjC method/message emission boundaries.

Indirect constructors are part of the same audit. The typedef helper's callers
in ``SemaDecl.cpp:10641``, ``SemaDeclAttr.cpp:8706``, and
``SemaExpr.cpp:21711`` already assign ``(0, Params.size())``. The
``SemaTemplateInstantiateDecl.cpp:5174`` null-original-parameter branch now
assigns ``(0, i)``; it feeds function and method instantiation at 2778 and 3192.
The remaining typedef helper call at ``SemaExpr.cpp:16977`` creates block
parameters and is excluded by the block boundary. ``CheckParameter`` callers
assign parsed prototype depth/index in ``SemaDecl.cpp:15788-15789``, copied
depth/adjusted index in ``SemaTemplateInstantiate.cpp:3214-3215``, or ObjC method
scope in ``SemaDeclObjC.cpp:4764``. Defaulted equality synthesized from spaceship
uses ``SubstSpaceshipAsEqualEqual`` at
``SemaTemplateInstantiateDecl.cpp:4795-4829``, through the same function-type
substitution and ``SubstParmVarDecl`` paths; it has no additional constructor.

Exclusion evidence is specific to current CIR emission. ``BlockExpr`` is
rejected by ``CIRGenExprScalar.cpp:1445-1447`` and
``CIRGenExprConstant.cpp:1678-1680`` before block parameter publication.
``CIRGenModule.cpp:4660-4814`` has no supported top-level ObjC method or
implementation case; its default emits NYI at 4669-4672. ObjC interface,
category, and protocol handling publishes metadata only; ``getObjCMethodFacts``
at 4298-4335 reads parameter types, not parameter identities. ObjC boxed, array,
and dictionary expressions are rejected at
``CIRGenExprScalar.cpp:1459-1471``; boxed constant emission is also rejected at
``CIRGenExprConstant.cpp:1644-1646``. Subscript builders emit ObjC messages
(``SemaPseudoObject.cpp:1298-1339``), rejected by scalar, aggregate, complex, and
lvalue emitters at ``CIRGenExprScalar.cpp:315-318``,
``CIRGenExprAggregate.cpp:555-558``, ``CIRGenExprComplex.cpp:122-126``, and
``CIRGenFunction.cpp:1373-1376``. ``ObjCMethodDecl::setMethodParams`` itself
does not assign indices (``DeclObjC.cpp:917-954``); these are excluded sites,
not already-initialized sites.

HLSL is not excluded. Its builder creates ordinary CXX constructors,
conversions, and methods, and atomic overloads are namespace functions.
Those are supported CIR declaration classes. A newly synthesized standalone
method prototype has depth zero, not ``Scope::getDepth()``'s lexical depth
(``Scope.h:320-326``). Source transformations instead preserve the actual
source prototype coordinates.

Design Goals
------------

Building on the LLVM ABI library and adding an MLIR integration layer avoids
duplicating complex ABI logic across MLIR dialects, reduces maintenance, and
keeps a single source of ABI compliance in ``llvm/lib/ABI/``.  The separation
between the ABI library (classification) and dialect-specific ABIRewriteContext
(rewriting) enables clearer testing and a straightforward migration path from
the CIR incubator by porting useful algorithms into the ABI library where
appropriate.

A central goal is that generated code be call-compatible with Classic Clang
CodeGen and other compilers.  Parity is with Classic Clang CodeGen output,
not only with the incubator.  Success means CIR correctly lowers x86_64 and
AArch64 calling conventions with full ABI compliance using the LLVM ABI library
and MLIR integration layer; FIR can adopt the same infrastructure with minimal
dialect-specific adaptation (e.g.  cdecl when calling C from Fortran).  ABI
compliance will be validated through differential testing against Classic Clang
CodeGen, and performance overhead should remain under 5% compared to a direct,
dialect-specific implementation.  Initial scope focuses on fixed-argument
functions; variadic support (varargs) is deferred.

Background and Context
======================

What is Calling Convention Lowering?
------------------------------------

Calling convention lowering transforms high-level function signatures to match
target ABI (Application Binary Interface) requirements.  When a function is
declared at the source level with convenient, language-level types, these types
must be translated into the specific register assignments, memory layouts, and
calling sequences that the target architecture expects.  For example, on x86_64
System V ABI, a struct containing two 64-bit integers might be "expanded" into
two separate arguments passed in registers, rather than being passed as a single
aggregate:

.. code-block::
    
    // High-level CIR
    func @foo(i32, struct<i64, i64>) -> i32

    // After ABI lowering
    func @foo(i32 %arg0, i64 %arg1, i64 %arg2) -> i32
    //        ^       ^            ^        ^
    //        |       |            +--------+ struct expanded into fields
    //        |       +---- first field passed in register
    //        +---- small integer passed in register

Calling convention lowering is complex for several reasons: it is highly
target-specific (each architecture has different rules for registers vs.
memory), type-dependent (rules differ for integers, floats, structs, unions,
arrays), and context-sensitive (varargs, virtual calls, conventions like
vectorcall or preserve_most).  The same target may have multiple ABI variants
(e.g.  x86_64 System V vs.  Windows x64), adding further complexity.

Existing Implementations
------------------------

Classic Clang CodeGen
^^^^^^^^^^^^^^^^^^^^^

Classic Clang CodeGen (located in ``clang/lib/CodeGen/``) transforms calling
conventions during the AST-to-LLVM-IR lowering process.  This implementation is
mature and well-tested, handling all supported targets with comprehensive ABI
coverage.  However, it's tightly coupled to both Clang's AST representation and
LLVM IR, making it difficult to reuse for MLIR-based frontends.

CIR Incubator
^^^^^^^^^^^^^

The CIR incubator includes a calling convention lowering pass in
``clang/lib/CIR/Dialect/Transforms/TargetLowering/`` that transforms CIR
operations into ABI-lowered CIR operations as an MLIR pass.  This implementation
successfully adapted logic from Classic Clang CodeGen to work within the MLIR
framework.  However, it relies on CIR-specific types and operations, preventing
reuse by other MLIR dialects.

LLVM ABI Lowering Library
^^^^^^^^^^^^^^^^^^^^^^^^^

A 2025 Google Summer of Code project produced `PR
#140112 <https://github.com/llvm/llvm-project/pull/140112>`__, which proposes
extracting Clang's ABI logic into a reusable library in ``llvm/lib/ABI/``.  The
design centers on a shadow type system (``abi::Type*``) separate from both
Clang's AST types and LLVM IR types, enabling the ABI classification algorithms
to work independently of any specific frontend representation.  The library
includes abstract ``ABIInfo`` base classes and target-specific implementations
(e.g. x86_64, BPF) and provides QualTypeMapper for Clang to map ``QualType`` to
``abi::Type*``.

Our approach is to complete and extend this library and use it as the single
source of truth for ABI classification.  One implementation in one place reduces
duplication, simplifies bug fixes, and creates a path for Classic Clang CodeGen
to use the same logic in the future.  MLIR dialects (CIR, FIR, and others) will
use the library via an adapter layer rather than reimplementing ABI logic.

**Current state.** The x86_64 implementation is largely complete and under
review.  AArch64 and some other targets are not yet implemented; there is no
MLIR integration today.  The work is being upstreamed in smaller parts (e.g.
`PR 158329 <https://github.com/llvm/llvm-project/pull/158329>`__); progress is
limited by reviewer bandwidth.  The overhead of the shadow type system
(converting to and from ``abi::Type*``) has been measured at under 0.1% for clang
-O0, so it is negligible for CIR.  Our approach therefore depends on the ABI
library being merged upstream or our contributions to it being accepted.

**Our approach.** The approach is to complete and extend the ABI library (e.g.
AArch64, review feedback, tests) and add an **MLIR integration layer** so that
MLIR dialects can use it:

* **ABITypeMapper**: maps ``mlir::Type`` to ``abi::Type*``, analogous to
  QualTypeMapper for Clang.
* **MLIR ABI lowering pass**: uses the library's ``ABIInfo`` for classification,
  then performs dialect-specific rewriting via ``ABIRewriteContext`` for CIR,
  FIR, and other dialects.

The CIR incubator serves as a **reference only** (e.g. for AArch64 algorithms).
We do not upstream the incubator's CIR-specific ABI implementation as the
long-term solution; we port useful algorithms into the ABI library where
appropriate.

Requirements for MLIR Dialects
------------------------------

CIR needs to lower C/C++ calling conventions correctly, with initial support for
x86_64 and AArch64 targets.  It must handle structs, unions, and complex types,
as well as support instance methods and virtual calls.  FIR's initial need is
**cdecl for calling C from Fortran** (C interop); that is in scope.
Fortran-specific ABI semantics (e.g.  CHARACTER hidden length parameters, array
descriptors) are out of initial scope; full Fortran ABI lowering is a broader
goal.  Both dialects share common requirements: strict target ABI compliance,
efficient lowering with minimal overhead, extensibility for adding new target
architectures, and comprehensive testability and validation capabilities.

Proposed Solution
=================

**Core.** The LLVM ABI library in ``llvm/lib/ABI/`` performs ABI classification
on ``abi::Type*``.  It provides ``ABIInfo`` and target-specific implementations
(x86_64, BPF, and eventually AArch64 and others).  This is the single place
where ABI rules are implemented.

**MLIR side.** To use this library from MLIR dialects we add an integration
layer: (1) **ABITypeMapper** maps ``mlir::Type`` to ``abi::Type*`` (analogous to
QualTypeMapper for Clang).  (2) A **generic ABI lowering pass** invokes the
library's ``ABIInfo`` for classification, then (3) performs **dialect-specific
rewriting** via the ``ABIRewriteContext`` interface—each dialect (CIR, FIR,
etc.) implements only the glue to create its own operations (e.g. ``cir.call``,
``fir.call``).  Classification logic is shared; operation creation is
dialect-specific.

The following diagram shows the layering.  At the top, the ABI library holds
the ABI logic.  In the middle, adapters connect frontends to it: Classic Clang
CodeGen uses QualTypeMapper; MLIR uses ABITypeMapper and the ABI lowering pass.
At the bottom, each dialect implements ``ABIRewriteContext`` only; FIR is shown
as a consumer for cdecl/C interop (e.g. calling C from Fortran).

.. code-block::

    ┌─────────────────────────────────────────────────────────────────┐
    │  LLVM ABI Library (llvm/lib/ABI/)                               │
    │  ABIInfo, abi::Type*, target implementations (X86, AArch64,…)   │
    └─────────────────────────────────────────────────────────────────┘
                                  │
                ┌─────────────────┴─────────────────┐
                │                                   │
                ▼                                   ▼
    ┌───────────────────────┐         ┌───────────────────────────────┐
    │  Classic CodeGen      │         │  MLIR adapter                 │
    │  QualTypeMapper       │         │  ABITypeMapper + ABI pass     │
    └───────────────────────┘         └───────────────────────────────┘
                                                    │
                                   ┌────────────────┼────────────────┐
                                   │                │                │
                                   ▼                ▼                ▼
                             ┌────────────┐   ┌────────────┐   ┌────────────┐
                             │ CIR        │   │ FIR        │   │ Future     │
                             │ ABIRewrite │   │ (cdecl/C   │   │ Dialects   │
                             │ Context    │   │  interop)  │   │            │
                             └────────────┘   └────────────┘   └────────────┘

Design Overview
===============

Architecture Diagram
--------------------

The following diagram shows how the design builds on the ABI library (Section
3).  At the top, the ABI library holds the classification logic.  The middle
layer adapts MLIR to the ABI library: ABITypeMapper converts ``mlir::Type`` to
``abi::Type*``, and the MLIR ABI lowering pass invokes the library's ``ABIInfo``
and uses the classification to drive rewriting.  At the bottom, each dialect
implements only ``ABIRewriteContext`` for operation creation; there is no
separate type abstraction layer in MLIR for classification—that lives in the ABI
library.

.. code-block::

    ┌─────────────────────────────────────────────────────────────────────────┐
    │  LLVM ABI Library (llvm/lib/ABI/) — single source of truth              │
    │  abi::Type*, ABIInfo, target implementations (X86_64, AArch64, …)       │
    │  Input: abi::Type*  →  Output: classification (ABIArgInfo, etc.)        │
    └─────────────────────────────────────────────────────────────────────────┘
                                          │
                                          ▼
    ┌─────────────────────────────────────────────────────────────────────────┐
    │  MLIR adapter                                                           │
    │  ABITypeMapper (mlir::Type → abi::Type*)  +  MLIR ABI lowering pass     │
    │  (1) Map types  (2) Call ABIInfo  (3) Drive rewriting from              │
    │  classification result                                                  │
    └─────────────────────────────────────────────────────────────────────────┘
                                          │
                        ┌─────────────────┼─────────────────┐
                        ▼                 ▼                 ▼
                  ┌────────────┐    ┌────────────┐    ┌────────────┐
                  │ CIR        │    │ FIR        │    │ Future     │
                  │ ABIRewrite │    │ ABIRewrite │    │ Dialects   │
                  │ Context    │    │ Context    │    │            │
                  └────────────┘    └────────────┘    └────────────┘
                  Dialect-specific operation creation only (no type
                  abstraction for classification in MLIR)

ABI Library, Adapter, and Dialect Layers
----------------------------------------

The architecture has three parts.  **The ABI library** (``llvm/lib/ABI/``) is
the single source of truth for ABI classification: it operates on ``abi::Type*``
and produces classification results (e.g.  ABIArgInfo, ABIFunctionInfo).
Target-specific ``ABIInfo`` implementations (X86_64, AArch64, etc.) live there.
The **adapter layer** is MLIR-specific: ABITypeMapper maps ``mlir::Type`` to
``abi::Type*``, and the MLIR ABI lowering pass (1) maps types, (2) calls the
library's ABIInfo, and (3) uses the classification to drive rewriting.  The
**dialect layer** is only ABIRewriteContext: each dialect (CIR, FIR) implements
operation creation (createFunction, createCall, createExtractValue, etc.).
There is no type abstraction layer in MLIR for classification; type queries for
ABI are performed on ``abi::Type*`` inside the ABI library.

Key Components
--------------

The framework is built from the following components.  **The ABI library**
(``llvm/lib/ABI/``) provides the single source of truth for ABI classification:
the ``abi::Type*`` type system, the ``ABIInfo`` base and target-specific
implementations (e.g.  X86_64, AArch64), and the classification result types
(e.g.  ABIArgInfo, ABIFunctionInfo).  **ABITypeMapper** maps ``mlir::Type`` to
``abi::Type*`` so that MLIR dialect types can be classified by the ABI library.
The generic mapper relies on existing MLIR type interfaces (e.g.
``DataLayoutTypeInterface``) for size and alignment, and pattern-matches on
standard type categories (integers, floats, pointers, structs, arrays,
vectors) to build ``abi::Type*``.  Dialects whose types do not conform to
standard MLIR type categories (e.g.  CIR's ``cir::IntType`` is not
``mlir::IntegerType``) may need dialect-aware mapping alongside the generic
mapper to preserve semantics such as signedness, pointer identity, and
record field structure.

The **MLIR ABI lowering pass** orchestrates the flow: it uses ABITypeMapper,
calls the library's ABIInfo, and drives rewriting from the classification
result.  **ABIRewriteContext** is the dialect-specific interface for operation
creation (each dialect implements it to produce e.g.  cir.call, fir.call).  A
**target registry** (or equivalent) is used to select the appropriate ABIInfo
for the compilation target.  There is no ABITypeInterface or separate "ABIInfo
in MLIR"; classification lives entirely in the ABI library.

ABI Lowering Flow: How the Pieces Fit Together
----------------------------------------------

This section describes the end-to-end flow of ABI lowering, showing how all
interfaces and components work together.

Step 1: Function Signature Analysis
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

The ABI lowering pass begins by analyzing the function signature.  Function
operations are identified via MLIR's ``FunctionOpInterface``, which provides
access to the function type, argument types, and return types.  The pass
extracts the parameter types and return type to prepare them for classification.
At this stage, the types are still in their high-level, dialect-specific form
(e.g., ``!cir.struct`` for CIR, or ``!fir.type`` for FIR).  The pass collect
these types into a list that will be fed to the classification logic in the next
step.

.. code-block::

    Input: func @foo(%arg0: !cir.int<u, 32>,
           %arg1: !cir.struct<{!cir.int<u, 64>,
                                !cir.int<u, 64>}>) -> !cir.int<u, 32>

Step 2: Type Mapping via ABITypeMapper
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

For each argument and the return type, the pass maps ``mlir::Type`` to
``abi::Type*`` using ABITypeMapper.  The mapper produces the representation that
the library's ABIInfo expects; optionally, it can map back to MLIR types for
coercion types when needed.

.. code-block:: c++

  // Map dialect types to the library's type system
  ABITypeMapper abiTypeMapper(module.getDataLayout());
  abi::Type *arg0Abi = abiTypeMapper.map(arg0Type);   // i32 -> IntegerType
  abi::Type *arg1Abi = abiTypeMapper.map(arg1Type);   // struct -> RecordType
  abi::Type *retAbi = abiTypeMapper.map(returnType);

**Key Point**: Classification runs in the ABI library on ``abi::Type*``;
ABITypeMapper is the only bridge from dialect types to that representation.

Step 3: ABI Classification
^^^^^^^^^^^^^^^^^^^^^^^^^^

The library's target-specific ``ABIInfo`` (e.g.  X86_64) performs classification
on ``abi::Type*`` and produces the library's classification result
(e.g.  ABIFunctionInfo and ABIArgInfo as defined in ``llvm/lib/ABI/``):

.. code-block:: c++

    // The MLIR ABI lowering pass obtains the ABIInfo from the target
    // registry based on the module's target triple (see Section 5.2).
    llvm::abi::ABIInfo *abiInfo = getABIInfo();  // e.g. X86_64
    llvm::abi::ABIFunctionInfo abiFI;
    abiInfo->computeInfo(abiFI, arg0Abi, arg1Abi, retAbi);
    // For struct<i64,i64> on x86_64: produces Expand (two i64 args)


Output: the library's classification (e.g.  ABIFunctionInfo) for all arguments
and return:
* ``%arg0 (i32)`` → Direct (pass as-is)
* ``%arg1 (struct)`` → Expand (split into two i64 fields)
* Return type → Direct

Step 4: Function Signature Rewriting
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

After the library's classification is complete, the pass rewrites the function
to match the ABI requirements using the dialect's `ABIRewriteContext`.  The
classification result (from the ABI library) describes the lowered signature;
the rewrite context creates the actual dialect operations.  For example, if a
struct is classified as "Expand", the new function signature will have multiple
scalar parameters instead of the single struct parameter.

.. code-block:: c++

    ABIRewriteContext &ctx = getDialectRewriteContext();

    // Create new function with lowered signature
    FunctionType newType = ...; // (i32, i64, i64) -> i32
    Operation *newFunc = ctx.createFunction(loc, "foo", newType);

**Key Point**: The original function had signature ``(i32, struct) -> i32``, but
the ABI-lowered function has signature ``(i32, i64, i64) -> i32`` with the
struct expanded into its constituent fields.

Step 5: Argument Expansion
^^^^^^^^^^^^^^^^^^^^^^^^^^

With the function signature rewritten, the pass updates all call sites to match
the new signature, using the classification from the ABI library to drive
rewriting via ``ABIRewriteContext``.  For arguments classified as "Expand", the
pass breaks down the aggregate into its constituent parts (e.g.  struct into two
i64 values). The rewrite context provides operations to extract fields and
construct the new call with the expanded argument list.

.. code-block:: c++

    // Original call: call @foo(%val0, %structVal)
    // Need to extract struct fields:

    Value field0 = ctx.createExtractValue(loc, structVal, {0}); // extract 1st i64
    Value field1 = ctx.createExtractValue(loc, structVal, {1}); // extract 2nd i64

    // New call with expanded arguments
    ctx.createCall(loc, newFunc, {resultType}, {val0, field0, field1});

**Key Point**: ``ABIRewriteContext`` abstracts the dialect-specific operation
creation, so the lowering logic doesn't need to know about CIR operations.

Step 6: Return Value Handling
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

For functions returning large structs (indirect return):

.. code-block:: c++

    // If return type is classified as Indirect:
    Value sretPtr = ctx.createAlloca(loc, retType, alignment);
    ctx.createCall(loc, func, {}, {sretPtr, ...otherArgs});
    Value result = ctx.createLoad(loc, sretPtr);

Complete Flow Diagram
^^^^^^^^^^^^^^^^^^^^^

The diagram below combines the three-layer architecture (Section 4.1) with the
step-by-step flow, showing which layer owns each step.

.. code-block::

     ┌─────────────────────────────────────────────────────────┐
     │ Input: High-Level Function (CIR/FIR/other dialect)      │
     │   func @foo(%arg0: i32, %arg1: struct<i64,i64>) -> i32  │
     └──────────────────────────┬──────────────────────────────┘
                                │
    ╔═══════════════════════════╪═══════════════════════════════╗
    ║  MLIR Adapter Layer       │                               ║
    ║                           ▼                               ║
    ║  Step 1: Extract types from FunctionOpInterface           ║
    ║            arg0: mlir::Type, arg1: mlir::Type, ret: …     ║
    ║                           │                               ║
    ║                           ▼                               ║
    ║  Step 2: ABITypeMapper    │                               ║
    ║            mlir::Type ──> abi::Type*                      ║
    ║            (uses DataLayoutTypeInterface for size/align)  ║
    ╚═══════════════════════════╪═══════════════════════════════╝
                                │
    ╔═══════════════════════════╪═══════════════════════════════╗
    ║  LLVM ABI Library         │  (llvm/lib/ABI/)              ║
    ║                           ▼                               ║
    ║  Step 3: ABIInfo::computeInfo() on abi::Type*             ║
    ║            Applies target rules (e.g. x86_64 System V)    ║
    ║            Produces: ABIArgInfo per arg/return            ║
    ║              arg0 (i32)   → Direct                        ║
    ║              arg1 (struct)→ Expand (two i64 fields)       ║
    ║              return (i32) → Direct                        ║
    ╚═══════════════════════════╪═══════════════════════════════╝
                                │
    ╔═══════════════════════════╪═══════════════════════════════╗
    ║  Dialect-Specific Layer   │  (ABIRewriteContext)          ║
    ║                           ▼                               ║
    ║  Step 4: Rewrite function signature                       ║
    ║            (i32, struct) -> i32                           ║
    ║            becomes (i32, i64, i64) -> i32                 ║
    ║                           │                               ║
    ║                           ▼                               ║
    ║  Step 5: Rewrite call sites                               ║
    ║            createExtractValue() to expand struct args     ║
    ║            createCall() with lowered arg list             ║
    ║                           │                               ║
    ║                           ▼                               ║
    ║  Step 6: Handle return values                             ║
    ║            Indirect: createAlloca + sret pointer          ║
    ║            Coerced: memory-based reinterpretation         ║
    ╚═══════════════════════════╪═══════════════════════════════╝
                                │
                                ▼
     ┌─────────────────────────────────────────────────────────┐
     │ Output: ABI-Lowered Function                            │
     │   func @foo(%arg0: i32, %arg1: i64, %arg2: i64) -> i32  │
     └─────────────────────────────────────────────────────────┘

Key Interactions Between Components
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Classification lives in the ABI library: ``ABIInfo`` operates on ``abi::Type*``
and produces classification results (e.g.  ABIArgInfo, ABIFunctionInfo).  MLIR
types reach the ABI library only via ABITypeMapper, which converts
``mlir::Type`` to ``abi::Type*``.  The lowering pass (1) maps types with
ABITypeMapper, (2) calls the library's ABIInfo to get classification, and (3)
uses that result to drive rewriting through the dialect's ABIRewriteContext.

ABIRewriteContext consumes the classification (e.g.  "Expand" for a struct) and
performs the actual IR changes: createFunction with the lowered signature,
createExtractValue and createCall at call sites.  Each dialect implements
ABIRewriteContext to produce its own operations (e.g.  cir.call, fir.call).
This keeps classification in one place (the ABI library) and limits dialect code
to operation creation.

ABIRewriteContext and Target Registry
=====================================

ABIRewriteContext Interface
---------------------------

ABIRewriteContext is the only dialect-specific layer: CIR and FIR each
implement it to create their own dialect operations (e.g.  cir.call, fir.call).
In a module with mixed dialect content, the pass selects the appropriate
ABIRewriteContext for each function based on the dialect of its operations.
Classification is performed by the library's ABIInfo and produces the library's
result (e.g.  ABIFunctionInfo, ABIArgInfo); ABIRewriteContext consumes that
classification to perform the actual IR rewriting.  ABIRewriteContext is also
responsible for updating ABI-related attributes (e.g.  sret, byval, signext,
zeroext, inreg) on the rewritten function signatures and call sites as indicated
by the classification result.

The interface defines two high-level methods:
``rewriteFunctionDefinition(funcOp, classification, builder)`` rewrites a
function's signature and body (coercing return values, adapting arguments,
handling sret), and ``rewriteCallSite(callOp, classification, builder)``
rewrites a call to match the lowered callee (coercing arguments, handling
coerced returns).  Each method encapsulates the full rewriting logic for its
scope, using the dialect's own builder operations internally
(e.g.  ``cir::CastOp``, ``cir::AllocaOp``, ``cir::StoreOp``).  Each dialect
handles operation creation using its own builder internally.

Each dialect implementing ABI lowering must provide a concrete
``ABIRewriteContext`` subclass.  This is a significant but one-time cost:
CIR implements ``CIRABIRewriteContext``, FIR implements ``FIRABIRewriteContext``,
and any future dialect reuses the shared classification infrastructure by
providing its own context implementation.  The alternative—reimplementing the
entire ABI classification logic per dialect—would require 8,000-15,000 lines per
dialect (the combined size of x86_64 and AArch64 classification code plus all
supporting infrastructure), introduce divergent behavior across dialects, and
create a maintenance burden where ABI bug fixes must be propagated to every
dialect independently.

Target Registry
---------------

We use the library's target selection or registry to obtain the appropriate
ABIInfo for the compilation target (e.g.  X86_64, AArch64).  We do not introduce
a separate MLIR TargetRegistry unless the MLIR ABI pass needs it for pass
options or configuration.  The dependency direction is: the MLIR ABI pass
depends on ``llvm/lib/ABI``; there is no reverse dependency from the ABI library
to MLIR dialects.

CIR Pass Pipeline Position
--------------------------

For the CIR dialect, the calling-convention lowering pass is named
``cir-call-conv-lowering`` and runs late in the CIR-to-LLVM pipeline:

1. ``cir-target-lowering`` legalizes target-specific operations (e.g.
   atomic synchronization scopes).
2. ``cir-cxxabi-lowering`` lowers C++-specific high-level types (member
   pointers, vtable lookups, etc.) to ABI-specific representations.
3. ``cir-call-conv-lowering`` rewrites function signatures and call sites
   to match the target ABI's calling convention rules.

``cir-call-conv-lowering`` requires a ``dlti.dl_spec`` attribute on the
module so it can query type sizes and alignments through MLIR's
``DataLayout``.  When the attribute is missing, the pass emits a
diagnostic and fails rather than silently using a default layout.

The pass takes one of two driver modes via pass options:

- ``target=<name>`` selects a real ABI target.  The first supported value
  is ``test`` (the MLIR test target in ``mlir/lib/ABI/Targets/Test/``,
  used for testing the rewriter without depending on the in-progress
  LLVM ABI library targets).  Real targets (``x86_64``, ``aarch64``,
  ...) will be added as the LLVM ABI library ships them.
- ``classification-attr=<name>`` reads a pre-built ``FunctionClassifica
  tion`` from a ``DictionaryAttr`` named ``<name>`` on each ``cir.func``
  and rewrites accordingly.  This driver is for tests that need to
  exercise rewriter behavior against arbitrary classifications without
  routing through any real classifier.

Exactly one of the two options must be set.

Open Questions
==============

The following items are open for discussion.  This section may be revised,
shortened, or removed before final merge.

How to Handle clang::TargetInfo Dependency in MLIR?
---------------------------------------------------

The CIR incubator currently uses ``clang::TargetInfo`` to query target-specific
properties needed for ABI decisions, such as pointer width, alignment,
endianness, and calling convention availability.  Moving this functionality to
MLIR dialect-agnostic infrastructure raises an architectural question: should
MLIR code depend on a Clang library, or should it use MLIR-based mechanisms?

Three approaches are under consideration.

1. Continue using ``clang::TargetInfo`` directly, accepting an MLIR→Clang
   dependency for this target-specific infrastructure.  This approach requires
   no additional implementation since it already works in the CIR incubator,
   and ``clang::TargetInfo`` provides comprehensive, battle-tested coverage of
   all target properties.  However, it creates a dependency relationship that
   may violate MLIR's architectural principle of being a peer to Clang rather
   than dependent on it.
2. Combine ``llvm::Triple`` with MLIR's ``DataLayoutInterface``, supplemented by
   module-level attributes for ABI-specific properties not covered by the data
   layout.  This approach maintains clean layering with no Clang dependency and
   follows MLIR patterns, but requires defining approximately 10-15 additional
   attributes and some upfront design work.
3. Create a new ``mlir::target::TargetInfo`` abstraction with minimal methods
   tailored specifically for ABI needs (approximately 15-20 methods).  This
   provides clean layering without Clang dependency but requires implementing
   and maintaining target-specific code that duplicates some knowledge from
   ``clang::TargetInfo``.

Option 2 is recommended as the preferred approach.  It maintains MLIR's
independence from Clang, which is important for MLIR's mission to be reusable by
non-Clang frontends like Rust, Julia, and Swift.  Target information is input
metadata rather than an output format, so it should be expressible through
MLIR's existing mechanisms rather than requiring external dependencies.  Option
3 serves as an acceptable fallback if Option 2 proves insufficient during
prototyping, while Option 1 is not recommended due to the architectural concerns
around MLIR depending on Clang.

Scope: C Calling Convention vs.  Arbitrary Calling Conventions
--------------------------------------------------------------

This design focuses on the **C calling convention layer** (e.g. cdecl, System V,
AAPCS).  C++ ABI concerns such as non-trivial copy constructors or destructors
are largely handled elsewhere in the compilation pipeline; the ABI library and
MLIR integration layer address how arguments and return values are passed at the
C ABI boundary.  An open question is whether the design should remain explicitly
scoped to C calling conventions only, or be general enough to support arbitrary
calling conventions (e.g. vectorcall, preserve_most) via extensible interfaces.
Clarifying this scope will guide the design of the LLVM ABI library integration
and the MLIR pass.
