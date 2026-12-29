#pragma once

#include <string_view>
#include <utility>

#include "detail/compress_detail.hpp"
#include "detail/crush_detail.hpp"
#include "frozenchars/json/crush.hpp"
#include "frozenchars/string.hpp"

namespace frozenchars::json {

/**
 * @brief JSON 文字列が構文的に妥当かを判定する
 *
 * @param input 検証する文字列
 * @return bool 妥当なら true
 */
[[nodiscard]] constexpr auto validate_json(std::string_view input) noexcept -> bool {
  return detail::validate_json(input);
}

namespace detail {

/**
 * @brief compress 後の出力に必要なバッファ長をコンパイル時に算出する
 *
 * @tparam Input 入力の FrozenString
 * @return size_t 終端 '\0' を含む必要バッファ長
 * @note compress() の戻り値型 FrozenString<N> の N を決定するために使う。
 */
template <FrozenString Input>
[[nodiscard]] consteval auto compressed_size() -> size_t {
  auto const parsed = frozenchars::json::detail::parse_json(Input.sv());
  if (!parsed.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::compress: invalid JSON input");
  }
  auto const result = frozenchars::json::detail::compress_to_string(*parsed);
  return result.size() + 1;
}

/**
 * @brief 圧縮済み JSON を元の JSON テキストへ復元する
 *
 * @param input 圧縮済み JSON 文字列（compress の出力形式）
 * @return std::string 復元した JSON テキスト
 */
[[nodiscard]] consteval auto decompress_to_string(std::string_view const input) -> std::string {
  auto const parsed_exp = frozenchars::json::detail::parse_json(input);
  if (!parsed_exp.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: invalid compressed JSON");
  }
  auto const& parsed = *parsed_exp;

  // 値テーブルの各要素を JSON リテラルテキストへ復元する
  auto literal_of = [](frozenchars::json::detail::json_value const& v) -> std::string {
    using frozenchars::json::detail::json_type;
    switch (v.type) {
    case json_type::null: return "null";
    case json_type::boolean: return v.bool_val ? "true" : "false";
    case json_type::number: return std::string(v.str_val);
    case json_type::string: return std::string(v.str_val);
    default:
      FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: invalid value table entry");
    }
    return {};
  };

  std::vector<std::string> values;
  frozenchars::json::detail::json_value const* root_val = nullptr;
  if (parsed.type == frozenchars::json::detail::json_type::object) {
    for (size_t i = 0; i < parsed.keys.size(); ++i) {
      auto key = parsed.keys[i];
      if (key.size() >= 2 && key.front() == '"' && key.back() == '"') {
        key = key.substr(1, key.size() - 2);
      }
      if (key == "values") {
        if (parsed.arr[i].type != frozenchars::json::detail::json_type::array) {
          FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: values must be an array");
        }
        for (auto const& e : parsed.arr[i].arr) values.push_back(literal_of(e));
      } else if (key == "root") {
        root_val = &parsed.arr[i];
      }
    }
  }
  if (root_val == nullptr) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: missing root");
  }

  // root を再帰的に再構築する。文字列は Base62 参照として values へ解決する
  auto rebuild = [&](auto&& self, frozenchars::json::detail::json_value const& v) -> std::string {
    using frozenchars::json::detail::json_type;
    switch (v.type) {
    case json_type::object: {
      std::string r = "{";
      for (size_t i = 0; i < v.keys.size(); ++i) {
        if (i > 0) r += ",";
        r += std::string(v.keys[i]);
        r += ":";
        r += self(self, v.arr[i]);
      }
      r += "}";
      return r;
    }
    case json_type::array: {
      std::string r = "[";
      for (size_t i = 0; i < v.arr.size(); ++i) {
        if (i > 0) r += ",";
        r += self(self, v.arr[i]);
      }
      r += "]";
      return r;
    }
    case json_type::string: {
      auto ref = v.str_val;
      if (ref.size() >= 2 && ref.front() == '"' && ref.back() == '"') {
        ref = ref.substr(1, ref.size() - 2);
      }
      auto const base62_idx = frozenchars::json::detail::from_base62(ref);
      if (!base62_idx.has_value()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: invalid Base62 reference");
      }
      auto const idx = *base62_idx;
      if (idx >= values.size()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: reference out of range");
      }
      return values[idx];
    }
    default:
      FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::decompress: invalid compressed root");
    }
    return {};
  };

