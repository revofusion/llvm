//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CIRGenBuilder.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "clang/CIR/MissingFeatures.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/TypeSwitch.h"

using namespace clang::CIRGen;

mlir::Value CIRGenBuilderTy::maybeBuildArrayDecay(mlir::Location loc,
                                                  mlir::Value arrayPtr,
                                                  mlir::Type eltTy) {
  const auto arrayPtrTy = mlir::cast<cir::PointerType>(arrayPtr.getType());
  const auto arrayTy = mlir::dyn_cast<cir::ArrayType>(arrayPtrTy.getPointee());

  if (arrayTy) {
    const cir::PointerType flatPtrTy =
        getPointerTo(arrayTy.getElementType(), arrayPtrTy.getAddrSpace());
    return cir::CastOp::create(*this, loc, flatPtrTy,
                               cir::CastKind::array_to_ptrdecay, arrayPtr);
  }

  assert(arrayPtrTy.getPointee() == eltTy &&
         "flat pointee type must match original array element type");
  return arrayPtr;
}

mlir::Value CIRGenBuilderTy::getArrayElement(mlir::Location arrayLocBegin,
                                             mlir::Location arrayLocEnd,
                                             mlir::Value arrayPtr,
                                             mlir::Type eltTy, mlir::Value idx,
                                             bool shouldDecay) {
  auto arrayPtrTy = mlir::dyn_cast<cir::PointerType>(arrayPtr.getType());
  assert(arrayPtrTy && "expected pointer type");
  // If the array pointer is not decayed, emit a GetElementOp.
  auto arrayTy = mlir::dyn_cast<cir::ArrayType>(arrayPtrTy.getPointee());

  assert(mlir::isa<cir::IntType>(idx.getType()) &&
         cir::isValidFundamentalIntWidth(
             mlir::cast<cir::IntType>(idx.getType()).getWidth()));

  if (shouldDecay && arrayTy && arrayTy == eltTy) {
    auto eltPtrTy =
        getPointerTo(arrayTy.getElementType(), arrayPtrTy.getAddrSpace());
    return cir::GetElementOp::create(*this, arrayLocEnd, eltPtrTy, arrayPtr,
                                     idx);
  }

  // If we don't have sufficient type information, emit a PtrStrideOp.
  mlir::Value basePtr = arrayPtr;
  if (shouldDecay)
    basePtr = maybeBuildArrayDecay(arrayLocBegin, arrayPtr, eltTy);
  const mlir::Type flatPtrTy = basePtr.getType();
  return cir::PtrStrideOp::create(*this, arrayLocEnd, flatPtrTy, basePtr, idx);
}

cir::ConstantOp CIRGenBuilderTy::getConstInt(mlir::Location loc,
                                             llvm::APSInt intVal) {
  bool isSigned = intVal.isSigned();
  unsigned width = intVal.getBitWidth();
  cir::IntType t = isSigned ? getSIntNTy(width) : getUIntNTy(width);
  return getConstInt(loc, t,
                     isSigned ? intVal.getSExtValue() : intVal.getZExtValue());
}

cir::ConstantOp CIRGenBuilderTy::getConstInt(mlir::Location loc,
                                             llvm::APInt intVal,
                                             bool isUnsigned) {
  return getConstInt(loc, llvm::APSInt(intVal, isUnsigned));
}

cir::ConstantOp CIRGenBuilderTy::getConstInt(mlir::Location loc, mlir::Type t,
                                             uint64_t c) {
  assert(mlir::isa<cir::IntType>(t) && "expected cir::IntType");
  return cir::ConstantOp::create(*this, loc, cir::IntAttr::get(t, c));
}

cir::ConstantOp
clang::CIRGen::CIRGenBuilderTy::getConstFP(mlir::Location loc, mlir::Type t,
                                           llvm::APFloat fpVal) {
  assert(mlir::isa<cir::FPTypeInterface>(t) && "expected floating point type");
  return cir::ConstantOp::create(*this, loc, cir::FPAttr::get(t, fpVal));
}

