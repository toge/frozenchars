#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 4文字グループ完了後にパディングが付いた入力は診断されなければならない
auto const decoded = frozenchars::base64_decode<"QUJD=="_fs>();
