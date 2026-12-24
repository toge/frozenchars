#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 引数版でも '=' 終端の 4 文字未満入力は不正な Base64 として診断されなければならない
auto const decoded = frozenchars::base64_decode("="_fs);
