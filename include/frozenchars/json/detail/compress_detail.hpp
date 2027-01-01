#pragma once

#include "frozenchars/config.hpp"
#include "frozenchars/detail/utf8.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace frozenchars::json {

/**
 * @brief JSON の入れ子深度の上限
 *
 * @details parse_value / parse_array / parse_object の再帰が深くなりすぎた場合の
 * スタック枯渇を防ぐ。この上限を超える JSON は不正として扱う。
 */
inline constexpr size_t max_depth = 512;

namespace detail {

/**
 * @brief JSON 値の種別
 */
enum class json_type : uint8_t { null, boolean, number, string, array, object };

/**
 * @brief パース済み JSON 値を表すノード
 *
 * @details 配列・オブジェクトの子要素は @ref arr に格納する。オブジェクトの場合は
 * @ref keys と @ref arr が同じインデックスで対応する（並列配列）。文字列は元入力への
 * ビューを保持するため、入力文字列の寿命に依存する。
 */
struct json_value {
  json_type type = json_type::null;         ///< この値の種別
  bool bool_val = false;                    ///< boolean 型のときの真偽値
  std::string_view str_val{};               ///< string/number 型のときの元文字列ビュー
  std::vector<json_value> arr{};            ///< array/object 型のときの子要素
  std::vector<std::string_view> keys{};     ///< object 型のときのキー（arr と同一インデックスで対応）
};

/**
 * @brief 16進数字1桁を数値に変換する
 * @return 0〜15。16進数字でなければ 255
 */
constexpr auto hex_digit_value(char c) noexcept -> int {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return 255;
}

/**
 * @brief `\uXXXX` の16進4桁を読み取る
 *
 * @param s 対象文字列
 * @param p 4桁の先頭位置。読み取り後で次の文字を指す
 * @return std::expected<int, std::errc> コードポイント。桁不足・非16進なら invalid_argument
 */
[[nodiscard]] constexpr auto read_hex4(std::string_view const s, size_t& p) noexcept -> std::expected<int, std::errc> {
  if (p + 4 > s.size()) return std::unexpected(std::errc::invalid_argument);
  auto value = 0;
  for (auto i = 0uz; i < 4uz; ++i) {
    auto const digit = hex_digit_value(s[p + i]);
    if (digit == 255) return std::unexpected(std::errc::invalid_argument);
    value = (value << 4) | digit;
  }
  p += 4;
  return value;
}

/**
 * @brief 空白文字（スペース・タブ・改行・復帰）を読み飛ばす
 *
 * @param s 対象文字列
 * @param p 現在位置。空白でない文字まで進める
 */
constexpr auto skip_ws(std::string_view const s, size_t& p) noexcept -> void {
  while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p;
}

/**
 * @brief ダブルクォートで囲まれた JSON 文字列をパースする
 *
 * @param s 対象文字列
 * @param p 開始位置（'"' を指す）。終端クォートの次まで進める
 * @return std::expected<std::string_view, std::errc> 前後のクォートを含む文字列ビュー。不正は invalid_argument
 * @details RFC 8259 の string  Production に従い、エスケープ文字（`"` `\` `/` `b` `f` `n` `r` `t` `u`）と
 * `\uXXXX` の16進4桁、サロゲートペアを検証する。生の制御文字（0x20 未満）は受け付けない。
 */
template <bool ValidateUtf8 = true>
[[nodiscard]] constexpr auto parse_string(std::string_view const s, size_t& p) noexcept -> std::expected<std::string_view, std::errc> {
  if (p >= s.size() || s[p] != '"') return std::unexpected(std::errc::invalid_argument);
  auto const start = p;
  ++p;
  while (p < s.size() && s[p] != '"') {
    auto const c = s[p];
    // 生の制御文字は禁止（RFC 8259）
    if (static_cast<unsigned char>(c) < 0x20) return std::unexpected(std::errc::invalid_argument);
    if (c != '\\') {
      if constexpr (ValidateUtf8) {
        if (static_cast<unsigned char>(c) < 0x80) {
          ++p;
          continue;
        }
        auto const length = frozenchars::detail::utf8_sequence_length(s, p);
        if (length == 0)
          return std::unexpected(std::errc::invalid_argument);
        p += length;
      } else {
        ++p;
      }
      continue;
    }
    ++p;
    if (p >= s.size()) return std::unexpected(std::errc::invalid_argument);
    auto const esc = s[p++];
    switch (esc) {
      case '"': case '\\': case '/': case 'b': case 'f': case 'n': case 'r': case 't':
        break;
      case 'u': {
        auto const unit = read_hex4(s, p);
        if (!unit) return std::unexpected(std::errc::invalid_argument);
        auto const code = *unit;
        // サロゲートペアを要求する（単独の高/低サロゲートは不正）
        if (code >= 0xD800 && code <= 0xDBFF) {
          if (p + 1 >= s.size() || s[p] != '\\' || s[p + 1] != 'u') return std::unexpected(std::errc::invalid_argument);
          p += 2;
          auto const low = read_hex4(s, p);
          if (!low || *low < 0xDC00 || *low > 0xDFFF) return std::unexpected(std::errc::invalid_argument);
        } else if (code >= 0xDC00 && code <= 0xDFFF) {
          return std::unexpected(std::errc::invalid_argument);
        }
        break;
      }
      default:
        return std::unexpected(std::errc::invalid_argument);
    }
  }
  if (p >= s.size()) return std::unexpected(std::errc::invalid_argument);
  ++p;
  return std::string_view(s.data() + start, p - start);
}

/**
 * @brief 任意の JSON 値をパースする（前方宣言）
 *
 * @param depth 現在の入れ子深度。max_depth を超えたら invalid_argument
 */
template <bool ValidateUtf8 = true>
[[nodiscard]] constexpr auto parse_value(std::string_view const s, size_t& p, size_t depth) noexcept -> std::expected<json_value, std::errc>;

/**
 * @brief JSON 数値をパースする
 *
 * @param s 対象文字列
 * @param p 開始位置。数値の終端まで進める
 * @return std::expected<json_value, std::errc> number 型の値。不正は invalid_argument
 * @details RFC 8259 の number Production（`-? (0 | [1-9][0-9]*) (. [0-9]+)? ([eE] [+-]? [0-9]+)?`）に
 * 厳密に従い、整数部・小数部・指数部の桁が足りないもの、先行ゼロ、符号の重複を拒否する。
 * 数値の原文は str_val に保持し、値は変換しない（書式を保つため）。
 */
[[nodiscard]] constexpr auto parse_number(std::string_view const s, size_t& p) noexcept
  -> std::expected<json_value, std::errc> {
  auto const start = p;
  if (p < s.size() && s[p] == '-') ++p;
  // 整数部: 0 単体 または [1-9][0-9]*
  if (p >= s.size() || s[p] < '0' || s[p] > '9') return std::unexpected(std::errc::invalid_argument);
  if (s[p] == '0') {
    ++p;
    if (p < s.size() && s[p] >= '0' && s[p] <= '9') return std::unexpected(std::errc::invalid_argument);
  } else {
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
  }
  // 小数部: '.' [0-9]+（小数点が孤立していれば不正）
  if (p < s.size() && s[p] == '.') {
    ++p;
    auto const digits = p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    if (p == digits) return std::unexpected(std::errc::invalid_argument);
  }
  // 指数部: [eE] [+-]? [0-9]+
  if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
    ++p;
    if (p < s.size() && (s[p] == '+' || s[p] == '-')) ++p;
    auto const digits = p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    if (p == digits) return std::unexpected(std::errc::invalid_argument);
  }
  auto const num_str = std::string_view(s.data() + start, p - start);
  return json_value{json_type::number, false, num_str, {}, {}};
}