  return rebuild(rebuild, *root_val);
}

/**
 * @brief decompress 後の出力に必要なバッファ長をコンパイル時に算出する
 *
 * @tparam Input 入力の FrozenString
 * @return size_t 終端 '\0' を含む必要バッファ長
 */
template <FrozenString Input>
[[nodiscard]] consteval auto decompressed_size() -> size_t {
  return decompress_to_string(Input.sv()).size() + 1;
}

/**
 * @brief compress → crush を連続適用した UTF-8 文字列をコンパイル時に算出する
 *
 * @tparam Input 入力の FrozenString
 * @return std::string crush_compress の出力文字列
 */
template <FrozenString Input>
[[nodiscard]] consteval auto crush_compress_to_string() -> std::string {
  static_assert(frozenchars::detail::is_valid_utf8_string(Input.sv()), "frozenchars: json::crush_compress: invalid UTF-8");

  // まず構造圧縮（重複値をテーブル参照へ）
  auto const parsed = frozenchars::json::detail::parse_json(Input.sv());
  if (!parsed.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush_compress: invalid JSON input");
  }
  auto const compressed_str = frozenchars::json::detail::compress_to_string(*parsed);

  // 続けて JSON-Crush 圧縮：UTF-16変換→デリミタ除去→swap→js_crush
  auto const u16_exp = frozenchars::json::detail::utf8_to_utf16(compressed_str);
  if (!u16_exp.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush_compress: invalid UTF-8");
  }
  auto u16 = *u16_exp;
  {
    std::u16string filtered;
    filtered.reserve(u16.size());
    for (auto c : u16) {
      if (c != frozenchars::json::detail::JSON_CRUSH_DELIMITER) {
        filtered.push_back(c);
      }
    }
    u16 = std::move(filtered);
  }
  auto const swapped = frozenchars::json::detail::json_crush_swap<char16_t>(u16, true);
  auto const crush_result = frozenchars::json::detail::js_crush_utf16<char16_t>(swapped);
  // 圧縮本体に分割文字列をデリミタ区切りで連結し、末尾に終端記号 '_' を付加
  auto output_u16 = crush_result.crushed;
  if (!crush_result.split.empty()) {
    output_u16.push_back(frozenchars::json::detail::JSON_CRUSH_DELIMITER);
    output_u16.append(crush_result.split);
  }
  output_u16.push_back(u'_');
  auto const output_utf8 = frozenchars::json::detail::utf16_to_utf8(output_u16);
  if (!output_utf8.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush_compress: output is not valid UTF-8");
  }
  return *output_utf8;
}

/**
 * @brief crush_compress 後の出力に必要なバッファ長をコンパイル時に算出する
 *
 * @tparam Input 入力の FrozenString
 * @return size_t 終端 '\0' を含む必要バッファ長
 */
template <FrozenString Input>
[[nodiscard]] consteval auto crush_compressed_size() -> size_t {
  return crush_compress_to_string<Input>().size() + 1;
}

/**
 * @brief json::crush_compress の非 deprecated 実装本体
 *
 * @tparam Input 圧縮対象の JSON 文字列（FrozenString、非空）
 * @return FrozenString<N> compress → crush を連続適用した結果（N は自動決定）
 */
template <FrozenString Input>
[[nodiscard]] consteval auto crush_compress_impl() -> FrozenString<crush_compressed_size<Input>()> {
  // 戻り値型から N を取得し、サイズ算出の再評価を避ける
  using result_t = decltype(crush_compress_impl<Input>());
  constexpr auto N = std::tuple_size_v<decltype(result_t::buffer)>;
  auto const output_u8 = crush_compress_to_string<Input>();
  // N は出力長から算出する。境界超過は consteval 評価時点でコンパイルエラーになる
  if (output_u8.size() >= N) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::crush_compress: output exceeds internal buffer");
  }

