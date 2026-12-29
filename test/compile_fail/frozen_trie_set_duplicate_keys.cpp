#include "frozenchars/literals.hpp"
#include "frozenchars/trie_set.hpp"

using namespace frozenchars::literals;

// 重複キーはメンバ関数を呼ばなくても型構築時にエラーになること
auto duplicate_set = frozenchars::frozen_trie_set<"dup"_fs, "dup"_fs>{};
