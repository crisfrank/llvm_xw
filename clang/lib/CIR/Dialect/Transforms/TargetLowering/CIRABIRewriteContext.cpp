//===- CIRABIRewriteContext.cpp - CIR ABI rewrite context ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CIRABIRewriteContext.h"
#include "mlir/IR/Builders.h"
#include "clang/CIR/Dialect/IR/CIRTypes.h"

using namespace cir;
using namespace mlir;
using namespace mlir::abi;

namespace {

bool needsRewrite(const FunctionClassification &fc) {
  // Direct without coercion is a true pass-through; any other kind (or a
  // coerced Direct) means the rewriter must touch the IR.  Extend is
  // technically attribute-only at the IR level but still counts because the
  // attribute attachment changes observable behavior.
  if (fc.returnInfo.kind != ArgKind::Direct || fc.returnInfo.coercedType)
    return true;
  for (const ArgClassification &ac : fc.argInfos)
    if (ac.kind != ArgKind::Direct || ac.coercedType)
      return true;
  return false;
}

SmallVector<unsigned> ignoredArgIndices(const FunctionClassification &fc) {
  SmallVector<unsigned> v;
  for (auto [idx, ac] : llvm::enumerate(fc.argInfos))
    if (ac.kind == ArgKind::Ignore)
      v.push_back(idx);
  return v;
}

LogicalResult buildNewArgTypes(ArrayRef<Type> oldArgTypes,
                               const FunctionClassification &fc,
                               SmallVectorImpl<Type> &newArgTypes,
                               function_ref<InFlightDiagnostic()> emitError) {
  newArgTypes.reserve(oldArgTypes.size());
  for (auto [idx, ac] : llvm::enumerate(fc.argInfos)) {
    Type origTy = oldArgTypes[idx];
    switch (ac.kind) {
    case ArgKind::Direct:
      // Direct with a coerced type means the wire signature uses the
      // coerced type; the body still expects origTy and we'll insert a
      // reinterpret/coercion at the entry block.  Direct without a
      // coerced type is a true pass-through.
      newArgTypes.push_back(ac.coercedType ? ac.coercedType : origTy);
      break;
    case ArgKind::Ignore:
      break;
    case ArgKind::Expand:
      newArgTypes.push_back(origTy);
      break;
    case ArgKind::Extend:
      // Extend keeps the original (narrow) type in the signature; the
      // sign/zero extension is communicated to LLVM via the llvm.signext /
      // llvm.zeroext arg attribute, attached separately below.  Any
      // coercedType the classifier set on the Extend ArgClassification is
      // informational (typically the register-width type the value gets
      // extended to in registers) but does not change the CIR signature.
      newArgTypes.push_back(origTy);
      break;
    case ArgKind::Indirect:
      emitError() << "Indirect at arg " << idx
                  << " not yet implemented in CallConvLowering";
      return failure();
    }
  }
  return success();
}

Type computeNewReturnType(Type origRetTy, const ArgClassification &retInfo,
                          MLIRContext *ctx,
                          function_ref<InFlightDiagnostic()> emitError) {
  switch (retInfo.kind) {
  case ArgKind::Direct:
    // Direct return with a coerced type uses the coerced type on the wire;
    // the rewriter inserts a coercion before each cir.return.
    return retInfo.coercedType ? retInfo.coercedType : origRetTy;
  case ArgKind::Ignore:
    return cir::VoidType::get(ctx);
  case ArgKind::Expand:
    return origRetTy;
  case ArgKind::Extend:
    // Same convention as Extend args: keep the original return type in the
    // signature; the sign/zero extension is communicated via the
    // llvm.signext / llvm.zeroext res attribute attached separately below.
    return origRetTy;
  case ArgKind::Indirect:
    emitError() << "Indirect return (sret) not yet implemented in "
                << "CallConvLowering";
    return nullptr;
  }
  llvm_unreachable("all ArgKind cases handled");
}

/// Build an updated arg_attrs ArrayAttr that drops Ignore'd args and adds
/// llvm.signext / llvm.zeroext on Extend args.  Preserves any existing arg
/// attributes on retained arg slots.
ArrayAttr updateArgAttrs(MLIRContext *ctx, unsigned numNewArgs,
                         ArrayAttr existingArgAttrs,
                         const FunctionClassification &fc) {
  SmallVector<Attribute> newArgAttrs(numNewArgs, DictionaryAttr::get(ctx));

  // Step 1: copy existing arg attrs over to their new positions, skipping
  // Ignore'd args.
  if (existingArgAttrs) {
    unsigned newIdx = 0;
    for (unsigned oldIdx = 0; oldIdx < existingArgAttrs.size(); ++oldIdx) {
      if (oldIdx < fc.argInfos.size() &&
          fc.argInfos[oldIdx].kind == ArgKind::Ignore)
        continue;
      if (newIdx < numNewArgs)
        newArgAttrs[newIdx] = existingArgAttrs[oldIdx];
      ++newIdx;
    }
  }

  // Step 2: layer llvm.signext / llvm.zeroext onto each Extend arg.  The new
  // arg index for Extend at original index `oldIdx` is `oldIdx` minus the
  // number of Ignore'd args that came before it.
  unsigned newIdx = 0;
  for (auto [oldIdx, ac] : llvm::enumerate(fc.argInfos)) {
    if (ac.kind == ArgKind::Ignore)
      continue;
    if (ac.kind == ArgKind::Extend && newIdx < numNewArgs) {
      auto existing = cast<DictionaryAttr>(newArgAttrs[newIdx]);
      SmallVector<NamedAttribute> attrs(existing.begin(), existing.end());
      StringRef attrName = ac.signExtend ? "llvm.signext" : "llvm.zeroext";
      attrs.push_back(
          NamedAttribute(StringAttr::get(ctx, attrName), UnitAttr::get(ctx)));
      newArgAttrs[newIdx] = DictionaryAttr::get(ctx, attrs);
    }
    ++newIdx;
  }

  return ArrayAttr::get(ctx, newArgAttrs);
}

/// Build an updated res_attrs ArrayAttr (single entry, since CIR funcs have
/// at most one result) that adds llvm.signext / llvm.zeroext on an Extend
/// return.  Preserves any existing res attributes.
ArrayAttr updateResAttrs(MLIRContext *ctx, ArrayAttr existingResAttrs,
                         const ArgClassification &retInfo) {
  if (retInfo.kind != ArgKind::Extend)
    return existingResAttrs;

  SmallVector<NamedAttribute> attrs;
  if (existingResAttrs && existingResAttrs.size() > 0)
    for (NamedAttribute na : cast<DictionaryAttr>(existingResAttrs[0]))
      attrs.push_back(na);
  StringRef attrName = retInfo.signExtend ? "llvm.signext" : "llvm.zeroext";
  attrs.push_back(
      NamedAttribute(StringAttr::get(ctx, attrName), UnitAttr::get(ctx)));
  return ArrayAttr::get(ctx, {DictionaryAttr::get(ctx, attrs)});
}

/// Coerce \p src to type \p dstTy at the current builder insertion point.
///
/// Three strategies, in order of preference:
///   - If src and dst are the same type, return src unchanged and leave
///     \p createdOps empty.
///   - If both are non-aggregate same-bit-width values that just differ in
///     vector-vs-scalar shape (e.g. !cir.vector<2 x !cir.float> ↔
///     !cir.complex<!cir.float>), use cir.reinterpret_cast which is free at
///     the IR level.
///   - Otherwise go through memory: allocate a slot of the source type
///     (using max(srcAlign, dstAlign) for the alloca alignment), store
///     the source, bitcast the pointer to the destination type, load the
///     destination type back.
///
/// The temporary alloca is placed at the start of the enclosing function's
/// entry block so that it composes correctly with the HoistAllocas pass
/// regardless of pipeline ordering.
///
/// Any operations the helper creates are appended to \p createdOps so the
/// caller can pass them to replaceAllUsesExcept and avoid clobbering the
/// store's value operand when later rewiring the source value.
Value emitCoercion(OpBuilder &rewriter, Location loc, Type dstTy, Value src,
                   FunctionOpInterface funcOp, const DataLayout &dl,
                   SmallPtrSetImpl<Operation *> &createdOps) {
  Type srcTy = src.getType();
  if (srcTy == dstTy)
    return src;

  // Reinterpret path: same total bit width, neither side is a record, and
  // the shapes differ only in vector-vs-non-vector.  Going through memory
  // is wasteful for these — they have the same in-register representation.
  bool isAggregate = isa<cir::RecordType>(srcTy) || isa<cir::RecordType>(dstTy);
  bool vectorMismatch =
      isa<cir::VectorType>(srcTy) != isa<cir::VectorType>(dstTy);
  if (!isAggregate && vectorMismatch &&
      dl.getTypeSizeInBits(srcTy) == dl.getTypeSizeInBits(dstTy)) {
    auto reinterpret =
        cir::ReinterpretCastOp::create(rewriter, loc, dstTy, src);
    createdOps.insert(reinterpret);
    return reinterpret;
  }

  // Memory path: alloca + store + ptr-cast + load.  The alloca goes in the
  // entry block (Andy's review comment #3 on the original PR), with
  // alignment = max(srcAlign, dstAlign) to satisfy both the store and the
  // load (review comment #1).
  uint64_t srcAlign = dl.getTypeABIAlignment(srcTy);
  uint64_t dstAlign = dl.getTypeABIAlignment(dstTy);
  uint64_t allocaAlign = std::max(srcAlign, dstAlign);

  auto srcPtrTy = cir::PointerType::get(srcTy);
  auto dstPtrTy = cir::PointerType::get(dstTy);

  cir::AllocaOp alloca;
  {
    OpBuilder::InsertionGuard guard(rewriter);
    Block &entry = funcOp->getRegion(0).front();
    rewriter.setInsertionPointToStart(&entry);
    alloca = cir::AllocaOp::create(rewriter, loc, srcPtrTy, srcTy,
                                   rewriter.getStringAttr("coerce"),
                                   rewriter.getI64IntegerAttr(allocaAlign));
  }
  createdOps.insert(alloca);

  auto store = cir::StoreOp::create(rewriter, loc, src, alloca,
                                    /*isVolatile=*/UnitAttr(),
                                    /*alignment=*/IntegerAttr(),
                                    /*sync_scope=*/cir::SyncScopeKindAttr(),
                                    /*mem_order=*/cir::MemOrderAttr());
  createdOps.insert(store);

  auto ptrCast = cir::CastOp::create(rewriter, loc, dstPtrTy,
                                     cir::CastKind::bitcast, alloca);
  createdOps.insert(ptrCast);

  auto load = cir::LoadOp::create(rewriter, loc, dstTy, ptrCast,
                                  /*isDeref=*/UnitAttr(),
                                  /*isVolatile=*/UnitAttr(),
                                  /*alignment=*/IntegerAttr(),
                                  /*sync_scope=*/cir::SyncScopeKindAttr(),
                                  /*mem_order=*/cir::MemOrderAttr());
  createdOps.insert(load);
  return load;
}

/// Convenience overload for callers that don't need the createdOps set
/// (e.g. call-site coercion where we don't replaceAllUsesExcept).
Value emitCoercion(OpBuilder &rewriter, Location loc, Type dstTy, Value src,
                   FunctionOpInterface funcOp, const DataLayout &dl) {
  SmallPtrSet<Operation *, 4> ignored;
  return emitCoercion(rewriter, loc, dstTy, src, funcOp, dl, ignored);
}

/// Insert coercion before each cir.return so the returned value matches the
/// new (coerced) return type.
void insertReturnCoercion(FunctionOpInterface funcOp, Type origRetTy,
                          Type coercedRetTy, OpBuilder &rewriter,
                          const DataLayout &dl) {
  SmallVector<cir::ReturnOp> returns;
  funcOp.walk([&](cir::ReturnOp r) { returns.push_back(r); });
  for (cir::ReturnOp r : returns) {
    if (r.getInput().empty())
      continue;
    Value origVal = r.getInput()[0];
    if (origVal.getType() == coercedRetTy)
      continue;
    rewriter.setInsertionPoint(r);
    Value coerced =
        emitCoercion(rewriter, r.getLoc(), coercedRetTy, origVal, funcOp, dl);
    r->setOperand(0, coerced);
  }
}

/// For each Direct arg with a coerced type, change the block argument's type
/// to the coerced type and insert a coercion at function entry that maps it
/// back to the original type for body uses.
void insertArgCoercion(FunctionOpInterface funcOp,
                       const FunctionClassification &fc, OpBuilder &rewriter,
                       const DataLayout &dl) {
  Region &body = funcOp->getRegion(0);
  if (body.empty())
    return;
  Block &entry = body.front();

  for (auto [idx, ac] : llvm::enumerate(fc.argInfos)) {
    if (ac.kind != ArgKind::Direct || !ac.coercedType)
      continue;
    if (idx >= entry.getNumArguments())
      continue;

    BlockArgument blockArg = entry.getArgument(idx);
    Type oldArgTy = blockArg.getType();
    Type newArgTy = ac.coercedType;
    if (oldArgTy == newArgTy)
      continue;

    blockArg.setType(newArgTy);

    rewriter.setInsertionPointToStart(&entry);
    SmallPtrSet<Operation *, 4> coercionOps;
    Value adapted = emitCoercion(rewriter, funcOp.getLoc(), oldArgTy, blockArg,
                                 funcOp, dl, coercionOps);

    // Replace blockArg uses with the adapted value, except inside the helper
    // ops we just created.  This is critical: the StoreOp's value operand is
    // blockArg, and if we naively replaceAllUses it gets swapped to adapted
    // (now of the original type != the alloca's pointee type).
    blockArg.replaceAllUsesExcept(adapted, coercionOps);
  }
}

} // namespace

