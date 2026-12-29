#pragma once

#include "detail/crush_detail.hpp"
#include "frozenchars/string.hpp"

#include <array>
#include <utility>

namespace frozenchars::json {

namespace detail {

/**
 * @brief JSON 文字列を JSON-Crush 形式の UTF-8 文字列へ変換する
 *
 * @tparam Input 入力の FrozenString
 * @return std::string 圧縮結果
 */
template <FrozenString Input>
[[nodiscard]] consteval auto crush_to_string() -> std::string {
  static_assert(frozenchars::detail::is_valid_utf8_string(Input.sv()), "frozenchars: json::crush: invalid UTF-8");
  auto const input_sv = Input.sv();

  // UTF-16 に変換し、内部で使うデリミタが入力に含まれていれば除去
  auto const u16_exp = frozenchars::json::detail::utf8_to_utf16(input_sv);
  if (!u16_exp.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush: invalid UTF-8");
  }
  std::u16string filtered;
  filtered.reserve(u16_exp->size());
  for (auto c : *u16_exp) {
    if (c != frozenchars::json::detail::JSON_CRUSH_DELIMITER) {
      filtered.push_back(c);
    }
  }

  // JSON 構造文字を短い記号へ swap
  auto const swapped = frozenchars::json::detail::json_crush_swap<char16_t>(filtered, true);

  // 繰り返し部分文字列を置換文字へ圧縮
  auto const result = frozenchars::json::detail::js_crush_utf16<char16_t>(swapped);

  // 圧縮本体に分割文字列（辞書）をデリミタ区切りで連結し、末尾に終端記号 '_' を付加
  auto output_u16 = result.crushed;
  if (!result.split.empty()) {
    output_u16.push_back(frozenchars::json::detail::JSON_CRUSH_DELIMITER);
    output_u16.append(result.split);
  }
  output_u16.push_back(u'_');

  auto output_utf8 = frozenchars::json::detail::utf16_to_utf8(output_u16);
  if (!output_utf8.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush: output is not valid UTF-8");
  }
  return std::move(*output_utf8);
}

/**
 * @brief crush の出力を保持する固定長バッファ（コンパイル時評価のキャッシュ用）
 *
 * @tparam Input 入力の FrozenString
 * @note json_crush_swap は入力を最大 2 倍の UTF-16 単位に膨張させ、1 単位は
 *       UTF-8 で最大 3 バイトになる。js_crush_utf16 は全体長を減少させるため、
 *       末尾の区切り・分割文字列・終端記号の余裕 (最大 3 * 224 バイト) を含めて
 *       `6 * length + 704` を上界とする。
 */
template <FrozenString Input>
struct crush_buffer {
  static constexpr size_t MAX_LENGTH = Input.length * 6 + 704;
  std::array<char, MAX_LENGTH> data{};
  size_t length = 0;
};

/**
 * @brief JSON 文字列を 1 回だけ crush して固定長バッファへ格納する
 *
 * @tparam Input 入力の FrozenString
 * @return crush_buffer<Input> 圧縮結果と長さ
 */
template <FrozenString Input>
[[nodiscard]] consteval auto crush_to_buffer() -> crush_buffer<Input> {
  auto const s = crush_to_string<Input>();
  crush_buffer<Input> out{};
  if (s.size() >= out.data.size()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush: output exceeds internal buffer");
  }
  out.length = s.size();
  for (size_t i = 0; i < s.size(); ++i) {
    out.data[i] = s[i];
  }
  return out;
}

/**
 * @brief crush 済み文字列を元の UTF-8 JSON テキストへ復元する
 *
 * @param input crush 出力（末尾に '_' を含む）
 * @return std::string 復元した UTF-8 JSON テキスト
 */
[[nodiscard]] consteval auto uncrush_to_string(std::string_view const input) -> std::string {
  if (input.empty() || input.back() != '_') {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::uncrush: crushed input must end with '_'");
  }
  auto const body_utf8 = input.substr(0, input.size() - 1);
  auto const u16_exp = frozenchars::json::detail::utf8_to_utf16(body_utf8);
  if (!u16_exp.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::uncrush: invalid UTF-8");
  }
  auto const& u16 = *u16_exp;

  // デリミタ U+0001 で body / split に分割
  std::u16string_view body = u16;
  std::u16string_view split;
  if (auto const delim = u16.rfind(frozenchars::json::detail::JSON_CRUSH_DELIMITER); delim != std::u16string::npos) {
    body = std::u16string_view(u16.data(), delim);
    split = std::u16string_view(u16.data() + delim + 1, u16.size() - delim - 1);
  }

  // split を正順（先頭 = 最後に使われた置換文字）に処理する。
  // 各置換文字は自分の辞書エントリ「置換文字＋元部分文字列」を末尾に持ち、
  // 置換文字は「当時の文字列全体に出現しない」文字から選ばれるため、
  // rfind は常にその辞書エントリを一意に指す。
  auto data = std::u16string(body);
  for (auto const rc : split) {
    auto const p = data.rfind(rc);
    if (p == std::u16string::npos) {
      FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::uncrush: invalid crushed input (replacement not found)");
    }
    auto const original = data.substr(p + 1);
    data.resize(p);
    size_t pos = 0;
    while ((pos = data.find(rc, pos)) != std::u16string::npos) {
      data.replace(pos, 1, original);
      pos += original.size();
    }
  }

  // JSON 構造文字を復元（swap の逆方向）
  auto const swapped_back = frozenchars::json::detail::json_crush_swap<char16_t>(data, false);
  auto const result = frozenchars::json::detail::utf16_to_utf8(swapped_back);
  if (!result.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::uncrush: expanded result is not valid UTF-8");
  }
  return *result;
}

/**
 * @brief uncrush 後の出力に必要なバッファ長をコンパイル時に算出する
 *
 * @tparam Input 入力の FrozenString
 * @return size_t 終端 '\0' を含む必要バッファ長
 */
template <FrozenString Input>
[[nodiscard]] consteval auto uncrushed_size() -> size_t {
  static_assert(frozenchars::detail::is_valid_utf8_string(Input.sv()), "frozenchars: json::uncrush: invalid UTF-8");
  return uncrush_to_string(Input.sv()).size() + 1;
}

} // namespace detail

/**
 * @brief JSON 文字列をコンパイル時に JSON-Crush 圧縮する
 *
 * @tparam Input 圧縮対象の JSON 文字列（FrozenString、非空）
 * @return FrozenString<N> 圧縮結果（N は出力長から自動決定）
 * @details UTF-16 へ変換し、区切り用デリミタを除去したうえで構造文字の swap と
 * js_crush を適用する。分割文字列があればデリミタで連結し、末尾に '_' を付けて
 * UTF-8 に戻す。
 */
template <FrozenString Input>
  requires(Input.length > 0)
[[nodiscard]] [[deprecated("frozenchars::json::crush is deprecated; migrated to yase-json and will be removed in 0.11.0")]] consteval auto crush() {
  constexpr auto raw = detail::crush_to_buffer<Input>();
  auto res = FrozenString<raw.length + 1>{};
  for (size_t i = 0; i < raw.length; ++i) {
    res.buffer[i] = raw.data[i];
  }
  res.buffer[raw.length] = '\0';
  res.length = raw.length;
  return res;
}

/**
 * @brief crush 済み JSON をコンパイル時に復元する
 *
 * @tparam Input crush 出力（FrozenString、末尾 '_' を含む）
 * @return FrozenString<N> 復元した UTF-8 JSON テキスト（N は自動決定）
 * @details 辞書を逆展開して置換文字を元の部分文字列へ戻し、構造文字を復元する。
 */
template <FrozenString Input>
  requires(Input.length > 0)
[[nodiscard]] [[deprecated("frozenchars::json::uncrush is deprecated; migrated to yase-json and will be removed in 0.11.0")]] consteval auto uncrush() {
  // 辞書の連鎖展開で出力長が入力長に対して指数関数的に膨張し得るため固定上限バッファを使わず、
  // サイズ算出と本体で 2 回評価する（crush は固定長バッファで 1 回評価）。
  constexpr auto N = detail::uncrushed_size<Input>();
  auto const result = detail::uncrush_to_string(Input.sv());
  auto res = FrozenString<N>{};
  for (size_t i = 0; i < result.size(); ++i) {
    res.buffer[i] = result[i];
  }
  res.buffer[result.size()] = '\0';
  res.length = result.size();
  return res;
}

} // namespace frozenchars::json
