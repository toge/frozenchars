#pragma once

#include "string.hpp"
#include "string_ops.hpp"

namespace frozenchars {

/**
 * @brief 拡張正規表現のコメントと空白を削除してstd::regexで使える正規表現に変換する
 *
 * @tparam N
 * @param pattern 拡張正規表現で記載されたパターン
 * @return auto 拡張ではない正規表現
 */
template <size_t N>
auto constexpr remove_regex_comment(FrozenString<N> const& pattern) noexcept {
  auto constexpr is_extended_mode_whitespace = [](char const c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
  };

  auto const has_extended_mode_prefix =
    pattern.length >= 4
    && pattern.buffer[0] == '('
    && pattern.buffer[1] == '?'
    && pattern.buffer[2] == 'x'
    && pattern.buffer[3] == ')';

  auto result = FrozenString<N>{};
  auto offset = 0uz;
  auto escaped = false;
  auto in_char_class = false;
  auto class_start = false;
  auto class_can_negate = false;
  auto in_comment = false;

  for (auto i = has_extended_mode_prefix ? 4uz : 0uz; i < pattern.length; ++i) {
    auto const c = pattern.buffer[i];

    if (in_comment) {
      if (c == '\n' || c == '\r') {
        in_comment = false;
      }
      continue;
    }

    if (escaped) {
      result.buffer[offset++] = c;
      escaped = false;
      if (in_char_class) {
        class_start = false;
        class_can_negate = false;
      }
      continue;
    }

    if (c == '\\') {
      result.buffer[offset++] = c;
      escaped = true;
      if (in_char_class) {
        class_start = false;
        class_can_negate = false;
      }
      continue;
    }

    if (!in_char_class && c == '#') {
      in_comment = true;
      continue;
    }

    if (!in_char_class && is_extended_mode_whitespace(c)) {
      continue;
    }

    if (!in_char_class && c == '[') {
      in_char_class = true;
      class_start = true;
      class_can_negate = true;
      result.buffer[offset++] = c;
      continue;
    }

    if (in_char_class) {
      if (c == '[' && i + 1 < pattern.length) {
        auto const kind = pattern.buffer[i + 1];
        if (kind == ':' || kind == '.' || kind == '=') {
          auto close_end = 0uz;
          for (auto k = i + 2; k < pattern.length; ++k) {
            if (k > i + 2 && pattern.buffer[k] == kind && k + 1 < pattern.length && pattern.buffer[k + 1] == ']') {
              close_end = k + 2;
              break;
            }
            if (pattern.buffer[k] == ']') {
              if (kind != ':' && k == i + 2 && k + 2 < pattern.length && pattern.buffer[k + 1] == kind && pattern.buffer[k + 2] == ']') {
                close_end = k + 3;
              }
              break;
            }
          }
          if (close_end != 0uz) {
            for (auto j = i; j < close_end; ++j) {
              result.buffer[offset++] = pattern.buffer[j];
            }
            i = close_end - 1;
            class_start = false;
            class_can_negate = false;
            continue;
          }
        }
      }
      if (c == ']' && !class_start) {
        in_char_class = false;
        result.buffer[offset++] = c;
        continue;
      }
      if (class_start) {
        if (class_can_negate && c == '^') {
          class_can_negate = false;
        } else {
          class_start = false;
          class_can_negate = false;
        }
      }
    }

    result.buffer[offset++] = c;
  }

  result.buffer[offset] = '\0';
  result.length = offset;
  return result;
}

/**
 * @brief 拡張正規表現のコメントと空白を削除する（文字列リテラル版）
 */
template <size_t N>
auto constexpr remove_regex_comment(char const (&pattern)[N]) noexcept {
  return remove_regex_comment(FrozenString{pattern});
}

/**
 * @brief 拡張正規表現のコメントと空白を削除する（NTTP版）
 *
 * @tparam Pattern 拡張正規表現のパターン（FrozenString NTTP）
 * @return auto 拡張ではない正規表現
 */
template <auto Pattern>
  requires detail::is_frozen_string_v<decltype(Pattern)>
[[nodiscard]] auto consteval remove_regex_comment() noexcept {
  return shrink_to_fit<remove_regex_comment(Pattern)>();
}

} // namespace frozenchars
