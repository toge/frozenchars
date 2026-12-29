#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 4文字グループに余分なパディングが付いた入力は診断されなければならない
auto const decoded = frozenchars::base64_decode<"QUJDQ="_fs>();
