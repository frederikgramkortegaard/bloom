#include <iostream>
#include <string>

#include <tao/pegtl.hpp>
#include <tao/pegtl/contrib/parse_tree.hpp>

#include "Bloom/Parser/grammar.hpp"
#include "Bloom/Parser/state.hpp"
#include "Bloom/Parser/actions.hpp"
#include "Bloom/Parser/control.hpp"
#include "Bloom/Parser/selector.hpp"

namespace pegtl = tao::pegtl;
using namespace bloom::parser;

template <typename Node>
void print_tree(const Node &node, int depth = 0) {
  std::string indent(depth * 2, ' ');
  std::cout << indent << node->type << std::endl;
  if (node->has_content()) {
    std::cout << indent << "  -> " << node->string_view() << std::endl;
  }
  for (auto &child : node->children) {
    print_tree(child, depth + 1);
  }
}

int main(int argc, char *argv[]) {
  if (argc != 2)
    return 1;

  pegtl::file_input in(argv[1]);
  parse_state state;
  auto root = pegtl::parse_tree::parse<grammar, selector, action, control>(
      in, state);

  if (root) {
    std::cout << "Root exists, children: " << root->children.size()
              << std::endl;
    print_tree(root);
  } else {
    std::cout << "Parse failed!" << std::endl;
  }

  return 0;
}
