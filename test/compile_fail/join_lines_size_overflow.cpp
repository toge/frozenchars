#include <limits>

#include "frozenchars/multiline.hpp"

// N + N * MAX_SEP_LEN + 1 が size_t をオーバーフローするため診断される
auto constexpr result = frozenchars::join_lines(
    *static_cast<frozenchars::FrozenString<std::numeric_limits<std::size_t>::max()>*>(nullptr));
