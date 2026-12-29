#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 過剰なパディングは不正な Base64 として診断されなければならない
auto const decoded = frozenchars::base64_decode("Zg==="_fs);
