#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace frozenchars::detail {

/**
 * @brief RFC 3629 に従う UTF-8 シーケンスの長さを検証して返す
 */
[[nodiscard]] constexpr auto utf8_sequence_length(std::string_view str, std::size_t pos) noexcept -> std::size_t {
  if (pos >= str.size()) {
    return 0;
  }

  auto const first = static_cast<unsigned char>(str[pos]);
  if (first < 0x80) {
    return 1;
  }
  auto const continuation = [&](std::size_t at) noexcept { return at < str.size() && (static_cast<unsigned char>(str[at]) & 0xC0) == 0x80; };

  if (first >= 0xC2 && first <= 0xDF) {
    return continuation(pos + 1) ? 2 : 0;
  }
  if (first >= 0xE0 && first <= 0xEF) {
    if (!continuation(pos + 1)) {
      return 0;
    }
    auto const second = static_cast<unsigned char>(str[pos + 1]);
    if ((first == 0xE0 && second < 0xA0) || (first == 0xED && second > 0x9F)) {
      return 0;
    }
    return continuation(pos + 2) ? 3 : 0;
  }
  if (first >= 0xF0 && first <= 0xF4) {
    if (!continuation(pos + 1)) {
      return 0;
    }
    auto const second = static_cast<unsigned char>(str[pos + 1]);
    if ((first == 0xF0 && second < 0x90) || (first == 0xF4 && second > 0x8F)) {
      return 0;
    }
    return continuation(pos + 2) && continuation(pos + 3) ? 4 : 0;
  }
  return 0;
}

/**
 * @brief 文字列全体が RFC 3629 UTF-8 として妥当か判定する
 */
[[nodiscard]] constexpr auto is_valid_utf8_string(std::string_view str) noexcept -> bool {
  auto const* const data = str.data();
  auto const size = str.size();
  std::size_t pos = 0;

  while (pos < size) {
    auto const first = static_cast<unsigned char>(data[pos]);
    if (first < 0x80u) {
      if !consteval {
        // ASCII 連続区間を 8 バイト SWAR でまとめて読み飛ばす
        while (pos + 8 <= size) {
          std::uint64_t word = 0;
          std::memcpy(&word, data + pos, sizeof(word));
          if ((word & 0x8080808080808080ULL) != 0) {
            break;
          }
          pos += 8;
        }
        while (pos < size && static_cast<unsigned char>(data[pos]) < 0x80u) {
          ++pos;
        }
      } else {
        ++pos;
      }
      continue;
    }
    if (first < 0xC2u)
      return false;
    if (first <= 0xDFu) {
      if (pos + 1 >= size || (static_cast<unsigned char>(data[pos + 1]) & 0xC0u) != 0x80u)
        return false;
      pos += 2;
      continue;
    }
    if (first <= 0xEFu) {
      if (pos + 2 >= size)
        return false;
      auto const b1 = static_cast<unsigned char>(data[pos + 1]);
      auto const b2 = static_cast<unsigned char>(data[pos + 2]);
      if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u)
        return false;
      if ((first == 0xE0u && b1 < 0xA0u) || (first == 0xEDu && b1 > 0x9Fu))
        return false;
      pos += 3;
      continue;
    }
    if (first <= 0xF4u) {
      if (pos + 3 >= size)
        return false;
      auto const b1 = static_cast<unsigned char>(data[pos + 1]);
      auto const b2 = static_cast<unsigned char>(data[pos + 2]);
      auto const b3 = static_cast<unsigned char>(data[pos + 3]);
      if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u)
        return false;
      if ((first == 0xF0u && b1 < 0x90u) || (first == 0xF4u && b1 > 0x8Fu))
        return false;
      pos += 4;
      continue;
    }
    return false;
  }
  return true;
}

} // namespace frozenchars::detail
