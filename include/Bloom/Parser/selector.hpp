#ifndef BLOOM_PARSER_SELECTOR_HPP
#define BLOOM_PARSER_SELECTOR_HPP

#include <tao/pegtl/contrib/parse_tree.hpp>
#include "Bloom/Parser/grammar.hpp"

namespace bloom::parser {

template <typename Rule>
using selector = tao::pegtl::parse_tree::selector<
    Rule,
    tao::pegtl::parse_tree::store_content::on<
        function, block, param, return_type, if_statement, while_statement,
        for_statement, return_statement, break_statement, continue_statement,
        import_statement, import_path, import_selector, condition,
        tuple_assignment, single_assignment, ternary_expr, binary_operator,
        unary_operator, unary_expr, call_expr, index_expr, slice,
        identifier, tensor, integer, floating, comment, boolean, kw_true, kw_false, scalar_type, tensor_type,
        dynamic_dim>,
    tao::pegtl::parse_tree::fold_one::on<expr,
        binary_expr, statement, type_annotation, dimension, assignment>>;

}

#endif // BLOOM_PARSER_SELECTOR_HPP
