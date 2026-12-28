#include "frozenchars/encoding.hpp"
#include "frozenchars/literals.hpp"
using namespace frozenchars::literals;

// 16 進数字以外の文字を含む
auto constexpr result = frozenchars::hex_decode("41G4"_fs);
int main() {}
