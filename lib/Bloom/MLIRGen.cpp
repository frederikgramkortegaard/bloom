#include "Bloom/MLIRGen.h"
#include "Bloom/Parser/grammar.hpp"

#include <cassert>

#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include <charconv>
#include <iostream>

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/Linalg/IR/Linalg.h"
#include "mlir/Dialect/Math/IR/Math.h"
#include "mlir/Dialect/SCF/IR/SCF.h"
#include "mlir/Dialect/Tensor/IR/Tensor.h"
#include "llvm/ADT/ScopedHashTable.h"
#include "llvm/ADT/StringRef.h"

namespace bloom::gen {
namespace {

struct Context {
  mlir::OpBuilder builder;
  llvm::ScopedHashTable<llvm::StringRef, mlir::Value> symbols;
  mlir::ModuleOp module;
  llvm::StringMap<mlir::func::FuncOp> functionMap;
  mlir::func::FuncOp currentFunc;

  explicit Context(mlir::MLIRContext &ctx) : builder(&ctx) {}
};
using node = tao::pegtl::parse_tree::node;
mlir::LogicalResult genBlock(Context &ctx, const node &n);

bool isInteger(std::string_view s) {
  int64_t val;
  auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val);
  return ec == std::errc{} && ptr == s.data() + s.size();
}

mlir::Type genType(Context &ctx, const node &n) {

  if (n.is_type<bloom::parser::scalar_type>()) {
    auto c = n.string_view();
    if (c == "f16") {
      return ctx.builder.getF16Type();
    }
    if (c == "f32") {
      return ctx.builder.getF32Type();
    }
    if (c == "f64") {
      return ctx.builder.getF64Type();
    }
    if (c == "i8") {
      return ctx.builder.getI8Type();
    }
    if (c == "i16") {
      return ctx.builder.getI16Type();
    }
    if (c == "i32") {
      return ctx.builder.getI32Type();
    }
    if (c == "i64") {
      return ctx.builder.getI64Type();
    }
  }

  if (n.is_type<bloom::parser::tensor_type>()) {

    auto elemType = genType(ctx, *n.children[0]);

    llvm::SmallVector<int64_t> shape;
    for (size_t i = 1; i < n.children.size(); ++i) {
      auto &dim = *n.children[i];
      if (dim.is_type<bloom::parser::dynamic_dim>() ||
          !isInteger(dim.string_view())) {
        shape.push_back(mlir::ShapedType::kDynamic);
      } else {
        shape.push_back(std::stoll(std::string(dim.string_view())));
      }
    }

    return mlir::RankedTensorType::get(shape, elemType);
  }

  return nullptr;
}

mlir::Value genExpr(Context &ctx, const node &n) {
  if (n.is_type<bloom::parser::floating>()) {
    auto floatAttr =
        ctx.builder.getF64FloatAttr(std::stod(std::string(n.string_view())));
    return mlir::arith::ConstantOp::create(
        ctx.builder, ctx.builder.getUnknownLoc(), floatAttr);
  }
  if (n.is_type<bloom::parser::integer>()) {
    // Note that I64 here is not Signed Integer like in most concetions, that
    // would be SI vs US here, I is a 'signless' type
    auto intAttr =
        ctx.builder.getI64IntegerAttr(std::stoi(std::string(n.string_view())));
    return mlir::arith::ConstantOp::create(
        ctx.builder, ctx.builder.getUnknownLoc(), intAttr);
  }
  if (n.is_type<bloom::parser::boolean>()) {
    auto boolAttr = ctx.builder.getBoolAttr(
        n.children[0]->is_type<bloom::parser::kw_true>());
    return mlir::arith::ConstantOp::create(
        ctx.builder, ctx.builder.getUnknownLoc(), boolAttr);
  }
  if (n.is_type<bloom::parser::identifier>()) {
    auto name = n.string_view();
    auto value = ctx.symbols.lookup(name);
    if (!value) {
      mlir::emitError(ctx.builder.getUnknownLoc(), "undefined variable");
      return nullptr;
    }
    return value;
  }
  if (n.is_type<bloom::parser::tensor>()) {
    auto loc = ctx.builder.getUnknownLoc();
    llvm::SmallVector<mlir::Value> elements;
    for (auto &child : n.children) {
      auto value = genExpr(ctx, *child);
      if (!value) {
        mlir::emitError(ctx.builder.getUnknownLoc())
            << "error parsing tensor element: " << child->string_view();
        return nullptr;
      }

      elements.push_back(value);
    }

    auto elemType = elements[0].getType();
    auto tensorType =
        mlir::RankedTensorType::get({(int64_t)elements.size()}, elemType);
    return mlir::tensor::FromElementsOp::create(ctx.builder, loc, tensorType,
                                                elements);
  }
  if (n.is_type<bloom::parser::binary_expr>()) {
    auto loc = ctx.builder.getUnknownLoc();

    // Start with first operand
    mlir::Value result = genExpr(ctx, *n.children[0]);
    if (!result)
      return nullptr;

    // Process pairs of (operator, operand)
    for (size_t i = 1; i + 1 < n.children.size(); i += 2) {
      auto op = n.children[i]->string_view();
      mlir::Value rhs = genExpr(ctx, *n.children[i + 1]);
      if (!rhs)
        return nullptr;

      bool isFloat = llvm::isa<mlir::FloatType>(result.getType());

      if (op == "+") {
        if (isFloat)
          result = mlir::arith::AddFOp::create(ctx.builder, loc, result, rhs);
        else
          result = mlir::arith::AddIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "-") {
        if (isFloat)
          result = mlir::arith::SubFOp::create(ctx.builder, loc, result, rhs);
        else
          result = mlir::arith::SubIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "*") {
        if (isFloat)
          result = mlir::arith::MulFOp::create(ctx.builder, loc, result, rhs);
        else
          result = mlir::arith::MulIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "/") {
        if (isFloat)
          result = mlir::arith::DivFOp::create(ctx.builder, loc, result, rhs);
        else
          result = mlir::arith::DivSIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "**") {
        if (isFloat) {
          result = mlir::math::PowFOp::create(ctx.builder, loc, result, rhs);
        } else {
          mlir::emitError(loc, "integer power not supported");
          return nullptr;
        }
      } else if (op == "==") {
        if (isFloat)
          result = mlir::arith::CmpFOp::create(
              ctx.builder, loc, mlir::arith::CmpFPredicate::OEQ, result, rhs);
        else
          result = mlir::arith::CmpIOp::create(
              ctx.builder, loc, mlir::arith::CmpIPredicate::eq, result, rhs);
      } else if (op == "!=") {
        if (isFloat)
          result = mlir::arith::CmpFOp::create(
              ctx.builder, loc, mlir::arith::CmpFPredicate::ONE, result, rhs);
        else
          result = mlir::arith::CmpIOp::create(
              ctx.builder, loc, mlir::arith::CmpIPredicate::ne, result, rhs);
      } else if (op == "<") {
        if (isFloat)
          result = mlir::arith::CmpFOp::create(
              ctx.builder, loc, mlir::arith::CmpFPredicate::OLT, result, rhs);
        else
          result = mlir::arith::CmpIOp::create(
              ctx.builder, loc, mlir::arith::CmpIPredicate::slt, result, rhs);
      } else if (op == "<=") {
        if (isFloat)
          result = mlir::arith::CmpFOp::create(
              ctx.builder, loc, mlir::arith::CmpFPredicate::OLE, result, rhs);
        else
          result = mlir::arith::CmpIOp::create(
              ctx.builder, loc, mlir::arith::CmpIPredicate::sle, result, rhs);
      } else if (op == ">") {
        if (isFloat)
          result = mlir::arith::CmpFOp::create(
              ctx.builder, loc, mlir::arith::CmpFPredicate::OGT, result, rhs);
        else
          result = mlir::arith::CmpIOp::create(
              ctx.builder, loc, mlir::arith::CmpIPredicate::sgt, result, rhs);
      } else if (op == ">=") {
        if (isFloat)
          result = mlir::arith::CmpFOp::create(
              ctx.builder, loc, mlir::arith::CmpFPredicate::OGE, result, rhs);
        else
          result = mlir::arith::CmpIOp::create(
              ctx.builder, loc, mlir::arith::CmpIPredicate::sge, result, rhs);
      } else if (op == "&&") {
        result = mlir::arith::AndIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "||") {
        result = mlir::arith::OrIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "&") {
        result = mlir::arith::AndIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "|") {
        result = mlir::arith::OrIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "^" || op == "^^") {
        result = mlir::arith::XOrIOp::create(ctx.builder, loc, result, rhs);
      } else if (op == "@") {

        auto lhs = genExpr(ctx, *n.children.front());
        auto rhs = genExpr(ctx, *n.children.back());
        auto lhsType = llvm::dyn_cast<mlir::RankedTensorType>(lhs.getType());
        auto rhsType = llvm::dyn_cast<mlir::RankedTensorType>(rhs.getType());
        if (!lhsType || !rhsType) {

          mlir::emitError(loc, "@ requires tensor operands");
          return nullptr;
        }

        int64_t M = lhsType.getDimSize(0);
        int64_t N = lhsType.getDimSize(1);
        auto empty = mlir::tensor::EmptyOp::create(
            ctx.builder, loc, mlir::ArrayRef<int64_t>{M, N},
            lhsType.getElementType());

        auto mm = mlir::linalg::MatmulOp::create(ctx.builder, loc,
                                                 mlir::ValueRange{lhs, rhs},
                                                 mlir::ValueRange{empty});
        return mm.getResult(0);

      } else {
        mlir::emitError(loc) << "unknown binary operator: " << op;
        return nullptr;
      }
    }
    return result;
  }
  if (n.is_type<bloom::parser::unary_expr>()) {

    auto const &op = n.children[0]->string_view();
    auto &expr = *n.children[1];

    auto loc = ctx.builder.getUnknownLoc();
    mlir::Value result = genExpr(ctx, expr);
    if (!result)
      return nullptr;

    if (op[0] == '!') {

      auto oneAttr = ctx.builder.getIntegerAttr(ctx.builder.getI1Type(), 1);
      auto one = mlir::arith::ConstantOp::create(ctx.builder, loc, oneAttr);
      return mlir::arith::XOrIOp::create(ctx.builder, loc, result, one);

    } else if (op[0] == '-') {
      if (llvm::isa<mlir::FloatType>(result.getType())) {
        return mlir::arith::NegFOp::create(ctx.builder, loc, result);
      } else {
        auto zeroAttr = ctx.builder.getIntegerAttr(result.getType(), 0);
        auto zero = mlir::arith::ConstantOp::create(ctx.builder, loc, zeroAttr);
        return mlir::arith::SubIOp::create(ctx.builder, loc, zero, result);
      }
    } else {
      mlir::emitError(loc) << "unknown unary operator: " << op;
      return nullptr;
    }
  }
  if (n.is_type<bloom::parser::call_expr>()) {
    auto loc = ctx.builder.getUnknownLoc();
    auto funcName = n.children[0]->string_view();
    auto func = ctx.functionMap.lookup(funcName);
    if (!func) {
      mlir::emitError(loc) << "function not found: " << funcName;
      return nullptr;
    }
    llvm::SmallVector<mlir::Value> args;
    for (auto it = n.children.begin() + 1; it != n.children.end(); ++it) {
      auto &child = *it;
      auto value = genExpr(ctx, *child);
      if (!value) {

        mlir::emitError(loc) << "not able to fetch function call argument: "
                             << child->string_view();
        return nullptr;
      }

      args.push_back(value);
    }

    auto call = mlir::func::CallOp::create(ctx.builder, loc, func, args);
    if (call.getNumResults() > 0) {
      return call.getResult(0);
    }
    return nullptr;
  }
  if (n.is_type<bloom::parser::index_expr>()) {
    auto loc = ctx.builder.getUnknownLoc();
    auto lhs = genExpr(ctx, *n.children.front());
    if (!lhs) {
      mlir::emitError(loc) << "unable to index into "
                           << n.children.front()->string_view();
      return nullptr;
    }

    llvm::SmallVector<mlir::Value> indices;
    for (auto it = n.children.begin() + 1; it != n.children.end(); ++it) {
      auto &child = *it;
      auto index = genExpr(ctx, *child);
      if (!index) {
        mlir::emitError(loc) << "invalid index expression";
        return nullptr;
      }
      indices.push_back(index);
    }
    // TODO: handle slicing with tensor.extract_slice

    return mlir::tensor::ExtractOp::create(ctx.builder, loc, lhs, indices);
  }

  // Ternary expressions are found by looking at the number of children
  // of an expression since we used fold_one
  if (n.is_type<bloom::parser::expr>()) {
    if (n.children.size() == 2 &&
        n.children[1]->is_type<bloom::parser::ternary_expr>()) {

      auto loc = ctx.builder.getUnknownLoc();
      auto cond = genExpr(ctx, *n.children.front());
      auto &ternary = *n.children[1];
      auto trueVal = genExpr(ctx, *ternary.children.front());
      auto falseVal = genExpr(ctx, *ternary.children.back());

      return mlir::arith::SelectOp::create(ctx.builder, loc, cond, trueVal,
                                           falseVal);
    }

    mlir::emitError(ctx.builder.getUnknownLoc())
        << "unhandled expression type: " << n.type;
    return nullptr;
  }

  return nullptr;
}
mlir::LogicalResult genStatement(Context &ctx, const node &n) {

  if (n.is_type<bloom::parser::assignment>()) {

    auto name = n.children[0]->string_view();
    auto value = genExpr(ctx, *n.children[1]);
    if (!value)
      return mlir::failure();
    ctx.symbols.insert(name, value);
    return mlir::success();
  }
  if (n.is_type<bloom::parser::if_statement>()) {

    auto cond = genExpr(ctx, *n.children.front());
    if (!cond)
      return mlir::failure();
    auto hasElse = n.children.size() == 3;
    auto ifOp =
        mlir::scf::IfOp::create(ctx.builder,

                                ctx.builder.getUnknownLoc(), {}, cond, hasElse);
    ctx.builder.setInsertionPointToStart(&ifOp.getThenRegion().front());

    if (genBlock(ctx, *n.children[1]).failed()) {
      mlir::emitError(ctx.builder.getUnknownLoc(),
                      "failed to generate then block");
      return mlir::failure();
    }
    mlir::scf::YieldOp::create(ctx.builder, ctx.builder.getUnknownLoc());

    if (hasElse) {
      ctx.builder.setInsertionPointToStart(&ifOp.getElseRegion().front());

      if (genBlock(ctx, *n.children[2]).failed()) {
        mlir::emitError(ctx.builder.getUnknownLoc(),
                        "failed to generate else block");
        return mlir::failure();
      }
      mlir::scf::YieldOp::create(ctx.builder, ctx.builder.getUnknownLoc());
    }
    ctx.builder.setInsertionPointAfter(ifOp);

    return mlir::success();
  }
  if (n.is_type<bloom::parser::while_statement>()) {

    auto whileOp = mlir::scf::WhileOp::create(
        ctx.builder, ctx.builder.getUnknownLoc(), {}, {});

    ctx.builder.setInsertionPointToStart(&whileOp.getBefore().front());
    auto cond = genExpr(ctx, *n.children.front());
    if (!cond)
      return mlir::failure();
    mlir::scf::ConditionOp::create(ctx.builder, ctx.builder.getUnknownLoc(),
                                   cond, {});
    ctx.builder.setInsertionPointToStart(&whileOp.getAfter().front());

    if (genBlock(ctx, *n.children.back()).failed()) {
      mlir::emitError(ctx.builder.getUnknownLoc(),
                      "failed to generate After block for while loop");
      return mlir::failure();
    }
    mlir::scf::YieldOp::create(ctx.builder, ctx.builder.getUnknownLoc());

    ctx.builder.setInsertionPointAfter(whileOp);
    return mlir::success();
  }
  if (n.is_type<bloom::parser::for_statement>()) {
    auto loc = ctx.builder.getUnknownLoc();
    auto tensor = genExpr(ctx, *n.children[2]);
    if (!tensor)
      return mlir::failure();
    auto zero = mlir::arith::ConstantIndexOp::create(ctx.builder, loc, 0);
    auto one = mlir::arith::ConstantIndexOp::create(ctx.builder, loc, 1);
    auto size = mlir::tensor::DimOp::create(ctx.builder, loc, tensor, zero);

    auto forOp = mlir::scf::ForOp::create(ctx.builder, loc, zero, size, one);

    auto iv = forOp.getInductionVar();
    ctx.builder.setInsertionPointToStart(forOp.getBody());
    auto elem = mlir::tensor::ExtractOp::create(ctx.builder, loc, tensor, iv);
    ctx.symbols.insert(n.children.front()->string_view(), elem);

    if (genBlock(ctx, *n.children.back()).failed()) {
      mlir::emitError(loc, "failed to generate for loop body");
      return mlir::failure();
    }

    mlir::scf::YieldOp::create(ctx.builder, loc);
    ctx.builder.setInsertionPointAfter(forOp);
    return mlir::success();
  }
  if (n.is_type<bloom::parser::return_statement>()) {

    auto retType = ctx.currentFunc.getResultTypes();
    if (retType.empty()) {

      mlir::func::ReturnOp::create(ctx.builder, ctx.builder.getUnknownLoc(),
                                   mlir::ValueRange{});
    } else {

      auto val = genExpr(ctx, *n.children.front());
      if (!val)
        return mlir::failure();
      mlir::func::ReturnOp::create(ctx.builder, ctx.builder.getUnknownLoc(),
                                   val);
    }

    return mlir::success();
  }
  if (n.is_type<bloom::parser::break_statement>()) {
    mlir::emitError(ctx.builder.getUnknownLoc(), "break not supported");
  }
  if (n.is_type<bloom::parser::continue_statement>()) {
    mlir::emitError(ctx.builder.getUnknownLoc(), "continue not supported");
  }
  if (n.is_type<bloom::parser::import_statement>()) {
    // this is a pre-mlir concern
    return mlir::success();
  }

  // Expression-as-statement (value computed but discarded)
  if (genExpr(ctx, n) != nullptr) {
    return mlir::success();
  }

  mlir::emitError(ctx.builder.getUnknownLoc())
      << "unhandled statement type: " << n.type;
  return mlir::failure();
}
mlir::LogicalResult genBlock(Context &ctx, const node &n) {

  for (auto &c : n.children) {
    if (genStatement(ctx, *c).failed()) {
      return mlir::failure();
    }
  }
  return mlir::success();
}
mlir::func::FuncOp genFunction(Context &ctx, const node &n) {
  // Validate structure
  assert(!n.children.empty());
  assert(n.children.front()->is_type<bloom::parser::identifier>());
  assert(n.children.back()->is_type<bloom::parser::block>());
  mlir::Type retType = nullptr;
  auto &secondLast = n.children[n.children.size() - 2];
  if (secondLast->is_type<bloom::parser::return_type>()) {
    retType = genType(ctx, *secondLast->children[0]);
  }

  llvm::ScopedHashTableScope<llvm::StringRef, mlir::Value> funcScope(
      ctx.symbols);

  // Name
  std::string name = std::string(n.children.front()->string_view());

  // Parameters
  llvm::SmallVector<mlir::Type, 4> argTypes;
  llvm::SmallVector<std::string, 4> argNames;

  for (auto it = n.children.begin() + 1; it != n.children.end() - 1; ++it) {
    auto &child = *it;
    if (child->is_type<bloom::parser::param>()) {
      argNames.push_back((*child->children.front()).string());

      auto paramType = genType(ctx, *child->children.back());
      if (!paramType) {
        mlir::emitError(ctx.builder.getUnknownLoc(), "invalid parameter type");
        return {};
      }

      argTypes.push_back(paramType);
    }
  }

  //
  // Create function
  auto funcType = ctx.builder.getFunctionType(argTypes, {retType});
  auto loc = ctx.builder.getUnknownLoc();
  auto func = mlir::func::FuncOp::create(loc, name, funcType);

  ctx.module.push_back(func);
  ctx.currentFunc = func;

  // Create entry block and add args to symbol table
  mlir::Block *entry = func.addEntryBlock();
  ctx.builder.setInsertionPointToStart(entry);

  for (auto [argName, argValue] : llvm::zip(argNames, entry->getArguments())) {
    ctx.symbols.insert(argName, argValue);
  }

  // Generate block
  auto &block = *n.children.back();
  if (genBlock(ctx, block).failed()) {
    return nullptr;
  }

  return func;
}

} // anonymous namespace

mlir::OwningOpRef<mlir::ModuleOp>
module(mlir::MLIRContext &context, const tao::pegtl::parse_tree::node &root) {

  Context ctx(context);
  ctx.module = mlir::ModuleOp::create(ctx.builder.getUnknownLoc());

  for (auto &child : root.children) {
    if (child->is_type<bloom::parser::function>()) {
      auto func = genFunction(ctx, *child);
      if (!func) {
        return nullptr;
      }
      ctx.functionMap.insert({func.getName(), func});
    }
  }
  return ctx.module;
}
} // namespace bloom::gen
