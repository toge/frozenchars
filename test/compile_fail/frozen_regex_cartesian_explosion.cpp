#include "frozenchars/frozen_regex.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 各グループ64件（上限内）の直積は 64*64=4096 件になるが、MaxStrings=64 の超過を早期検出して失敗すること
auto const r = frozenchars::frozen_regex<"((a|b)(a|b)(a|b)(a|b)(a|b)(a|b))((c|d)(c|d)(c|d)(c|d)(c|d)(c|d))"_fs, 64>{};