LogicalResult CIRABIRewriteContext::rewriteFunctionDefinition(
    FunctionOpInterface funcOp, const FunctionClassification &fc,
    OpBuilder &rewriter) {
  // Phase 1: in-body coercion only.  Argument-list / return-list shrinking
  // for Ignore'd entries and final signature update happen in
  // finalizeFunctionDefinition AFTER all call sites are rewritten, so that
  // call sites have already stopped passing the to-be-dropped arguments
  // (otherwise we would synthesize dead alloca/load chains for soon-to-be-
  // dropped uses).
  if (!needsRewrite(fc))
    return success();

  // We still need to detect the no-coercion path early so we don't error on
  // unimplemented kinds when there's nothing for us to do.  If
  // computeNewReturnType emits a diagnostic for an unsupported kind, fail.
  ArrayRef<Type> oldArgTypes = funcOp.getArgumentTypes();
  ArrayRef<Type> oldResultTypes = funcOp.getResultTypes();
  MLIRContext *ctx = funcOp->getContext();

  // Validate arg classifications (errors out for unimplemented kinds like
  // Indirect; the resulting newArgTypes is unused in this phase).
  SmallVector<Type> newArgTypes;
  if (failed(buildNewArgTypes(oldArgTypes, fc, newArgTypes,
                              [&]() { return funcOp.emitOpError(); })))
    return failure();

  Type voidTy = cir::VoidType::get(ctx);
  Type origRetTy = oldResultTypes.empty() ? voidTy : oldResultTypes[0];
  Type newRetTy = computeNewReturnType(origRetTy, fc.returnInfo, ctx,
                                       [&]() { return funcOp.emitOpError(); });
  if (!newRetTy)
    return failure();

  if (!funcOp.isDeclaration()) {
    Region &body = funcOp->getRegion(0);
    if (!body.empty())
      insertArgCoercion(funcOp, fc, rewriter, dl);

    // Direct return with coerced type: insert coercion at every cir.return
    // so the returned value matches the new return type.  Done in phase 1
    // because the operand swap doesn't depend on call sites.
    if (fc.returnInfo.kind == ArgKind::Direct && fc.returnInfo.coercedType &&
        !oldResultTypes.empty() && fc.returnInfo.coercedType != origRetTy)
      insertReturnCoercion(funcOp, origRetTy, fc.returnInfo.coercedType,
                           rewriter, dl);
  }

  return success();
}

