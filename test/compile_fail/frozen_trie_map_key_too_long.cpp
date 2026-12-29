#include "frozenchars/literals.hpp"
#include "frozenchars/trie_map.hpp"

#include <array>

using namespace frozenchars::literals;

// 256 文字のキーはメンバ関数を呼ばなくても型構築時にエラーになること
auto long_key_map = frozenchars::frozen_trie_map<int, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                                      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                                      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                                                      "aaaaaaaaaaaaaaaa"_fs>{std::array<int, 1>{1}};