/**
 * @brief JSON 配列をパースする
 *
 * @param s 対象文字列
 * @param p 開始位置（'[' を指す）。閉じ ']' の次まで進める
 * @return std::expected<json_value, std::errc> array 型の値。不正は invalid_argument
 */
template <bool ValidateUtf8 = true>
[[nodiscard]] constexpr auto parse_array(std::string_view const s, size_t& p, size_t depth) noexcept -> std::expected<json_value, std::errc> {
  if (depth > max_depth) return std::unexpected(std::errc::invalid_argument);
  ++p;
  skip_ws(s, p);
  std::vector<json_value> arr;
  if (p < s.size() && s[p] == ']') { ++p; return json_value{json_type::array, false, {}, std::move(arr), {}}; }
  while (true) {
    skip_ws(s, p);
    auto elem = parse_value<ValidateUtf8>(s, p, depth + 1);
    if (!elem) return std::unexpected(elem.error());
    arr.push_back(std::move(*elem));
    skip_ws(s, p);
    if (p < s.size() && s[p] == ',') { ++p; continue; }
    if (p < s.size() && s[p] == ']') { ++p; break; }
    return std::unexpected(std::errc::invalid_argument);
  }
  return json_value{json_type::array, false, {}, std::move(arr), {}};
}

/**
 * @brief JSON オブジェクトをパースする
 *
 * @param s 対象文字列
 * @param p 開始位置（'{' を指す）。閉じ '}' の次まで進める
 * @return std::expected<json_value, std::errc> object 型の値。不正は invalid_argument
 * @details キーは keys、値は arr に同一インデックスで格納する
 */
