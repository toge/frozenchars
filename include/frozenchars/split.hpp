#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <algorithm>

#include "string.hpp"
#include "number_conv.hpp"
#include "detail/split_impl.hpp"
#include "detail/char_utils.hpp"
#include "concepts.hpp"

namespace frozenchars {

/**
 * @brief 文字列を区切り判定関数で分割したときのトークン数を返す
 */
template <auto IsDelimiter = detail::is_any_whitespace, size_t N>
  requires std::predicate<decltype(IsDelimiter), char>
[[nodiscard]] auto consteval split_count(FrozenString<N> const& str) noexcept {
  return detail::split_count_impl<IsDelimiter>(str);
}

/**
 * @brief 文字列を区切り判定関数で分割したときのトークン数を返す（実行時引数版）
 */
template <size_t N, typename Pred>
[[nodiscard]] auto consteval split_count(FrozenString<N> const& str, Pred is_delimiter) noexcept {
  return detail::split_count_impl(str, is_delimiter);
}

/**
 * @brief 文字列リテラルを区切り判定関数で分割したときのトークン数を返す
 */
template <auto IsDelimiter = detail::is_any_whitespace, size_t N>
[[nodiscard]] auto consteval split_count(char const (&str)[N]) noexcept {
  return split_count<IsDelimiter>(FrozenString{str});
}

/**
 * @brief 文字列リテラルを区切り判定関数で分割したときのトークン数を返す（実行時引数版）
 */
template <size_t N, typename Pred>
[[nodiscard]] auto consteval split_count(char const (&str)[N], Pred is_delimiter) noexcept {
  return split_count(FrozenString{str}, is_delimiter);
}

/**
 * @brief 文字列を区切り判定関数で分割して std::array に変換する
 */
template <size_t Count, auto IsDelimiter = detail::is_any_whitespace, size_t N>
  requires std::predicate<decltype(IsDelimiter), char>
[[nodiscard]] auto consteval split(FrozenString<N> const& str) noexcept {
  auto res = std::array<FrozenString<N>, Count>{};
  for (auto& token : res) token.length = 0;

  auto src = 0uz;
  auto dst = 0uz;

  while (src < str.length && dst < Count) {
    while (src < str.length && IsDelimiter(str.buffer[src])) ++src;
    if (src >= str.length) break;

    auto token_len = 0uz;
    while (src < str.length && !IsDelimiter(str.buffer[src])) {
      res[dst].buffer[token_len++] = str.buffer[src++];
    }
    res[dst].buffer[token_len] = '\0';
    res[dst].length = token_len;
    ++dst;
  }
  return res;
}

/**
 * @brief 文字列を区切り判定関数で分割して std::array に変換する（実行時引数版）
 */
template <size_t Count, size_t N, typename Pred>
[[nodiscard]] auto consteval split(FrozenString<N> const& str, Pred is_delimiter) noexcept {
  auto res = std::array<FrozenString<N>, Count>{};
  for (auto& token : res) token.length = 0;

  auto src = 0uz;
  auto dst = 0uz;

  while (src < str.length && dst < Count) {
    while (src < str.length && is_delimiter(str.buffer[src])) ++src;
    if (src >= str.length) break;

    auto token_len = 0uz;
    while (src < str.length && !is_delimiter(str.buffer[src])) {
      res[dst].buffer[token_len++] = str.buffer[src++];
    }
    res[dst].buffer[token_len] = '\0';
    res[dst].length = token_len;
    ++dst;
  }
  return res;
}

/**
 * @brief 文字列リテラルを区切り判定関数で分割する
 */
template <size_t Count, auto IsDelimiter = detail::is_any_whitespace, size_t N>
[[nodiscard]] auto consteval split(char const (&str)[N]) noexcept {
  return split<Count, IsDelimiter>(FrozenString{str});
}

/**
 * @brief 文字列リテラルを区切り判定関数で分割する（実行時引数版）
 */
template <size_t Count, size_t N, typename Pred>
[[nodiscard]] auto consteval split(char const (&str)[N], Pred is_delimiter) noexcept {
  return split<Count>(FrozenString{str}, is_delimiter);
}

namespace detail {

/**
 * @brief split の結果を型レベルで保持するためのヘルパー
 */
template <auto Str, auto IsDelim>
struct split_result {
  static constexpr auto token_count = detail::split_count_impl<IsDelim>(Str);
  static constexpr auto max_len     = detail::max_token_len_impl<IsDelim>(Str);

