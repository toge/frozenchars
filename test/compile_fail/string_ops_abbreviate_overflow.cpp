#include <limits>

#include "frozenchars/literals.hpp"
#include "frozenchars/string_ops.hpp"

using namespace frozenchars::literals;

// MaxLen + 1 が 0 に折り返すため診断される
auto constexpr result = frozenchars::abbreviate<std::numeric_limits<std::size_t>::max()>("hello"_fs);
