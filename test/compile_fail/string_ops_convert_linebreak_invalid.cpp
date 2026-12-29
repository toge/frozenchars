#include "frozenchars/literals.hpp"
#include "frozenchars/string_ops.hpp"

using namespace frozenchars::literals;
using frozenchars::LineBreak;

// 範囲外の LineBreak は return 型が void にならず静的に拒否される
auto constexpr result = frozenchars::convert_linebreak<static_cast<LineBreak>(3), LineBreak::Nl>("a"_fs);