int64_t CIRGenBuilderTy::computeGlobalViewIndicesFromFlatOffset(
    int64_t offset, mlir::Type ty, cir::CIRDataLayout layout,
    llvm::SmallVectorImpl<int64_t> &indices) {
  // Moves offset by whole elements. The division rounds down: a negative offset
  // gives a negative index and a rest that isn't negative. Without an index of
  // 29 bits, which is what MLIR takes for a constant one, nothing changes.
  auto indexElements = [&](mlir::Type eltTy) {
    int64_t eltSize = layout.getTypeAllocSize(eltTy).getFixedValue();
    if (eltSize == 0)
      return false;
    int64_t index = llvm::divideFloorSigned(offset, eltSize);
    if (!llvm::isInt<mlir::LLVM::kGEPConstantBitWidth>(index))
      return false;
    indices.push_back(index);
    offset -= index * eltSize;
    return true;
  };

  while (offset) {
    if (auto arrayTy = mlir::dyn_cast<cir::ArrayType>(ty)) {
      ty = arrayTy.getElementType();
      if (!indexElements(ty))
        return offset;
    } else if (auto recordTy = mlir::dyn_cast<cir::RecordType>(ty);
               recordTy && !recordTy.isUnion()) {
      ArrayRef<mlir::Type> elts = recordTy.getMembers();
      // Padding, the end of the record and everything outside have no member.
      size_t i = 0;
      int64_t pos = 0;
      for (int64_t end = 0; i < elts.size(); ++i) {
        // This is RecordType::getElementOffset, but in one pass.
        uint64_t align = recordTy.getPacked()
                             ? 1
                             : layout.layout.getTypeABIAlignment(elts[i]);
        pos = llvm::alignTo(end, align);
        end = pos + layout.layout.getTypeSize(elts[i]).getFixedValue();
        if (offset >= pos && offset < end)
          break;
      }
      if (i == elts.size())
        return offset;
      indices.push_back(i);
      offset -= pos;
      ty = elts[i];
    } else {
      // Members of a union all start at its first byte, and the lowering to
      // LLVM keeps only one of them, so an index wouldn't help there.
      // An integer only has an index for arithmetic on the whole global.
      if (mlir::isa<cir::IntType>(ty) && indices.empty())
        indexElements(ty);
      return offset;
    }
  }
  return 0;
}

uint64_t CIRGenBuilderTy::computeOffsetFromGlobalViewIndices(
    const cir::CIRDataLayout &layout, mlir::Type ty,
    llvm::ArrayRef<int64_t> indices) {
  int64_t offset = 0;
  for (int64_t idx : indices) {
    if (auto recordTy = dyn_cast<cir::RecordType>(ty)) {
      offset += recordTy.getElementOffset(layout.layout, idx);
      assert(idx < (int64_t)recordTy.getMembers().size());
      ty = recordTy.getMembers()[idx];
    } else if (auto arrayTy = dyn_cast<cir::ArrayType>(ty)) {
      ty = arrayTy.getElementType();
      offset += layout.getTypeAllocSize(ty) * idx;
    } else if (mlir::isa<cir::IntType>(ty)) {
      // Integer element type: the index is a flat element count.
      offset += (int64_t)layout.getTypeAllocSize(ty).getFixedValue() * idx;
    } else {
      llvm_unreachable("unexpected type");
    }
  }
  return offset;
}

cir::RecordType clang::CIRGen::CIRGenBuilderTy::getCompleteRecordType(
    mlir::ArrayAttr fields, bool packed, bool padded, llvm::StringRef name) {
  assert(!cir::MissingFeatures::astRecordDeclAttr());
  llvm::SmallVector<mlir::Type> members;
  members.reserve(fields.size());
  llvm::transform(fields, std::back_inserter(members),
                  [](mlir::Attribute attr) {
                    return mlir::cast<mlir::TypedAttr>(attr).getType();
                  });

  if (name.empty())
    return getAnonRecordTy(members, packed, padded);

  return getCompleteNamedRecordType(members, packed, padded, name);
}

mlir::Attribute clang::CIRGen::CIRGenBuilderTy::getConstRecordOrZeroAttr(
    mlir::ArrayAttr arrayAttr, bool packed, bool padded, mlir::Type type) {
  auto recordTy = mlir::cast_or_null<cir::RecordType>(type);

  // Record type not specified: create anon record type from members.
  if (!recordTy) {
    recordTy = getCompleteRecordType(arrayAttr, packed, padded);
  }

  // Return zero or anonymous constant record.
  const bool isZero = llvm::all_of(
      arrayAttr, [&](mlir::Attribute a) { return isNullValue(a); });
  if (isZero)
    return cir::ZeroAttr::get(recordTy);
  return cir::ConstRecordAttr::get(recordTy, arrayAttr);
}

// This can't be defined in Address.h because that file is included by
// CIRGenBuilder.h
Address Address::withElementType(CIRGenBuilderTy &builder,
                                 mlir::Type elemTy) const {
  assert(!cir::MissingFeatures::addressOffset());
  assert(!cir::MissingFeatures::addressIsKnownNonNull());
  assert(!cir::MissingFeatures::addressPointerAuthInfo());

  return Address(builder.createPtrBitcast(getBasePointer(), elemTy), elemTy,
                 getAlignment());
}
