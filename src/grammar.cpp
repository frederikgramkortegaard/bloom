/**/

#include <iostream>
#include <string>
#include <tao/pegtl/contrib/parse_tree.hpp>
#include <variant>

#include <tao/pegtl.hpp>

namespace pegtl = tao::pegtl;

// Grammar

struct ws : pegtl::star<pegtl::space> {};

struct num
    : pegtl::seq<pegtl::plus<pegtl::digit>,
                 pegtl::opt<pegtl::one<'.'>, pegtl::plus<pegtl::digit>>> {};

struct tensor;
struct tensor : pegtl::seq<pegtl::one<'['>, ws, pegtl::sor<num, tensor>,
                           pegtl::star<pegtl::seq<ws, pegtl::one<','>, ws,
                                                  pegtl::sor<num, tensor>>>,
                           ws, pegtl::one<']'>> {};

struct keyword
    : pegtl::sor<TAO_PEGTL_KEYWORD("define"), TAO_PEGTL_KEYWORD("if"),
                 TAO_PEGTL_KEYWORD("else"), TAO_PEGTL_KEYWORD("while"),
                 TAO_PEGTL_KEYWORD("for"), TAO_PEGTL_KEYWORD("in"),
                 TAO_PEGTL_KEYWORD("break"), TAO_PEGTL_KEYWORD("continue"),
                 TAO_PEGTL_KEYWORD("include"), TAO_PEGTL_KEYWORD("return"),
                 TAO_PEGTL_KEYWORD("true"), TAO_PEGTL_KEYWORD("false"),
                 TAO_PEGTL_KEYWORD("i8"), TAO_PEGTL_KEYWORD("i16"),
                 TAO_PEGTL_KEYWORD("i32"), TAO_PEGTL_KEYWORD("i64"),
                 TAO_PEGTL_KEYWORD("f8"), TAO_PEGTL_KEYWORD("f16"),
                 TAO_PEGTL_KEYWORD("f32"), TAO_PEGTL_KEYWORD("f64"),
                 TAO_PEGTL_KEYWORD("bool")> {};
struct raw_ident
    : pegtl::seq<pegtl::sor<pegtl::alpha, pegtl::one<'_'>>,
                 pegtl::star<pegtl::sor<pegtl::alnum, pegtl::one<'_'>>>> {};
struct identifier : pegtl::minus<raw_ident, keyword> {};

// Boolean literals
struct boolean
    : pegtl::sor<TAO_PEGTL_KEYWORD("true"), TAO_PEGTL_KEYWORD("false")> {};

// Scalar types
struct scalar_type
    : pegtl::sor<TAO_PEGTL_KEYWORD("i8"), TAO_PEGTL_KEYWORD("i16"),
                 TAO_PEGTL_KEYWORD("i32"), TAO_PEGTL_KEYWORD("i64"),
                 TAO_PEGTL_KEYWORD("f8"), TAO_PEGTL_KEYWORD("f16"),
                 TAO_PEGTL_KEYWORD("f32"), TAO_PEGTL_KEYWORD("f64"),
                 TAO_PEGTL_KEYWORD("bool")> {};

// Dimensions: concrete (num), symbolic (identifier), or dynamic (?)
struct dynamic_dim : pegtl::one<'?'> {};
struct dimension : pegtl::sor<dynamic_dim, num, identifier> {};

// Tensor type: scalar_type[dim, dim, ...]
struct tensor_type
    : pegtl::seq<scalar_type, ws, pegtl::one<'['>, ws,
                 pegtl::list<dimension, pegtl::seq<ws, pegtl::one<','>, ws>>,
                 ws, pegtl::one<']'>> {};

// Any type annotation
struct type_annotation : pegtl::sor<tensor_type, scalar_type> {};

struct expr;

// Operators
struct binary_operator
    : pegtl::sor<
          // Multi-char operators
          TAO_PEGTL_STRING("**"), TAO_PEGTL_STRING("^^"),
          TAO_PEGTL_STRING("&&"), TAO_PEGTL_STRING("||"),
          TAO_PEGTL_STRING("=="), TAO_PEGTL_STRING("!="),
          TAO_PEGTL_STRING(">="), TAO_PEGTL_STRING("<="),
          // Single-char operators
          pegtl::one<'+', '-', '*', '/', '^', '@', '|', '&', '>', '<'>> {};
struct unary_operator : pegtl::one<'!', '-'> {};

