#include <array>
#include <utility>

#include "frozenchars/url.hpp"

template <typename... Args>
concept valid_querystring_call = requires(Args&&... args) { frozenchars::make_querystring(std::forward<Args>(args)...); };

// 単独の Freezable（FreezablePair ではない）はオーバーロード制約で拒否する
static_assert(valid_querystring_call<std::array<char, 2>>, "make_querystring requires key-value pairs or FreezablePair arguments");
