#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 引数版でもパディングがデータ文字を上回る入力は診断されなければならない
auto const decoded = frozenchars::base64_decode("=="_fs);