// Parenthesized expression
struct paren_expr : pegtl::seq<pegtl::one<'('>, ws, expr, ws, pegtl::one<')'>> {
};

// Base primary: simplest atoms (no postfix)
struct base_primary : pegtl::sor<paren_expr, boolean, identifier, num, tensor> {
};

// Postfix operations
struct call_suffix
    : pegtl::seq<
          pegtl::one<'('>, ws,
          pegtl::opt<pegtl::list<expr, pegtl::seq<ws, pegtl::one<','>, ws>>>,
          ws, pegtl::one<')'>> {};

// Slice: start:end or start:end:step (any part optional, but needs at least one
// :)
struct slice_tail
    : pegtl::seq<
          pegtl::one<':'>, ws, pegtl::opt<expr>,
          pegtl::opt<pegtl::seq<ws, pegtl::one<':'>, ws, pegtl::opt<expr>>>> {};
struct slice : pegtl::seq<pegtl::opt<expr>, ws, slice_tail> {};

// Index element: slice (has :) or plain expr
struct index_elem : pegtl::sor<slice, expr> {};

struct index_suffix
    : pegtl::seq<pegtl::one<'['>, ws,
                 pegtl::list<index_elem, pegtl::seq<ws, pegtl::one<','>, ws>>,
                 ws, pegtl::one<']'>> {};

struct postfix_op : pegtl::sor<call_suffix, index_suffix> {};

// Primary: base followed by any number of postfix ops
struct primary
    : pegtl::seq<base_primary, pegtl::star<pegtl::seq<ws, postfix_op>>> {};

// Forward declare for mutual recursion
struct atom;

// Unary: !x, !!x, !(expr)
struct unary_expr : pegtl::seq<unary_operator, atom> {};

// Atom: unary or plain primary
struct atom : pegtl::sor<unary_expr, primary> {};

// Binary expr: atoms chained with binary ops
struct binary_expr
    : pegtl::seq<atom, pegtl::star<pegtl::seq<ws, binary_operator, ws, atom>>> {
};

// Ternary: cond ? then : else
struct ternary_tail
    : pegtl::seq<ws, pegtl::one<'?'>, ws, expr, ws, pegtl::one<':'>, ws, expr> {
};

// Expr: binary with optional ternary
struct expr : pegtl::seq<binary_expr, pegtl::opt<ternary_tail>> {};

// Tuple unpacking: a, b, c = expr (2+ targets, no type annotation)
struct tuple_assignment
    : pegtl::seq<identifier,
                 pegtl::plus<pegtl::seq<ws, pegtl::one<','>, ws, identifier>>,
                 ws, pegtl::one<'='>, ws, expr> {};

// Single assignment - at least one of type or value required:
//   x : f32[3, 4] = expr   (type + value)
//   x : f32[3, 4]          (type only, declaration)
//   x = expr               (value only, inferred)
struct single_assignment
    : pegtl::seq<
          identifier, ws,
          pegtl::sor<
              // With type annotation
              pegtl::seq<pegtl::one<':'>, ws, type_annotation,
                         pegtl::opt<pegtl::seq<ws, pegtl::one<'='>, ws, expr>>>,
              // Without type (must have value)
              pegtl::seq<pegtl::one<'='>, ws, expr>>> {};

struct assignment : pegtl::sor<tuple_assignment, single_assignment> {};

struct comment
    : pegtl::sor<
          pegtl::seq<TAO_PEGTL_STRING("//"), pegtl::until<pegtl::eolf>>,
          pegtl::seq<
              TAO_PEGTL_STRING("/*"),
              pegtl::until<pegtl::sor<TAO_PEGTL_STRING("*/"), pegtl::eof>>>> {};

// Function parameter: name : type
struct param
    : pegtl::seq<identifier, ws, pegtl::one<':'>, ws, type_annotation> {};
struct param_list
    : pegtl::opt<pegtl::list<param, pegtl::seq<ws, pegtl::one<','>, ws>>> {};

// Return type: -> type
struct return_type : pegtl::seq<TAO_PEGTL_STRING("->"), ws, type_annotation> {};

struct statement;
struct function_keyword : TAO_PEGTL_KEYWORD("define") {};
struct function
    : pegtl::seq<function_keyword, ws, identifier, ws,
                 pegtl::one<'('>, ws, param_list, ws, pegtl::one<')'>, ws,
                 pegtl::opt<return_type>, ws, pegtl::one<'{'>, ws,
                 pegtl::opt<pegtl::list<statement, ws>>, ws, pegtl::one<'}'>> {
};

