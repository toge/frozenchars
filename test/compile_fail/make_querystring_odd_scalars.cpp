#include <utility>

#include "frozenchars/url.hpp"

template <typename... Args>
concept valid_querystring_call = requires(Args&&... args) { frozenchars::make_querystring(std::forward<Args>(args)...); };

// 奇数個のキー・値はオーバーロード制約で拒否する
static_assert(valid_querystring_call<char const*, char const*, char const*>, "make_querystring requires complete key-value pairs");
