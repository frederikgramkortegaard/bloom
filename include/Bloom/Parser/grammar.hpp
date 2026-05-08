#ifndef BLOOM_PARSER_GRAMMAR_HPP
#define BLOOM_PARSER_GRAMMAR_HPP

#include <tao/pegtl.hpp>

namespace bloom::parser {

namespace pegtl = tao::pegtl;

struct ws : pegtl::star<pegtl::space> {};

struct integer : pegtl::plus<pegtl::digit> {};

struct floating : pegtl::seq<pegtl::plus<pegtl::digit>, pegtl::one<'.'>,
                             pegtl::plus<pegtl::digit>> {};

struct num : pegtl::sor<floating, integer> {};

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

struct kw_true : TAO_PEGTL_KEYWORD("true") {};
struct kw_false : TAO_PEGTL_KEYWORD("false") {};
struct boolean : pegtl::sor<kw_true, kw_false> {};

struct scalar_type
    : pegtl::sor<TAO_PEGTL_KEYWORD("i8"), TAO_PEGTL_KEYWORD("i16"),
                 TAO_PEGTL_KEYWORD("i32"), TAO_PEGTL_KEYWORD("i64"),
                 TAO_PEGTL_KEYWORD("f16"), TAO_PEGTL_KEYWORD("f32"),
                 TAO_PEGTL_KEYWORD("f64"), TAO_PEGTL_KEYWORD("bool")> {};

struct dynamic_dim : pegtl::one<'?'> {};
struct dimension : pegtl::sor<dynamic_dim, num, identifier> {};

struct tensor_type
    : pegtl::seq<scalar_type, ws, pegtl::one<'['>, ws,
                 pegtl::list<dimension, pegtl::seq<ws, pegtl::one<','>, ws>>,
                 ws, pegtl::one<']'>> {};

struct type_annotation : pegtl::sor<tensor_type, scalar_type> {};

struct expr;

struct binary_operator
    : pegtl::sor<TAO_PEGTL_STRING("**"), TAO_PEGTL_STRING("^^"),
                 TAO_PEGTL_STRING("&&"), TAO_PEGTL_STRING("||"),
                 TAO_PEGTL_STRING("=="), TAO_PEGTL_STRING("!="),
                 TAO_PEGTL_STRING(">="), TAO_PEGTL_STRING("<="),
                 pegtl::one<'+', '-', '*', '/', '^', '@', '|', '&', '>', '<'>> {
};

struct unary_operator : pegtl::one<'!', '-'> {};

struct paren_expr : pegtl::seq<pegtl::one<'('>, ws, expr, ws, pegtl::one<')'>> {
};

struct call_expr
    : pegtl::seq<
          identifier, ws, pegtl::one<'('>, ws,
          pegtl::opt<pegtl::list<expr, pegtl::seq<ws, pegtl::one<','>, ws>>>,
          ws, pegtl::one<')'>> {};

struct index_elem;

struct index_expr
    : pegtl::seq<identifier, ws, pegtl::one<'['>, ws,
                 pegtl::list<index_elem, pegtl::seq<ws, pegtl::one<','>, ws>>,
                 ws, pegtl::one<']'>> {};

struct base_primary : pegtl::sor<paren_expr, call_expr, index_expr, boolean,
                                 identifier, num, tensor> {};

struct slice_tail
    : pegtl::seq<
          pegtl::one<':'>, ws, pegtl::opt<expr>,
          pegtl::opt<pegtl::seq<ws, pegtl::one<':'>, ws, pegtl::opt<expr>>>> {};
struct slice : pegtl::seq<pegtl::opt<expr>, ws, slice_tail> {};

struct index_elem : pegtl::sor<slice, expr> {};

struct index_suffix
    : pegtl::seq<pegtl::one<'['>, ws,
                 pegtl::list<index_elem, pegtl::seq<ws, pegtl::one<','>, ws>>,
                 ws, pegtl::one<']'>> {};

struct postfix_op : index_suffix {};

struct primary
    : pegtl::seq<base_primary, pegtl::star<pegtl::seq<ws, postfix_op>>> {};

struct atom;
struct unary_expr : pegtl::seq<unary_operator, atom> {};
struct atom : pegtl::sor<unary_expr, primary> {};

struct binary_expr
    : pegtl::seq<atom, pegtl::star<pegtl::seq<ws, binary_operator, ws, atom>>> {
};

struct ternary_expr
    : pegtl::seq<ws, pegtl::one<'?'>, ws, expr, ws, pegtl::one<':'>, ws, expr> {
};

struct expr : pegtl::seq<binary_expr, pegtl::opt<ternary_expr>> {};

struct tuple_assignment
    : pegtl::seq<identifier,
                 pegtl::plus<pegtl::seq<ws, pegtl::one<','>, ws, identifier>>,
                 ws, pegtl::one<'='>, ws, expr> {};

struct single_assignment
    : pegtl::seq<
          identifier, ws,
          pegtl::sor<
              pegtl::seq<pegtl::one<':'>, ws, type_annotation,
                         pegtl::opt<pegtl::seq<ws, pegtl::one<'='>, ws, expr>>>,
              pegtl::seq<pegtl::one<'='>, ws, expr>>> {};

struct assignment : pegtl::sor<tuple_assignment, single_assignment> {};

struct comment
    : pegtl::sor<
          pegtl::seq<TAO_PEGTL_STRING("//"), pegtl::until<pegtl::eolf>>,
          pegtl::seq<
              TAO_PEGTL_STRING("/*"),
              pegtl::until<pegtl::sor<TAO_PEGTL_STRING("*/"), pegtl::eof>>>> {};

struct param
    : pegtl::seq<identifier, ws, pegtl::one<':'>, ws, type_annotation> {};
struct param_list
    : pegtl::opt<pegtl::list<param, pegtl::seq<ws, pegtl::one<','>, ws>>> {};

struct return_type : pegtl::seq<TAO_PEGTL_STRING("->"), ws, type_annotation> {};

struct statement;
struct block
    : pegtl::seq<pegtl::one<'{'>, ws, pegtl::opt<pegtl::list<statement, ws>>,
                 ws, pegtl::one<'}'>> {};

struct function_keyword : TAO_PEGTL_KEYWORD("define") {};
struct function
    : pegtl::seq<function_keyword, ws, identifier, ws, pegtl::one<'('>, ws,
                 param_list, ws, pegtl::one<')'>, ws, pegtl::opt<return_type>,
                 ws, block> {};

struct condition
    : pegtl::sor<pegtl::seq<pegtl::one<'('>, ws, expr, ws, pegtl::one<')'>>,
                 expr> {};

struct if_statement
    : pegtl::seq<
          TAO_PEGTL_KEYWORD("if"), ws, condition, ws, block,
          pegtl::opt<pegtl::seq<ws, TAO_PEGTL_KEYWORD("else"), ws, block>>> {};

struct while_statement
    : pegtl::seq<TAO_PEGTL_KEYWORD("while"), ws, condition, ws, block> {};

struct for_statement
    : pegtl::seq<TAO_PEGTL_KEYWORD("for"), ws, identifier, ws, pegtl::one<':'>,
                 ws, type_annotation, ws, TAO_PEGTL_KEYWORD("in"), ws, expr, ws,
                 block> {};

struct return_statement : pegtl::seq<TAO_PEGTL_KEYWORD("return"),
                                     pegtl::opt<pegtl::seq<ws, expr>>> {};

struct break_statement : TAO_PEGTL_KEYWORD("break") {};
struct continue_statement : TAO_PEGTL_KEYWORD("continue") {};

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
    : pegtl::sor<if_statement, while_statement, for_statement, return_statement,
                 break_statement, continue_statement, import_statement,
                 assignment, comment, expr, function> {};

struct grammar : pegtl::seq<ws, pegtl::list<statement, ws>, ws, pegtl::eof> {};

} // namespace bloom::parser

#endif // BLOOM_PARSER_GRAMMAR_HPP
