#include "frozenchars/json/crush.hpp"

constexpr auto value = frozenchars::json::detail::uncrush_to_string("\xC0\x80_");
