#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace frozenchars::detail {

/**
 * @brief 4桁の数字文字を整数に変換する
 *
 * @param a 千の位の数字文字
 * @param b 百の位の数字文字
 * @param c 十の位の数字文字
 * @param d 一の位の数字文字
 * @return int 変換した0..9999の整数値
 */
[[nodiscard]] constexpr auto decode_four_digits(char a, char b, char c, char d) noexcept -> int {
  return (a - '0') * 1000 + (b - '0') * 100 + (c - '0') * 10 + (d - '0');
}

/**
 * @brief 2桁の数字文字を符号なし整数に変換する
 *
 * @param a 十の位の数字文字
 * @param b 一の位の数字文字
 * @return unsigned 変換した0..99の値
 */
[[nodiscard]] constexpr auto decode_two_digits(char a, char b) noexcept -> unsigned {
  return (a - '0') * 10 + (b - '0');
}

/**
 * @brief 英語月名の先頭3文字を月番号(1..12)に変換する
 *
 * @param s 月名文字列の先頭ポインタ（先頭3文字のみ参照、大文字小文字は不問）
 * @param len 文字列長。3未満なら変換不可
 * @return unsigned 該当する月番号(1..12)、不一致なら0
 */
[[nodiscard]] constexpr auto month_name_to_number(char const* s, std::size_t len) noexcept -> unsigned {
  if (len < 3) {
    return 0;
  }
  // 大文字小文字を無視するため先頭3文字を 0x20 で小文字化して 24bit に詰める
  auto const c0 = static_cast<std::uint32_t>(static_cast<unsigned char>(s[0])) | 0x20u;
  auto const c1 = static_cast<std::uint32_t>(static_cast<unsigned char>(s[1])) | 0x20u;
  auto const c2 = static_cast<std::uint32_t>(static_cast<unsigned char>(s[2])) | 0x20u;
  auto constexpr pack = [](char a, char b, char c) constexpr noexcept -> std::uint32_t {
    return (static_cast<std::uint32_t>(static_cast<unsigned char>(a)) << 16) | (static_cast<std::uint32_t>(static_cast<unsigned char>(b)) << 8) |
           static_cast<std::uint32_t>(static_cast<unsigned char>(c));
  };
  switch ((c0 << 16) | (c1 << 8) | c2) {
  case pack('j', 'a', 'n'):
    return 1;
  case pack('f', 'e', 'b'):
    return 2;
  case pack('m', 'a', 'r'):
    return 3;
  case pack('a', 'p', 'r'):
    return 4;
  case pack('m', 'a', 'y'):
    return 5;
  case pack('j', 'u', 'n'):
    return 6;
  case pack('j', 'u', 'l'):
    return 7;
  case pack('a', 'u', 'g'):
    return 8;
  case pack('s', 'e', 'p'):
    return 9;
  case pack('o', 'c', 't'):
    return 10;
  case pack('n', 'o', 'v'):
    return 11;
  case pack('d', 'e', 'c'):
    return 12;
  default:
    return 0;
  }
}

/**
 * @brief 数字文字列を検証しつつ符号なし整数へデコードする
 *
 * @tparam Len 検査する文字数（1..9）
 * @param s 対象文字列の先頭ポインタ
 * @param out デコード結果の格納先。成功時のみ書き換える
 * @return bool すべて '0'..'9' なら true
 */
template <std::size_t Len>
[[nodiscard]] constexpr auto decode_digits_checked(char const* s, unsigned& out) noexcept -> bool {
  static_assert(Len >= 1 && Len <= 9, "decode_digits_checked: Len must be in 1..9");
  unsigned value = 0;
  for (std::size_t i = 0; i < Len; ++i) {
    auto const c = s[i];
    if (c < '0' || c > '9') {
      return false;
    }
    value = value * 10u + static_cast<unsigned>(c - '0');
  }
  out = value;
  return true;
}

/**
 * @brief 文字列がすべて 10 進数字か判定する
 *
 * @param s 検査対象の先頭ポインタ
 * @param len 検査する文字数
 * @return bool すべて '0'..'9' なら true
 */
[[nodiscard]] constexpr auto is_digits(char const* s, std::size_t len) noexcept -> bool {
  for (std::size_t i = 0; i < len; ++i) {
    if (s[i] < '0' || s[i] > '9') {
      return false;
    }
  }
  return true;
}

/**
 * @brief ISO 8601 形式 "YYYY-MM-DD" の日付文字列を year_month_day に変換する
 *
 * @param s 日付文字列の先頭ポインタ
 * @param len 文字列長。10未満なら空の year_month_day を返す
 * @return std::chrono::year_month_day 変換した年月日
 * @note 桁位置は固定（0-3:年, 5-6:月, 8-9:日）。区切り文字の妥当性は検証しない
 */
