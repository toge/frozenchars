#include <limits>

#include "frozenchars/literals.hpp"
#include "frozenchars/string_ops.hpp"

using namespace frozenchars::literals;

// N + To.size() + 1 が size_t をオーバーフローするため診断される（To が空でも本体の static_assert が先に評価される）
auto constexpr result = frozenchars::replace<"a"_fs, ""_fs>(*static_cast<frozenchars::FrozenString<std::numeric_limits<std::size_t>::max()>*>(nullptr));