template <bool ValidateUtf8 = true>
[[nodiscard]] constexpr auto parse_object(std::string_view const s, size_t& p, size_t depth) noexcept -> std::expected<json_value, std::errc> {
  if (depth > max_depth) return std::unexpected(std::errc::invalid_argument);
  ++p;
  skip_ws(s, p);
  std::vector<std::string_view> keys;
  std::vector<json_value> vals;
  if (p < s.size() && s[p] == '}') { ++p; return json_value{json_type::object, false, {}, std::move(vals), std::move(keys)}; }
  while (true) {
    skip_ws(s, p);
    auto key = parse_string<ValidateUtf8>(s, p);
    if (!key) return std::unexpected(key.error());
    skip_ws(s, p);
    if (p >= s.size() || s[p] != ':') return std::unexpected(std::errc::invalid_argument);
    ++p;
    skip_ws(s, p);
    keys.push_back(*key);
    auto val = parse_value<ValidateUtf8>(s, p, depth + 1);
    if (!val) return std::unexpected(val.error());
    vals.push_back(std::move(*val));
    skip_ws(s, p);
    if (p < s.size() && s[p] == ',') { ++p; continue; }
    if (p < s.size() && s[p] == '}') { ++p; break; }
    return std::unexpected(std::errc::invalid_argument);
  }
  return json_value{json_type::object, false, {}, std::move(vals), std::move(keys)};
}

/**
 * @brief 先頭文字から種別を判定して任意の JSON 値をパースする
 *
 * @param s 対象文字列
 * @param p 開始位置。値の終端まで進める
 * @return std::expected<json_value, std::errc> パースした値。不正は invalid_argument
 */
