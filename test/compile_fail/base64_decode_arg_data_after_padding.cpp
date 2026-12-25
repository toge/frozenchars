#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// 引数版でもパディングの後にデータ文字が続く入力は診断されなければならない
auto const decoded = frozenchars::base64_decode("AB=CD"_fs);
