#include <limits>

#include "frozenchars/string_ops.hpp"

// Count + 1 が 0 に折り返すため診断される
auto constexpr result = frozenchars::repeat_char<std::numeric_limits<std::size_t>::max(), 'a'>();
