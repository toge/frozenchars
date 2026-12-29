#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// パディング不足の入力は不正な Base64 として診断されなければならない
auto const decoded = frozenchars::base64_decode("Zg="_fs);
