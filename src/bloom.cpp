#include <iostream>
#include <string>
#include <variant>

#include <tao/pegtl.hpp>
#include <tao/pegtl/contrib/parse_tree.hpp>

#include "grammar.cpp"

namespace pegtl = tao::pegtl;

void print_tree(const auto& node, int depth = 0) {
  std::string indent(depth * 2, ' ');
  std::cout << indent << node->type << std::endl;
  if (node->has_content()) {
    std::cout << indent << "  -> " << node->string_view() << std::endl;
  }
  for (auto& child : node->children) {
    print_tree(child, depth + 1);
  }
}

int main(int argc, char *argv[]) {
  if (argc != 2)
    return 1;

  pegtl::file_input in(argv[1]);
  auto root =
      tao::pegtl::parse_tree::parse<grammar, my_selector, my_action>(in);
  if (root) {
    std::cout << "Root exists, children: " << root->children.size() << std::endl;
    print_tree(root);
  } else {
    std::cout << "Parse failed!" << std::endl;
  }
  return 0;
}
