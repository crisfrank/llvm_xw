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
      if (ac.coercedType) {
        emitError() << "Direct with coerced type at arg " << idx
                    << " not yet implemented in CallConvLowering";
        return failure();
      }
      newArgTypes.push_back(origTy);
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
    if (retInfo.coercedType) {
      emitError() << "Direct return with coerced type not yet implemented "
                  << "in CallConvLowering";
      return nullptr;
    }
    return origRetTy;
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

} // namespace

LogicalResult CIRABIRewriteContext::rewriteFunctionDefinition(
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

  for (auto [idx, ac] : llvm::enumerate(fc.argInfos)) {
    switch (ac.kind) {
    case ArgKind::Direct:
      if (ac.coercedType)
        return call.emitOpError()
               << "Direct with coerced type at call-site arg " << idx
               << " not yet implemented in CallConvLowering";
      break;
    case ArgKind::Ignore:
    case ArgKind::Expand:
    case ArgKind::Extend:
      // Extend at the call site is just an attribute change (llvm.signext /
      // llvm.zeroext on the call's arg_attrs); no IR-level cast.
      break;
    case ArgKind::Indirect:
      return call.emitOpError() << "Indirect at call-site arg " << idx
                                << " not yet implemented in CallConvLowering";
    }
  }

  SmallVector<Value> newArgs;
  ValueRange argOperands = call.getArgOperands();
  newArgs.reserve(argOperands.size());
  for (auto [idx, ac] : llvm::enumerate(fc.argInfos)) {
    if (idx >= argOperands.size())
      break;
    if (ac.kind == ArgKind::Ignore)
      continue;
    newArgs.push_back(argOperands[idx]);
  }
  for (unsigned i = fc.argInfos.size(); i < argOperands.size(); ++i)
    newArgs.push_back(argOperands[i]);

  bool hasResult = call.getNumResults() > 0;
  Type origRetTy =
      hasResult ? call.getResult().getType() : cir::VoidType::get(ctx);
  Type callRetTy = origRetTy;
  if (fc.returnInfo.kind == ArgKind::Ignore && hasResult)
    callRetTy = cir::VoidType::get(ctx);
  if (fc.returnInfo.kind == ArgKind::Direct && fc.returnInfo.coercedType)
    return call.emitOpError() << "Direct return with coerced type at "
                              << "call-site not yet implemented in "
                              << "CallConvLowering";

  rewriter.setInsertionPoint(call);
  auto newCall = cir::CallOp::create(rewriter, call.getLoc(),
                                     call.getCalleeAttr(), callRetTy, newArgs);
  for (NamedAttribute attr : call->getAttrs())
    if (!newCall->hasAttr(attr.getName()))
      newCall->setAttr(attr.getName(), attr.getValue());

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
  } else if (hasResult) {
    call.getResult().replaceAllUsesWith(newCall.getResult());
  }

  call->erase();
  return success();
}