[[nodiscard]] constexpr auto parse_ymd_iso(char const* s, std::size_t len) noexcept -> std::chrono::year_month_day {
  using namespace std::chrono;
  if (len < 10) {
    return {};
  }
  auto const y = year{decode_four_digits(s[0], s[1], s[2], s[3])};
  auto const m = month{decode_two_digits(s[5], s[6])};
  auto const d = day{decode_two_digits(s[8], s[9])};
  return y / m / d;
}

/**
 * @brief __DATE__ マクロ形式 "Mmm DD YYYY" の日付文字列を year_month_day に変換する
 *
 * @param s 日付文字列の先頭ポインタ
 * @param len 文字列長。11未満なら空の year_month_day を返す
 * @return std::chrono::year_month_day 変換した年月日
 * @note 日はスペース詰め（例 "Jan  1 2024"）に対応し、先頭が空白なら1桁として解釈する
 */
[[nodiscard]] constexpr auto parse_ymd_macro(char const* s, std::size_t len) noexcept -> std::chrono::year_month_day {
  using namespace std::chrono;
  if (len < 11) {
    return {};
  }
  auto const m = month{month_name_to_number(s, 3)};
  auto const d = (s[4] == ' ')
                   ? day{static_cast<unsigned>(s[5] - '0')}
                   : day{decode_two_digits(s[4], s[5])};
  auto const y = year{decode_four_digits(s[7], s[8], s[9], s[10])};
  return y / m / d;
}

/**
 * @brief "HH:MM:SS" 形式の時刻文字列を秒に変換する
 *
 * @param s 時刻文字列の先頭ポインタ
 * @param len 文字列長。8未満なら0秒を返す
 * @return std::chrono::seconds 時・分・秒を合算した経過秒数
 */
[[nodiscard]] constexpr auto parse_hms(char const* s, std::size_t len) noexcept -> std::chrono::seconds
{
  using namespace std::chrono;
  if (len < 8) {
    return {};
  }
  auto const h = hours{decode_two_digits(s[0], s[1])};
  auto const m = minutes{decode_two_digits(s[3], s[4])};
  auto const sec = seconds{decode_two_digits(s[6], s[7])};
  return h + m + sec;
}

/**
 * @brief タイムゾーンオフセット文字列を分単位のオフセットに変換する
 *
 * @param s オフセット文字列の先頭ポインタ（"Z" または "+HH:MM" / "-HH:MM"）
 * @param len 文字列長。空文字列または先頭が 'Z'/'z' なら 0 分、6未満なら空値を返す
 * @return std::chrono::minutes UTC からの符号付きオフセット（分）
 */
[[nodiscard]] constexpr auto parse_tz_offset(char const* s, std::size_t len) noexcept -> std::chrono::minutes {
  using namespace std::chrono;
  if (len == 0 || s[0] == 'Z' || s[0] == 'z') {
    return minutes{0};
  }
  if (len < 6) {
    return {};
  }
  auto const sign = (s[0] == '-') ? -1 : 1;
  auto const h = decode_two_digits(s[1], s[2]);
  auto const m = decode_two_digits(s[4], s[5]);
  return minutes{sign * static_cast<int>(h * 60 + m)};
}

/**
 * @brief 0..99 の ASCII 2桁文字列を並べた参照テーブル
 */
inline constexpr char DIGIT_PAIRS[201] = "00010203040506070809"
                                         "10111213141516171819"
                                         "20212223242526272829"
                                         "30313233343536373839"
                                         "40414243444546474849"
                                         "50515253545556575859"
                                         "60616263646566676869"
                                         "70717273747576777879"
                                         "80818283848586878889"
                                         "90919293949596979899";

/**
 * @brief 符号なし整数を2桁の数字文字として書き込む
 *
 * @param dst 書き込み先（2バイト以上必要）
 * @param v 変換する値
 * @pre v < 100
 */
constexpr void write_two_digits(char* dst, unsigned v) noexcept {
  auto const idx = v * 2u;
  dst[0] = DIGIT_PAIRS[idx];
  dst[1] = DIGIT_PAIRS[idx + 1u];
}

/**
 * @brief 符号なし整数を4桁の数字文字として書き込む
 *
 * @param dst 書き込み先（4バイト以上必要）
 * @param v 変換する値
 * @pre v < 10000
 */
constexpr void write_four_digits(char* dst, unsigned v) noexcept {
  auto const hi = v / 100u;
  auto const lo = v - hi * 100u;
  write_two_digits(dst, hi);
  write_two_digits(dst + 2, lo);
}

} // namespace frozenchars::detail
