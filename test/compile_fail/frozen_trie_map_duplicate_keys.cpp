#include "frozenchars/literals.hpp"
#include "frozenchars/trie_map.hpp"

#include <array>

using namespace frozenchars::literals;

// 重複キーはメンバ関数を呼ばなくても型構築時にエラーになること
auto duplicate_map = frozenchars::frozen_trie_map<int, "dup"_fs, "dup"_fs>{std::array<int, 2>{1, 2}};
