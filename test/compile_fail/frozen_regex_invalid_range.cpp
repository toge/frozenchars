#include "frozenchars/literals.hpp"
#include "frozenchars/frozen_regex.hpp"

using namespace frozenchars::literals;

// 符号付き char 比較では 0x80(-128) <= 'a'(97) となり通過してしまう（回帰）
auto const r = frozenchars::frozen_regex<"[\x80-a]"_fs>{};