LogicalResult CIRABIRewriteContext::finalizeFunctionDefinition(
    FunctionOpInterface funcOp, const FunctionClassification &fc,
    OpBuilder &rewriter) {
  if (!needsRewrite(fc))
    return success();

  ArrayRef<Type> oldArgTypes = funcOp.getArgumentTypes();
  ArrayRef<Type> oldResultTypes = funcOp.getResultTypes();
  MLIRContext *ctx = funcOp->getContext();

  SmallVector<Type> newArgTypes;
  if (failed(buildNewArgTypes(oldArgTypes, fc, newArgTypes,
                              [&]() { return funcOp.emitOpError(); })))
    return failure();

  Type voidTy = cir::VoidType::get(ctx);
  Type origRetTy = oldResultTypes.empty() ? voidTy : oldResultTypes[0];
  Type newRetTy = computeNewReturnType(origRetTy, fc.returnInfo, ctx,
                                       [&]() { return funcOp.emitOpError(); });
  if (!newRetTy)
    return failure();
  SmallVector<Type> newResultTypes = {newRetTy};

  if (!funcOp.isDeclaration()) {
    Region &body = funcOp->getRegion(0);
    if (!body.empty()) {
      Block &entry = body.front();
      SmallVector<unsigned> ignored = ignoredArgIndices(fc);
      for (int i = static_cast<int>(ignored.size()) - 1; i >= 0; --i) {
        unsigned blockIdx = ignored[i];
        if (blockIdx >= entry.getNumArguments())
          continue;
        BlockArgument arg = entry.getArgument(blockIdx);
        if (!arg.use_empty()) {
          // Defensive: any non-call use of an Ignore'd arg gets a stub
          // alloca/load chain so the IR stays well-typed.  In practice
          // call sites should be the only users (cir-call-conv-lowering
          // is the only producer of Ignore classifications today) and
          // they'll have already dropped the operand by the time we get
          // here.
          rewriter.setInsertionPointToStart(&entry);
          auto ptrTy = cir::PointerType::get(arg.getType());
          auto alloca = cir::AllocaOp::create(
              rewriter, funcOp.getLoc(), ptrTy, arg.getType(),
              rewriter.getStringAttr("ignored"), rewriter.getI64IntegerAttr(1));
          auto load = cir::LoadOp::create(
              rewriter, funcOp.getLoc(), arg.getType(), alloca, UnitAttr(),
              UnitAttr(), IntegerAttr(), cir::SyncScopeKindAttr(),
              cir::MemOrderAttr());
          arg.replaceAllUsesWith(load);
        }
        entry.eraseArgument(blockIdx);
      }
    }

    if (fc.returnInfo.kind == ArgKind::Ignore && !oldResultTypes.empty()) {
      SmallVector<cir::ReturnOp> returns;
      funcOp.walk([&](cir::ReturnOp r) { returns.push_back(r); });
      for (cir::ReturnOp r : returns) {
        if (r.getNumOperands() == 0)
          continue;
        rewriter.setInsertionPoint(r);
        cir::ReturnOp::create(rewriter, r.getLoc());
        r.erase();
      }
    }
  }

  Type newFnTy = funcOp.cloneTypeWith(newArgTypes, newResultTypes);
  funcOp.setFunctionTypeAttr(TypeAttr::get(newFnTy));

  // Rebuild arg_attrs: drop entries for Ignore'd args, layer
  // llvm.signext / llvm.zeroext onto Extend args, preserve everything else.
  bool needsArgAttrUpdate = !ignoredArgIndices(fc).empty();
  for (const ArgClassification &ac : fc.argInfos)
    if (ac.kind == ArgKind::Extend)
      needsArgAttrUpdate = true;
  if (needsArgAttrUpdate) {
    auto existing = funcOp->getAttrOfType<ArrayAttr>("arg_attrs");
    funcOp->setAttr("arg_attrs",
                    updateArgAttrs(ctx, newArgTypes.size(), existing, fc));
  }

  // Rebuild res_attrs: layer llvm.signext / llvm.zeroext onto an Extend
  // return.
  if (fc.returnInfo.kind == ArgKind::Extend) {
    auto existing = funcOp->getAttrOfType<ArrayAttr>("res_attrs");
    funcOp->setAttr("res_attrs", updateResAttrs(ctx, existing, fc.returnInfo));
  }

  return success();
}

