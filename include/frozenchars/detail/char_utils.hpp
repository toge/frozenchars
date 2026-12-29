#pragma once

#include "frozenchars/config.hpp"

#include <cstddef>
#include <cstdint>

namespace frozenchars {

template <size_t N> struct FrozenString;
}

namespace frozenchars::detail {

/**
 * @brief 半角スペースか判定する
 *
 * @param c 判定する文字
 * @return auto 半角スペースなら true
 */
auto constexpr is_space_char(char c) noexcept {
  return c == ' ';
}

/**
 * @brief ASCII 空白文字か判定する
 *
 * @param c 判定する文字
 * @return auto 空白なら true
 */
auto constexpr is_any_whitespace(char c) noexcept {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

/**
 * @brief 指定した文字かどうかを判定する述語を生成する
 *
 * @tparam Target 対象の文字
 */
template <char Target>
inline constexpr auto is_char = [](char c) noexcept { return c == Target; };

/**
 * @brief ASCII の16進数字かどうかを判定する
 *
 * @param c 判定する文字
 * @return auto 16進数字文字なら true
 */
[[nodiscard]] auto consteval is_hex_digit(char c) noexcept {
  return (c >= '0' && c <= '9')
    || (c >= 'a' && c <= 'f')
    || (c >= 'A' && c <= 'F');
}

/**
 * @brief 16進数字1文字を 0..15 の数値に変換する
 *
 * @param c 変換する16進数字
 * @return auto 変換結果の数字
 */
[[nodiscard]] auto consteval hex_digit_to_value(char c) noexcept {
  if (c >= '0' && c <= '9') {
    return static_cast<std::uint8_t>(c - '0');
  }
  if (c >= 'a' && c <= 'f') {
    return static_cast<std::uint8_t>(10 + (c - 'a'));
  }
  if (c >= 'A' && c <= 'F') {
    return static_cast<std::uint8_t>(10 + (c - 'A'));
  }
  FROZENCHARS_CONSTEVAL_FAIL("invalid hex digit");
}

/**
 * @brief 16進数字2文字を 1byte に変換する
 *
 * @param hi 上位4bitを表す16進数字
 * @param lo 下位4bitを表す16進数字
 * @return auto 変換結果
 */
[[nodiscard]] auto consteval parse_hex_byte(char hi, char lo) noexcept {
  if (!is_hex_digit(hi) || !is_hex_digit(lo)) {
    FROZENCHARS_CONSTEVAL_FAIL("invalid hex digit");
  }
  return static_cast<std::uint8_t>((hex_digit_to_value(hi) << 4u) | hex_digit_to_value(lo));
}

/**
 * @brief 16進数字1文字を nibble 複製して 1byte に変換する
 *
 * @param c 変換する16進数字
 * @return auto 変換結果
 */
[[nodiscard]] auto consteval parse_hex_shorthand_byte(char c) noexcept {
  auto const value = hex_digit_to_value(c);
  return static_cast<std::uint8_t>((value << 4u) | value);
}

/**
 * @brief URLエンコードでエンコード不要な文字（unreserved）か判定する
 * RFC 3986: ALPHA / DIGIT / "-" / "." / "_" / "~"
 *
 * @param c 判定する文字
 * @return auto エンコード不要なら true
 */
auto constexpr is_unreserved(char c) noexcept {
  return (c >= 'A' && c <= 'Z')
    || (c >= 'a' && c <= 'z')
    || (c >= '0' && c <= '9')
    || c == '-' || c == '.' || c == '_' || c == '~';
}

/**
 * @brief URLエンコード後の文字数を計算する
 *
 * @tparam N FrozenStringの長さ (終端文字'\0'を含む)
 * @param str 処理対象の文字列
 * @return std::size_t エンコード後の文字数
 */
template <size_t N>
[[nodiscard]] auto consteval count_url_encoded_size(FrozenString<N> const& str) noexcept -> std::size_t {
  auto count = 0uz;
  for (auto const c : str.sv()) {
    if (is_unreserved(c)) {
      ++count;
    } else {
      count += 3;
    }
  }
  return count;
}

/**
 * @brief URLデコード後の文字数を計算する
 *
 * @tparam N FrozenStringの長さ (終端文字'\0'を含む)
 * @param str 処理対象の文字列
 * @return std::size_t デコード後の文字数
 */
template <size_t N>
[[nodiscard]] auto consteval count_url_decoded_size(FrozenString<N> const& str) noexcept -> std::size_t {
  auto count = 0uz;
  auto const s = str.sv();
  for (auto i = 0uz; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size() && is_hex_digit(s[i + 1]) && is_hex_digit(s[i + 2])) {
      ++count;
      i += 2;
    } else if (s[i] == '+') {
      ++count;
    } else {
      ++count;
    }
  }
  return count;
}

/**
 * @brief 0..15 の数値を16進数字に変換する
 *
 * @param value 変換する数値
 * @param uppercase 大文字にするかどうか
 * @return auto 変換結果の文字
 */
auto constexpr value_to_hex_digit(std::uint8_t value, bool uppercase = true) noexcept {
  if (value < 10) {
    return static_cast<char>('0' + value);
  }
  if (uppercase) {
    return static_cast<char>('A' + (value - 10));
  }
  return static_cast<char>('a' + (value - 10));
}

/**
 * @brief Base64の文字テーブル
 */
inline constexpr char base64_chars[] =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
  "abcdefghijklmnopqrstuvwxyz"
  "0123456789+/";

/**
 * @brief Base64文字から数値(0..63)への変換
 *
 * @param c 変換する文字
 * @return auto 変換後の数値。不正な文字の場合は 255
 */
auto constexpr base64_char_to_value(char c) noexcept -> std::uint8_t {
  if (c >= 'A' && c <= 'Z') {
    return static_cast<std::uint8_t>(c - 'A');
  }
  if (c >= 'a' && c <= 'z') {
    return static_cast<std::uint8_t>(c - 'a' + 26);
  }
  if (c >= '0' && c <= '9') {
    return static_cast<std::uint8_t>(c - '0' + 52);
  }
  if (c == '+') {
    return 62;
  }
  if (c == '/') {
    return 63;
  }
  return 255;
}

/**
 * @brief Base64エンコード後の文字数を計算する
 *
 * @param n 入力バイト数
 * @return std::size_t エンコード後の文字数（パディング込み）
 */
auto constexpr count_base64_encoded_size(size_t n) noexcept -> std::size_t {
  return n == 0 ? 0uz : ((n - 1) / 3 + 1) * 4;
}

/**
 * @brief Base64デコード後のバイト数を計算する
 *
 * base64_decode 本体と同じ走査（'=' で打ち切り、Base64 以外の文字は無視）を
 * コンパイル時に再現し、正確な出力バイト数を求める。4文字未満の入力長
 * （"Zg"・"QUJDRA" 等）でもサイズ計算が破綻しない。
 *
 * パディング付き入力でデータ文字が2文字未満の場合、またはパディング数が
 * 末尾データ文字数に対して過不足ある場合（rest=2 には "=="、rest=3 には "="）は
 * 不正として診断する。
 *
 * @tparam N FrozenStringの長さ (終端文字'\0'を含む)
 * @param str 処理対象の文字列
 * @return std::size_t デコード後のバイト数
 */
template <size_t N>
[[nodiscard]] auto consteval count_base64_decoded_size(FrozenString<N> const& str) noexcept -> std::size_t {
  auto const s = str.sv();
  auto valid = 0uz; // '=' より前に現れた有効な Base64 文字数
  auto pad_count = 0uz;
  auto padded = false;

  for (auto const c : s) {
    if (c == '=') {
      padded = true;
      pad_count++;
      continue;
    }
    auto const val = base64_char_to_value(c);
    if (val == 255) {
      continue;
    }
    if (padded) {
      FROZENCHARS_CONSTEVAL_FAIL("frozenchars: base64_decode: invalid Base64 input (data after padding)");
    }
    valid++;
  }

  if (padded && valid < 2) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: base64_decode: invalid Base64 input (padding exceeds data)");
  }

  auto const rest = valid % 4;
  if (padded && !((rest == 2 && pad_count == 2) || (rest == 3 && pad_count == 1))) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: base64_decode: invalid Base64 input (invalid padding)");
  }

  // 末尾1文字は1バイトにすらならないため捨てる
  return (valid / 4) * 3 + (rest >= 2 ? rest - 1 : 0);
}

} // namespace frozenchars::detail