template <bool ValidateUtf8>
[[nodiscard]] constexpr auto parse_value(std::string_view const s, size_t& p, size_t depth) noexcept -> std::expected<json_value, std::errc> {
  if (depth > max_depth) return std::unexpected(std::errc::invalid_argument);
  skip_ws(s, p);
  if (p >= s.size()) return std::unexpected(std::errc::invalid_argument);
  auto const c = s[p];
  if (c == '{')
    return parse_object<ValidateUtf8>(s, p, depth);
  if (c == '[')
    return parse_array<ValidateUtf8>(s, p, depth);
  if (c == '"') {
    auto str = parse_string<ValidateUtf8>(s, p);
    if (!str) return std::unexpected(str.error());
    return json_value{json_type::string, false, *str, {}, {}};
  }
  auto starts_with = [&](size_t pos, std::string_view pat) -> bool {
    if (pat.size() > s.size() - pos) return false;
    for (size_t i = 0; i < pat.size(); ++i) if (s[pos + i] != pat[i]) return false;
    return true;
  };
  if (c == 't' && starts_with(p, "true"))  { p += 4; return json_value{json_type::boolean, true, {}, {}, {}}; }
  if (c == 'f' && starts_with(p, "false")) { p += 5; return json_value{json_type::boolean, false, {}, {}, {}}; }
  if (c == 'n' && starts_with(p, "null"))  { p += 4; return json_value{json_type::null, false, {}, {}, {}}; }
  if (c == '-' || (c >= '0' && c <= '9')) {
    auto num = parse_number(s, p);
    if (!num) return std::unexpected(num.error());
    return num;
  }
  return std::unexpected(std::errc::invalid_argument);
}

/**
 * @brief JSON 文字列全体をパースする
 *
 * @param s JSON 文字列
 * @return std::expected<json_value, std::errc> ルート値。不正・末尾余剰は invalid_argument
 */
[[nodiscard]] constexpr auto parse_json(std::string_view const s) noexcept
  -> std::expected<json_value, std::errc> {
  size_t p = 0;
  // 圧縮処理は不正な UTF-8 バイトもそのまま保つ。構文検証側で別途 UTF-8 を検証する。
  auto val = parse_value<false>(s, p, 1);
  if (!val) return std::unexpected(val.error());
  skip_ws(s, p);
  if (p != s.size()) return std::unexpected(std::errc::invalid_argument);
  return val;
}

/**
 * @brief JSON 文字列内でエスケープや制御文字を気にせず読み飛ばせる ASCII 文字テーブル
 */
inline constexpr auto SAFE_JSON_STR_CHAR = []() consteval {
  std::array<std::uint8_t, 256> table{};
  for (std::size_t i = 0x20; i < 0x80; ++i) {
    if (i != '"' && i != '\\')
      table[i] = 1;
  }
  return table;
}();

/**
 * @brief ダブルクォートで囲まれた JSON 文字列を検証する
 *
 * @param s 対象文字列
 * @param p 開始位置（'"' を指す）。終端クォートの次まで進める
 * @return bool 妥当な JSON 文字列なら true
 */
[[nodiscard]] constexpr auto validate_string(std::string_view const s, size_t& p) noexcept -> bool {
  if (p >= s.size() || s[p] != '"')
    return false;
  ++p;
  auto const read_hex4 = [&](int& out) noexcept -> bool {
    if (p + 4 > s.size())
      return false;
    out = 0;
    for (auto i = 0uz; i < 4uz; ++i) {
      auto const digit = hex_digit_value(s[p + i]);
      if (digit == 255)
        return false;
      out = (out << 4) | digit;
    }
    p += 4;
    return true;
  };
  while (p < s.size()) {
    while (p < s.size() && SAFE_JSON_STR_CHAR[static_cast<unsigned char>(s[p])]) {
      ++p;
    }
    if (p >= s.size())
      return false;
    auto const c = static_cast<unsigned char>(s[p]);
    if (c == '"') {
      ++p;
      return true;
    }
    if (c < 0x20u)
      return false;
    if (c == '\\') {
      ++p;
      if (p >= s.size())
        return false;
      auto const esc = s[p++];
      switch (esc) {
      case '"':
      case '\\':
      case '/':
      case 'b':
      case 'f':
      case 'n':
      case 'r':
      case 't':
        break;
      case 'u': {
        int code = 0;
        if (!read_hex4(code))
          return false;
        if (code >= 0xD800 && code <= 0xDBFF) {
          if (p + 1 >= s.size() || s[p] != '\\' || s[p + 1] != 'u')
            return false;
          p += 2;
          int low = 0;
          if (!read_hex4(low) || low < 0xDC00 || low > 0xDFFF)
            return false;
        } else if (code >= 0xDC00 && code <= 0xDFFF) {
          return false;
        }
        break;
      }
      default:
        return false;
      }
      continue;
    }
    auto const length = frozenchars::detail::utf8_sequence_length(s, p);
    if (length == 0)
      return false;
    p += length;
  }
  return false;
}