  /**
   * @brief 分割結果のトークン配列を計算する
   *
   * @return std::array<FrozenString<max_len + 1>, token_count> 分割後のトークン配列
   */
  static constexpr auto get_value() {
      auto res = std::array<FrozenString<max_len + 1>, token_count>{};
      for (auto& token : res) token.length = 0;
      auto src = 0uz;
      auto dst = 0uz;
      while (src < Str.length && dst < token_count) {
        while (src < Str.length && IsDelim(Str.buffer[src])) ++src;
        if (src >= Str.length) break;
        auto token_len = 0uz;
        while (src < Str.length && !IsDelim(Str.buffer[src])) {
          res[dst].buffer[token_len++] = Str.buffer[src++];
        }
        res[dst].buffer[token_len] = '\0';
        res[dst].length = token_len;
        ++dst;
      }
      return res;
  }
  static constexpr auto value = get_value();
};

} // namespace detail

/**
 * @brief 文字列をNTTPとして受け取り、正確なサイズの配列に分割する
 */
template <auto Str, auto IsDelim = detail::is_any_whitespace>
  requires (detail::is_frozen_string_v<decltype(Str)>
            && std::predicate<decltype(IsDelim), char>)
inline constexpr auto split_v = detail::split_result<Str, IsDelim>::value;

/**
 * @brief 文字列をNTTPとして受け取り、正確なサイズの配列に分割する
 */
template <auto Str, auto IsDelim = detail::is_any_whitespace>
  requires (detail::is_frozen_string_v<decltype(Str)>
            && std::predicate<decltype(IsDelim), char>)
[[nodiscard]] auto consteval split() noexcept {
  return split_v<Str, IsDelim>;
}

/**
 * @brief 文字列を区切り判定関数で分割し数値配列へ変換する
 */
template <auto IsDelimiter = detail::is_any_whitespace, ParseNumberTarget Int = int, size_t N>
[[nodiscard]] auto consteval split_numbers(FrozenString<N> const& str) {
  using Result = std::remove_cv_t<Int>;
  auto res = std::array<Result, N>{};
  auto token = FrozenString<N>{};
  auto dst = 0uz;
  auto src = 0uz;
  while (src < str.length) {
    while (src < str.length && IsDelimiter(str.buffer[src]))
      ++src;
    if (src >= str.length)
      break;
    auto token_len = 0uz;
    while (src < str.length && !IsDelimiter(str.buffer[src])) {
      token.buffer[token_len++] = str.buffer[src++];
    }
    token.buffer[token_len] = '\0';
    token.length = token_len;
    auto const value = frozenchars::parse_number<Result>(token);
    if (!value) {
      FROZENCHARS_CONSTEVAL_FAIL("split_numbers: token is not a valid number");
    }
    res[dst++] = *value;
  }
  return res;
}

/**
 * @brief 文字列を区切り判定関数で分割し数値配列へ変換する（実行時引数版）
 */
template <ParseNumberTarget Int = int, size_t N, typename Pred>
  requires std::predicate<Pred, char>
[[nodiscard]] auto consteval split_numbers(FrozenString<N> const& str, Pred is_delimiter) {
  using Result = std::remove_cv_t<Int>;
  auto res = std::array<Result, N>{};
  auto token = FrozenString<N>{};
  auto dst = 0uz;
  auto src = 0uz;
  while (src < str.length) {
    while (src < str.length && is_delimiter(str.buffer[src]))
      ++src;
    if (src >= str.length)
      break;
    auto token_len = 0uz;
    while (src < str.length && !is_delimiter(str.buffer[src])) {
      token.buffer[token_len++] = str.buffer[src++];
    }
    token.buffer[token_len] = '\0';
    token.length = token_len;
    auto const value = frozenchars::parse_number<Result>(token);
    if (!value) {
      FROZENCHARS_CONSTEVAL_FAIL("split_numbers: token is not a valid number");
    }
    res[dst++] = *value;
  }
  return res;
}

/**
 * @brief 文字列を空白区切りで分割し指定数値型配列へ変換する
 */
template <ParseNumberTarget Int, size_t N>
[[nodiscard]] auto consteval split_numbers(FrozenString<N> const& str) {
  return split_numbers<detail::is_any_whitespace, Int>(str);
}

/**
 * @brief 文字列リテラルを区切り判定関数で分割し数値配列へ変換する
 */
template <auto IsDelimiter = detail::is_any_whitespace, ParseNumberTarget Int = int, size_t N>
[[nodiscard]] auto consteval split_numbers(char const (&str)[N]) {
  return split_numbers<IsDelimiter, Int>(FrozenString{str});
}

/**
 * @brief 文字列リテラルを空白区切りで分割し指定数値型配列へ変換する
 */
template <ParseNumberTarget Int, size_t N>
[[nodiscard]] auto consteval split_numbers(char const (&str)[N]) {
  return split_numbers<detail::is_any_whitespace, Int>(FrozenString{str});
}

/**
 * @brief 文字列を単一の区切り文字で分割したときのトークン数を返す
 */
template <size_t N>
[[nodiscard]] auto consteval split_count(FrozenString<N> const& str, char delim) noexcept {
  return split_count(str, [delim](char c) { return c == delim; });
}

/**
 * @brief 文字列を単一の区切り文字で分割して std::array に変換する
 */
template <size_t Count, size_t N>
[[nodiscard]] auto consteval split(FrozenString<N> const& str, char delim) noexcept {
  return split<Count>(str, [delim](char c) { return c == delim; });
}

/**
 * @brief 文字列リテラルを単一の区切り文字で分割して std::array に変換する
 */
template <size_t Count, size_t N>
[[nodiscard]] auto consteval split(char const (&str)[N], char delim) noexcept {
  return split<Count>(FrozenString{str}, delim);
}

} // namespace frozenchars
