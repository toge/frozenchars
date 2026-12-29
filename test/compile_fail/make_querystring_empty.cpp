#include <utility>

#include "frozenchars/url.hpp"

template <typename... Args>
concept valid_querystring_call = requires(Args&&... args) { frozenchars::make_querystring(std::forward<Args>(args)...); };

// 引数なしはオーバーロード制約で拒否する
static_assert(valid_querystring_call<>, "make_querystring requires at least one key-value pair");