/**
 * @brief JSON 数値を検証する
 *
 * @param s 対象文字列
 * @param p 開始位置。数値の終端まで進める
 * @return bool RFC 8259 の number Production に従うなら true
 */
[[nodiscard]] constexpr auto validate_number(std::string_view const s, size_t& p) noexcept -> bool {
  if (p < s.size() && s[p] == '-')
    ++p;
  // 整数部: 0 単体 または [1-9][0-9]*
  if (p >= s.size() || s[p] < '0' || s[p] > '9')
    return false;
  if (s[p] == '0') {
    ++p;
    if (p < s.size() && s[p] >= '0' && s[p] <= '9')
      return false;
  } else {
    while (p < s.size() && s[p] >= '0' && s[p] <= '9')
      ++p;
  }
  // 小数部: '.' [0-9]+
  if (p < s.size() && s[p] == '.') {
    ++p;
    auto const digits = p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9')
      ++p;
    if (p == digits)
      return false;
  }
  // 指数部: [eE] [+-]? [0-9]+
  if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
    ++p;
    if (p < s.size() && (s[p] == '+' || s[p] == '-'))
      ++p;
    auto const digits = p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9')
      ++p;
    if (p == digits)
      return false;
  }
  return true;
}

/**
 * @brief JSON 文字列が構文的に妥当かを判定する
 *
 * @param s 検証する文字列
 * @return bool 全体を過不足なくパースできれば true、不正や余分な内容があれば false
 * @note 入れ子深度が frozenchars::json::max_depth を超える場合も false
 */
[[nodiscard]] constexpr auto validate_json(std::string_view const s) noexcept -> bool {
  constexpr std::size_t WORDS = (max_depth + 63u) / 64u;
  std::uint64_t is_object[WORDS]{};
  auto const n = s.size();
  size_t p = 0;
  size_t depth = 0;
  enum class expect_mode : std::uint8_t { value, object_key, after_value };
  auto mode = expect_mode::value;
  auto const starts_with = [&](std::string_view lit) noexcept -> bool {
    if (lit.size() > n - p)
      return false;
    for (size_t i = 0; i < lit.size(); ++i) {
      if (s[p + i] != lit[i])
        return false;
    }
    return true;
  };

  while (true) {
    if (mode == expect_mode::value) {
      skip_ws(s, p);
      if (p >= n)
        return false;
      auto const c = s[p];
      if (c == '{' || c == '[') {
        auto const is_obj = c == '{';
        auto const bit = std::uint64_t{1} << (depth & 63u);
        if (is_obj) {
          is_object[depth >> 6] |= bit;
        } else {
          is_object[depth >> 6] &= ~bit;
        }
        ++depth;
        ++p;
        skip_ws(s, p);
        auto const close = is_obj ? '}' : ']';
        if (p < n && s[p] == close) {
          ++p;
          --depth;
          mode = expect_mode::after_value;
        } else {
          if (depth >= max_depth)
            return false;
          mode = is_obj ? expect_mode::object_key : expect_mode::value;
        }
        continue;
      }
      if (c == '"') {
        if (!validate_string(s, p))
          return false;
      } else if (c == 't') {
        if (!starts_with("true"))
          return false;
        p += 4;
      } else if (c == 'f') {
        if (!starts_with("false"))
          return false;
        p += 5;
      } else if (c == 'n') {
        if (!starts_with("null"))
          return false;
        p += 4;
      } else if (c == '-' || (c >= '0' && c <= '9')) {
        if (!validate_number(s, p))
          return false;
      } else {
        return false;
      }
      mode = expect_mode::after_value;
      continue;
    }
    if (mode == expect_mode::object_key) {
      skip_ws(s, p);
      if (!validate_string(s, p))
        return false;
      skip_ws(s, p);
      if (p >= n || s[p] != ':')
        return false;
      ++p;
      mode = expect_mode::value;
      continue;
    }
    // mode == expect_mode::after_value
    skip_ws(s, p);
    if (depth == 0)
      return p == n;
    if (p >= n)
      return false;
    auto const idx = depth - 1;
    auto const is_obj = (is_object[idx >> 6] & (std::uint64_t{1} << (idx & 63u))) != 0;
    if (s[p] == ',') {
      ++p;
      mode = is_obj ? expect_mode::object_key : expect_mode::value;
    } else if (s[p] == (is_obj ? '}' : ']')) {
      ++p;
      --depth;
      mode = expect_mode::after_value;
    } else {
      return false;
    }
  }
}

} // namespace frozenchars::json::detail

} // namespace frozenchars::json