  auto res = result_t{};
  for (size_t i = 0; i < output_u8.size(); ++i) {
    res.buffer[i] = output_u8[i];
  }
  res.buffer[output_u8.size()] = '\0';
  res.length = output_u8.size();
  return res;
}

} // namespace detail

/**
 * @brief JSON 文字列をコンパイル時に構造圧縮する
 *
 * @tparam Input 圧縮対象の JSON 文字列（FrozenString、非空）
 * @return FrozenString<N> 値テーブルとルート参照を持つ圧縮 JSON（N は自動決定）
 * @details JSON をパースし、重複値をテーブル参照へ置き換えた JSON を生成する。
 */
template <FrozenString Input>
  requires(Input.length > 0)
[[nodiscard]] [[deprecated("frozenchars::json::compress is deprecated; migrated to yase-json and will be removed in 0.11.0")]] consteval auto compress()
    -> FrozenString<detail::compressed_size<Input>()> {
  constexpr auto N = detail::compressed_size<Input>();
  auto const parsed = frozenchars::json::detail::parse_json(Input.sv());
  if (!parsed.has_value()) {
    FROZENCHARS_CONSTEVAL_FAIL("frozenchars: json::compress: invalid JSON input");
  }
  auto const result = frozenchars::json::detail::compress_to_string(*parsed);

  auto res = FrozenString<N>{};
  for (size_t i = 0; i < result.size() && i < N - 1; ++i) {
    res.buffer[i] = result[i];
  }
  res.buffer[result.size()] = '\0';
  res.length = result.size();
  return res;
}

/**
 * @brief 圧縮済み JSON をコンパイル時に復元する
 *
 * @tparam Input 圧縮済み JSON 文字列（compress の出力、FrozenString）
 * @return FrozenString<N> 復元した JSON テキスト（N は自動決定）
 * @details 値テーブルとルート参照を元の JSON 木へ展開する。
 */
template <FrozenString Input>
  requires(Input.length > 0)
[[nodiscard]] [[deprecated("frozenchars::json::decompress is deprecated; migrated to yase-json and will be removed in 0.11.0")]] consteval auto decompress()
    -> FrozenString<detail::decompressed_size<Input>()> {
  constexpr auto N = detail::decompressed_size<Input>();
  auto const result = detail::decompress_to_string(Input.sv());
  auto res = FrozenString<N>{};
  for (size_t i = 0; i < result.size() && i < N - 1; ++i) {
    res.buffer[i] = result[i];
  }
  res.buffer[result.size()] = '\0';
  res.length = result.size();
  return res;
}

/**
 * @brief JSON をコンパイル時に構造圧縮したうえで JSON-Crush 圧縮する
 *
 * @tparam Input 圧縮対象の JSON 文字列（FrozenString、非空）
 * @return FrozenString<N> compress → crush を連続適用した結果（N は自動決定）
 * @details まず compress で値テーブル化し、その結果を UTF-16 変換・swap・js_crush で
 * さらに圧縮する。戻り値バッファ長は crush_compressed_size で正確に算出する。
 */
template <FrozenString Input>
  requires(Input.length > 0)
[[nodiscard]] [[deprecated("frozenchars::json::crush_compress is deprecated; migrated to yase-json and will be removed in 0.11.0")]] consteval auto crush_compress()
    -> FrozenString<detail::crush_compressed_size<Input>()> {
  return detail::crush_compress_impl<Input>();
}

} // namespace frozenchars::json
