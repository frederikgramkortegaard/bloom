#pragma once

#include <tao/pegtl.hpp>
#include "grammar.hpp"
#include "state.hpp"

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
