#include <utility>

#include "frozenchars/url.hpp"

template <typename... Args>
concept valid_querystring_call = requires(Args&&... args) { frozenchars::make_querystring(std::forward<Args>(args)...); };

// FreezablePair と組にならない単独の Freezable はオーバーロード制約で拒否する
static_assert(valid_querystring_call<char const*, std::pair<char const*, char const*>> || valid_querystring_call<std::pair<char const*, char const*>, char const*>,
              "make_querystring requires scalar key-value pairs to be adjacent");
