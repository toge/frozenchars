#include "frozenchars/encoding.hpp"

constexpr std::array<char32_t, 1> arr{0x110000};
constexpr auto value = frozenchars::codepoints_to_utf8(arr, 1);
