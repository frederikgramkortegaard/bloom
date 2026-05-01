#ifndef BLOOM_PARSER_ACTIONS_HPP
#define BLOOM_PARSER_ACTIONS_HPP

#include <tao/pegtl.hpp>
#include "Bloom/Parser/grammar.hpp"
#include "Bloom/Parser/state.hpp"

namespace bloom::parser {

template <typename Rule>
struct action : tao::pegtl::nothing<Rule> {};

template <>
struct action<function_keyword> {
  template <typename ActionInput>
  static void apply(const ActionInput &in, parse_state &state) {
    if (state.function_depth > 0) {
      throw tao::pegtl::parse_error("nested functions are not allowed", in);
    }
    state.function_depth++;
  }
};

}

#endif // BLOOM_PARSER_ACTIONS_HPP
