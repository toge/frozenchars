#include "frozenchars/frozen_regex.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// '.' はデフォルトで63文字。'.' を3回連結すると直積 63^3 が MaxStrings=64 を超える
auto const r = frozenchars::frozen_regex<"..."_fs, 64>{};
