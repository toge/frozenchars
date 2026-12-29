#include <array>

#include "frozenchars/url.hpp"

// 空引数と単独の Freezable（FreezablePair ではない）を拒否する
static_assert(requires { frozenchars::make_querystring(); }, "make_querystring requires at least one key-value pair");

static_assert(requires { frozenchars::make_querystring(std::array<char, 2>{}); }, "make_querystring requires at least one key-value pair");
