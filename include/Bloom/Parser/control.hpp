#ifndef BLOOM_PARSER_CONTROL_HPP
#define BLOOM_PARSER_CONTROL_HPP

#include <tao/pegtl.hpp>
#include "Bloom/Parser/grammar.hpp"
#include "Bloom/Parser/state.hpp"

namespace bloom::parser {

template <typename Rule>
struct control : tao::pegtl::normal<Rule> {};

template <>
struct control<function> : tao::pegtl::normal<function> {
  template <typename ActionInput, typename... States>
  static void success(const ActionInput &, parse_state &state, States &&...) {
    state.function_depth--;
  }
};

}

#endif // BLOOM_PARSER_CONTROL_HPP
