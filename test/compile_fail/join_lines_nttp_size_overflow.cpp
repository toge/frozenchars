#include <limits>

#include "frozenchars/literals.hpp"
#include "frozenchars/multiline.hpp"

using namespace frozenchars::literals;

// N + N * Sep.length + 1 が size_t をオーバーフローするため診断される
auto constexpr result = frozenchars::join_lines<"-"_fs>(*static_cast<frozenchars::FrozenString<std::numeric_limits<std::size_t>::max()>*>(nullptr));