LogicalResult CIRABIRewriteContext::rewriteCallSite(
    Operation *callOp, const FunctionClassification &fc, OpBuilder &rewriter) {
  if (!needsRewrite(fc))
    return success();

  auto call = cast<cir::CallOp>(callOp);

  MLIRContext *ctx = callOp->getContext();
  auto enclosingFunc = call->getParentOfType<FunctionOpInterface>();

  for (auto [idx, ac] : llvm::enumerate(fc.argInfos)) {
    switch (ac.kind) {
    case ArgKind::Direct:
    case ArgKind::Ignore:
    case ArgKind::Expand:
    case ArgKind::Extend:
      // Direct (with or without coercion), Ignore, Expand, and Extend are
      // all handled below.  Extend is attribute-only at the IR level.
      break;
    case ArgKind::Indirect:
      return call.emitOpError() << "Indirect at call-site arg " << idx
                                << " not yet implemented in CallConvLowering";
    }
  }

  rewriter.setInsertionPoint(call);

  SmallVector<Value> newArgs;
  ValueRange argOperands = call.getArgOperands();
  newArgs.reserve(argOperands.size());
  for (auto [idx, ac] : llvm::enumerate(fc.argInfos)) {
    if (idx >= argOperands.size())
      break;
    if (ac.kind == ArgKind::Ignore)
      continue;
    Value arg = argOperands[idx];
    if (ac.kind == ArgKind::Direct && ac.coercedType &&
        arg.getType() != ac.coercedType)
      arg = emitCoercion(rewriter, call.getLoc(), ac.coercedType, arg,
                         enclosingFunc, dl);
    newArgs.push_back(arg);
  }
  for (unsigned i = fc.argInfos.size(); i < argOperands.size(); ++i)
    newArgs.push_back(argOperands[i]);

  bool hasResult = call.getNumResults() > 0;
  Type origRetTy =
      hasResult ? call.getResult().getType() : cir::VoidType::get(ctx);
  Type callRetTy = origRetTy;
  if (fc.returnInfo.kind == ArgKind::Ignore && hasResult)
    callRetTy = cir::VoidType::get(ctx);
  bool returnNeedsCoercion =
      hasResult && fc.returnInfo.kind == ArgKind::Direct &&
      fc.returnInfo.coercedType && fc.returnInfo.coercedType != origRetTy;
  if (returnNeedsCoercion)
    callRetTy = fc.returnInfo.coercedType;

  rewriter.setInsertionPoint(call);
  auto newCall = cir::CallOp::create(rewriter, call.getLoc(),
                                     call.getCalleeAttr(), callRetTy, newArgs);
  for (NamedAttribute attr : call->getAttrs())
    if (!newCall->hasAttr(attr.getName()))
      newCall->setAttr(attr.getName(), attr.getValue());

  // Direct return with coercion: the new call returns the coerced type;
  // emit a coercion back to the original type for the call's existing uses.
  if (returnNeedsCoercion) {
    rewriter.setInsertionPointAfter(newCall);
    Value coercedBack = emitCoercion(rewriter, call.getLoc(), origRetTy,
                                     newCall.getResult(), enclosingFunc, dl);
    call.getResult().replaceAllUsesWith(coercedBack);
  }

  // Layer llvm.signext / llvm.zeroext onto the new call's arg_attrs and
  // res_attrs for Extend args/return.
  bool needsArgAttrUpdate = false;
  for (const ArgClassification &ac : fc.argInfos)
    if (ac.kind == ArgKind::Extend || ac.kind == ArgKind::Ignore) {
      needsArgAttrUpdate = true;
      break;
    }
  if (needsArgAttrUpdate) {
    auto existing = call->getAttrOfType<ArrayAttr>("arg_attrs");
    newCall->setAttr("arg_attrs",
                     updateArgAttrs(ctx, newArgs.size(), existing, fc));
  }
  if (fc.returnInfo.kind == ArgKind::Extend) {
    auto existing = call->getAttrOfType<ArrayAttr>("res_attrs");
    newCall->setAttr("res_attrs", updateResAttrs(ctx, existing, fc.returnInfo));
  }

  if (hasResult && fc.returnInfo.kind == ArgKind::Ignore) {
    if (!call.getResult().use_empty()) {
      rewriter.setInsertionPointAfter(newCall);
      auto ptrTy = cir::PointerType::get(origRetTy);
      auto alloca = cir::AllocaOp::create(
          rewriter, call.getLoc(), ptrTy, origRetTy,
          rewriter.getStringAttr("ignored"), rewriter.getI64IntegerAttr(1));
      auto load = cir::LoadOp::create(
          rewriter, call.getLoc(), origRetTy, alloca, UnitAttr(), UnitAttr(),
          IntegerAttr(), cir::SyncScopeKindAttr(), cir::MemOrderAttr());
      call.getResult().replaceAllUsesWith(load);
    }
  } else if (hasResult && !returnNeedsCoercion) {
    // returnNeedsCoercion already wired up the coerced result above.
    call.getResult().replaceAllUsesWith(newCall.getResult());
  }

  call->erase();
  return success();
}
