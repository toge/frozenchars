#include <limits>

#include "frozenchars/literals.hpp"
#include "frozenchars/string_ops.hpp"

using namespace frozenchars::literals;

// N * (IndentWidth + 1) + 1 が size_t をオーバーフローするため診断される
auto constexpr result = frozenchars::indent<std::numeric_limits<std::size_t>::max() / 2, ' '>("hi"_fs);