namespace frozenchars::json::detail {

/// Base62 エンコードで使用する文字集合（0-9, A-Z, a-z の順）
constexpr auto BASE62_CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

/**
 * @brief 符号なし整数を Base62 文字列に変換する
 *
 * @param value 変換する値
 * @return std::string Base62 表現。0 のときは "0"
 */
[[nodiscard]] constexpr auto to_base62(uint64_t value) -> std::string {
  if (value == 0) return "0";
  std::string result;
  while (value > 0) {
    result.push_back(BASE62_CHARS[value % 62]);
    value /= 62;
  }
  std::reverse(result.begin(), result.end());
  return result;
}

/**
 * @brief Base62 文字列を符号なし整数に変換する
 *
 * @param s 変換する Base62 文字列
 * @return std::expected<uint64_t, std::errc> 変換結果。空文字・不正文字は invalid_argument、オーバーフローは result_out_of_range
 */
[[nodiscard]] constexpr auto from_base62(std::string_view const s) noexcept
  -> std::expected<uint64_t, std::errc> {
  if (s.empty())
    return std::unexpected(std::errc::invalid_argument);
  constexpr auto MAX = std::numeric_limits<uint64_t>::max();
  uint64_t value = 0;
  for (auto const c : s) {
    uint64_t digit = 0;
    if (c >= '0' && c <= '9') {
      digit = static_cast<uint64_t>(c - '0');
    } else if (c >= 'A' && c <= 'Z') {
      digit = static_cast<uint64_t>(c - 'A' + 10);
    } else if (c >= 'a' && c <= 'z') {
      digit = static_cast<uint64_t>(c - 'a' + 36);
    } else {
      return std::unexpected(std::errc::invalid_argument);
    }
    if (value > (MAX - digit) / 62) {
      return std::unexpected(std::errc::result_out_of_range);
    }
    value = value * 62 + digit;
  }
  return value;
}

/**
 * @brief JSON 値を圧縮用の中間文字列表現に変換する
 *
 * @param val 変換する値
 * @return std::string 各スカラー値の有効な JSON リテラル原文。
 * string / number は元入力のクォート・エスケープ・小数を保持する。
 * 配列・オブジェクトは再帰的に展開する
 */
[[nodiscard]] constexpr auto value_to_string(json_value const& val) -> std::string {
  switch (val.type) {
  case json_type::null: return "null";
  case json_type::boolean: return val.bool_val ? "true" : "false";
  case json_type::number: return std::string(val.str_val);
  case json_type::string: return std::string(val.str_val);
  case json_type::array: {
    std::string r = "[";
    for (size_t i = 0; i < val.arr.size(); ++i) {
      if (i > 0) r += ",";
      r += value_to_string(val.arr[i]);
    }
    r += "]";
    return r;
  }
  case json_type::object: {
    std::string r = "{";
    for (size_t i = 0; i < val.keys.size(); ++i) {
      if (i > 0) r += ",";
      r += std::string(val.keys[i]);
      r += ":";
      r += value_to_string(val.arr[i]);
    }
    r += "}";
    return r;
  }
  }
  return {};
}

/**
 * @brief 圧縮中に登場した値の一覧を保持する
 */
struct CompressMemory {
  std::vector<std::string> values;       ///< 登録順に格納した値テーブル（出力に使用）
};

/**
 * @brief 値をテーブルに登録し、その参照インデックスを Base62 で返す
 *
 * @param mem 値テーブル
 * @param serialized 登録する直列化済み文字列
 * @return std::string 既存なら既存インデックス、新規なら追加後のインデックスの Base62 表現
 */
[[nodiscard]] constexpr auto get_or_add_value(CompressMemory& mem, std::string const& serialized) -> std::string {
  for (size_t i = 0; i < mem.values.size(); ++i) {
    if (mem.values[i] == serialized) {
      return to_base62(static_cast<uint64_t>(i));
    }
  }
  mem.values.push_back(serialized);
  return to_base62(static_cast<uint64_t>(mem.values.size() - 1));
}

/**
 * @brief JSON 値を圧縮表現に変換する（前方宣言）
 */
[[nodiscard]] constexpr auto compress_value(CompressMemory& mem, json_value const& val) -> std::string;

/**
 * @brief オブジェクトを圧縮表現に変換する
 *
 * @param mem 値テーブル
 * @param val object 型の JSON 値
 * @return std::string キーはそのまま、値はテーブル参照に置換した "{k:v,...}" 形式
 */
[[nodiscard]] constexpr auto compress_object(CompressMemory& mem, json_value const& val) -> std::string {
  std::string result = "{";
  for (size_t i = 0; i < val.keys.size(); ++i) {
    if (i > 0) result += ",";
    result += std::string(val.keys[i]);
    result += ":";
    result += compress_value(mem, val.arr[i]);
  }
  result += "}";
  return result;
}

/**
 * @brief 配列を圧縮表現に変換する
 *
 * @param mem 値テーブル
 * @param val array 型の JSON 値
 * @return std::string 各要素をテーブル参照に置換した "[v,...]" 形式
 */
[[nodiscard]] constexpr auto compress_array(CompressMemory& mem, json_value const& val) -> std::string {
  std::string result = "[";
  for (size_t i = 0; i < val.arr.size(); ++i) {
    if (i > 0) result += ",";
    result += compress_value(mem, val.arr[i]);
  }
  result += "]";
  return result;
}

/**
 * @brief JSON 値を圧縮表現に変換する
 *
 * @param mem 値テーブル
 * @param val 対象の JSON 値
 * @return std::string スカラー値はテーブル参照、配列・オブジェクトは構造を保った圧縮表現
 */
[[nodiscard]] constexpr auto compress_value(CompressMemory& mem, json_value const& val) -> std::string {
  switch (val.type) {
  case json_type::null:
  case json_type::boolean:
  case json_type::number:
  case json_type::string: {
    auto const s = value_to_string(val);
    auto const ref = get_or_add_value(mem, s);
    return "\"" + ref + "\"";
  }
  case json_type::array: return compress_array(mem, val);
  case json_type::object: return compress_object(mem, val);
  }
  return {};
}

/**
 * @brief JSON ツリー全体を圧縮した JSON 文字列に変換する
 *
 * @param root ルート値
 * @return std::string 値テーブル "values" と圧縮済みルート参照 "root" を持つ JSON 文字列
 */
[[nodiscard]] constexpr auto compress_to_string(json_value const& root) -> std::string {
  CompressMemory mem;
  auto const encoded_root = compress_value(mem, root);

  std::string result = R"({"values":[)";
  for (size_t i = 0; i < mem.values.size(); ++i) {
    if (i > 0) result += ",";
    result += mem.values[i];
  }
  result += "],\"root\":";
  result += encoded_root;
  result += "}";
  return result;
}

} // namespace frozenchars::json::detail