// Condition: either (expr) or just expr
struct condition
    : pegtl::sor<pegtl::seq<pegtl::one<'('>, ws, expr, ws, pegtl::one<')'>>,
                 expr> {};

struct if_statement
    : pegtl::seq<
          TAO_PEGTL_KEYWORD("if"), ws, condition, ws, pegtl::one<'{'>, ws,
          pegtl::star<pegtl::seq<statement, ws>>, pegtl::one<'}'>,
          pegtl::opt<pegtl::seq<
              ws, TAO_PEGTL_KEYWORD("else"), ws, pegtl::one<'{'>, ws,
              pegtl::star<pegtl::seq<statement, ws>>, pegtl::one<'}'>>>> {};

struct while_statement
    : pegtl::seq<TAO_PEGTL_KEYWORD("while"), ws, condition, ws, pegtl::one<'{'>,
                 ws, pegtl::star<pegtl::seq<statement, ws>>, pegtl::one<'}'>> {
};

// For loop: for i in iterable { ... } or for i: type in iterable { ... }
struct for_statement
    : pegtl::seq<
          TAO_PEGTL_KEYWORD("for"), ws, identifier,
          pegtl::opt<pegtl::seq<ws, pegtl::one<':'>, ws, type_annotation>>, ws,
          TAO_PEGTL_KEYWORD("in"), ws, expr, ws, pegtl::one<'{'>, ws,
          pegtl::star<pegtl::seq<statement, ws>>, pegtl::one<'}'>> {};

struct return_statement : pegtl::seq<TAO_PEGTL_KEYWORD("return"),
                                     pegtl::opt<pegtl::seq<ws, expr>>> {};

struct break_statement : TAO_PEGTL_KEYWORD("break") {};
struct continue_statement : TAO_PEGTL_KEYWORD("continue") {};

// Import: import foo, import foo.bar, import foo.{a, b, c}
struct import_selector
    : pegtl::seq<pegtl::one<'{'>, ws,
                 pegtl::list<identifier, pegtl::seq<ws, pegtl::one<','>, ws>>,
                 ws, pegtl::one<'}'>> {};
struct import_path
    : pegtl::seq<
          identifier,
          pegtl::star<pegtl::seq<pegtl::one<'.'>,
                                 pegtl::sor<import_selector, identifier>>>> {};
struct import_statement
    : pegtl::seq<TAO_PEGTL_KEYWORD("import"), ws, import_path> {};

struct statement
    : pegtl::sor<if_statement, while_statement, for_statement,
                 return_statement, break_statement, continue_statement,
                 import_statement, assignment, comment, expr, function> {};
struct grammar : pegtl::seq<ws, pegtl::list<statement, ws>, ws, pegtl::eof> {};

// Selector

template <typename Rule>
using my_selector = tao::pegtl::parse_tree::selector<
    Rule,
    tao::pegtl::parse_tree::store_content::on<
        function, param, return_type, if_statement, while_statement,
        for_statement, return_statement, break_statement, continue_statement,
        import_statement, import_path, import_selector, condition,
        tuple_assignment, single_assignment, ternary_tail, binary_operator,
        unary_operator, unary_expr, call_suffix, index_suffix, slice,
        identifier, tensor, num, comment, boolean, scalar_type, tensor_type,
        dynamic_dim>,
    tao::pegtl::parse_tree::fold_one::on<
        binary_expr, statement, type_annotation, dimension, assignment>>;

// Parse state

struct parse_state {
  int function_depth = 0;
};

// Control for decrementing function depth when function completes

template <typename Rule>
struct no_nested_functions : tao::pegtl::normal<Rule> {};

template <>
struct no_nested_functions<function> : tao::pegtl::normal<function> {
  template <typename ActionInput, typename... States>
  static void success(const ActionInput &, parse_state &state, States &&...) {
    state.function_depth--;
  }
};

// Actions

template <typename Rule> struct my_action : tao::pegtl::nothing<Rule> {};

template <>
struct my_action<function_keyword> {
  template <typename ActionInput>
  static void apply(const ActionInput &in, parse_state &state) {
    if (state.function_depth > 0) {
      throw tao::pegtl::parse_error("nested functions are not allowed", in);
    }
    state.function_depth++;
  }
};
