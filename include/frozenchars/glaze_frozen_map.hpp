#pragma once

#include "map.hpp"
#include "detail/glaze_detect.hpp"

#if FROZENCHARS_HAS_GLAZE
#include <glaze/json.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace frozenchars::detail {

enum class unescape_json_key_status {
  ok,
  invalid_escape,
  buffer_too_small,
};

struct unescape_json_key_result {
  unescape_json_key_status status{unescape_json_key_status::ok};
  std::string_view value{};
};

/**
 * @brief JSON のキー文字列（ダブルクォートを除いたエスケープ済みバイト列）を解除する
 *
 * `"\u0061"` のようなエスケープされたキーも frozen_map の NTTP キーと
 * 突き合わせられるようにする。不正なエスケープは invalid_escape、
 * 解除結果がバッファを超える場合は buffer_too_small を返す。
 *
 * @param raw エスケープされたままのキー
 * @param out 解除結果を書き込むバッファ
 * @return unescape_json_key_result 解除結果とステータス
 */
template <std::size_t Capacity>
[[nodiscard]] constexpr auto unescape_json_key(std::string_view raw, std::array<char, Capacity>& out) -> unescape_json_key_result {
  auto const hex = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  auto length = std::size_t{0};
  auto buffer_too_small = false;
  auto const emit = [&out, &length, &buffer_too_small](char c) -> void {
    if (length >= Capacity) {
      buffer_too_small = true;
      return;
    }
    out[length++] = c;
  };
  auto const emit_codepoint = [&emit](unsigned int cp) -> void {
    if (cp < 0x80) {
      emit(static_cast<char>(cp));
      return;
    }
    if (cp < 0x800) {
      emit(static_cast<char>(0xC0 | (cp >> 6)));
      emit(static_cast<char>(0x80 | (cp & 0x3F)));
      return;
    }
    if (cp < 0x10000) {
      emit(static_cast<char>(0xE0 | (cp >> 12)));
      emit(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      emit(static_cast<char>(0x80 | (cp & 0x3F)));
      return;
    }
    emit(static_cast<char>(0xF0 | (cp >> 18)));
    emit(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    emit(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    emit(static_cast<char>(0x80 | (cp & 0x3F)));
  };

  for (std::size_t i = 0; i < raw.size(); ++i) {
    auto const c = raw[i];
    if (c != '\\') {
      emit(c);
      continue;
    }
    if (++i >= raw.size())
      return {unescape_json_key_status::invalid_escape, {}};
    switch (raw[i]) {
    case '"':
    case '\\':
    case '/':
      emit(raw[i]);
      break;
    case 'b':
      emit('\b');
      break;
    case 'f':
      emit('\f');
      break;
    case 'n':
      emit('\n');
      break;
    case 'r':
      emit('\r');
      break;
    case 't':
      emit('\t');
      break;
    case 'u': {
      auto const read_unit = [&]() -> int {
        if (i + 4 >= raw.size())
          return -1;
        auto value = 0;
        for (auto k = 1uz; k <= 4uz; ++k) {
          auto const digit = hex(raw[i + k]);
          if (digit < 0)
            return -1;
          value = (value << 4) | digit;
        }
        i += 4;
        return value;
      };
      auto unit = read_unit();
      if (unit < 0)
        return {unescape_json_key_status::invalid_escape, {}};
      if (unit >= 0xD800 && unit <= 0xDBFF) { // サロゲートペア
        if (i + 6 >= raw.size() || raw[i + 1] != '\\' || raw[i + 2] != 'u') {
          return {unescape_json_key_status::invalid_escape, {}};
        }
        i += 2;
        auto const low = read_unit();
        if (low < 0xDC00 || low > 0xDFFF)
          return {unescape_json_key_status::invalid_escape, {}};
        unit = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
      } else if (unit >= 0xDC00 && unit <= 0xDFFF) {
        return {unescape_json_key_status::invalid_escape, {}};
      }
      emit_codepoint(static_cast<unsigned int>(unit));
      break;
    }
    default:
      return {unescape_json_key_status::invalid_escape, {}};
    }
  }
  if (buffer_too_small) {
    return {unescape_json_key_status::buffer_too_small, {}};
  }
  return {unescape_json_key_status::ok, std::string_view{out.data(), length}};
}

} // namespace frozenchars::detail

namespace glz {

/**
 * @brief frozenchars::frozen_map を Glaze の custom read/write 対象にする
 */
template <typename T, frozenchars::FrozenString... Keys>
struct meta<frozenchars::frozen_map<T, Keys...>> {
  static constexpr auto custom_read = true;
  static constexpr auto custom_write = true;
};

/**
 * @brief JSON オブジェクトから frozen_map へ読み込む
 *
 * JSON 側に存在するキーのうち、frozen_map に定義されたキーのみ反映し、
 * 未知キーは無視する。キーに JSON エスケープが含まれる場合は解除したうえで
 * 突き合わせる。
 */
template <typename T, frozenchars::FrozenString... Keys>
struct from<JSON, frozenchars::frozen_map<T, Keys...>> {
  static constexpr std::size_t max_key_length = std::max({std::size_t{1}, Keys.length...});

  template <auto Opts>
  static auto op(frozenchars::frozen_map<T, Keys...>& value,
                 is_context auto&& ctx,
                 auto&& it,
                 auto end) -> void {
    if constexpr (!check_opening_handled(Opts)) {
      if (skip_ws<Opts>(ctx, it, end)) {
        return;
      }
      if (it == end) {
        ctx.error = error_code::unexpected_end;
        return;
      }
      if (*it != '{') {
        ctx.error = error_code::syntax_error;
        return;
      }
      ++it;
      if (enter_depth(ctx)) {
        return;
      }
    }
    if (skip_ws<Opts>(ctx, it, end)) {
      return;
    }
    if (it == end) {
      if constexpr (!check_closing_handled(Opts)) {
        ctx.error = error_code::unexpected_end;
      }
      return;
    }
    if (*it == '}') {
      if constexpr (!check_closing_handled(Opts)) {
        ++it;
        --ctx.depth;
      }
      return;
    }

    while (true) {
      if (*it != '"') {
        ctx.error = error_code::syntax_error;
        return;
      }
      ++it;
      auto const key_begin = it;
      skip_string_view(ctx, it, end);
      if (ctx.error != error_code::none) {
        return;
      }
      auto const raw_key = std::string_view{key_begin, static_cast<std::size_t>(it - key_begin)};
      // RFC 8259 により JSON 文字列中の生の制御文字 (0x00..0x1F) は禁止されている
      for (auto const ch : raw_key) {
        if (static_cast<unsigned char>(ch) < 0x20) {
          ctx.error = error_code::syntax_error;
          return;
        }
      }
      if (validate_utf8_span<Opts>(ctx, key_begin, it)) {
        return;
      }
      ++it;
      if (skip_ws<Opts>(ctx, it, end)) {
        return;
      }
      if (parse_ws_colon<Opts>(ctx, it, end)) {
        return;
      }
      // エスケープを含むキーのみ解除したうえで凍結キーと突き合わせる
      auto handle_key = [&](std::string_view key) {
        if (auto const slot = value.get(key); slot) {
          parse<JSON>::op<opening_and_closing_handled_off<Opts>()>(slot->get(), ctx, it, end);
        } else {
          skip_value<JSON>::op<opening_and_closing_handled_off<Opts>()>(ctx, it, end);
        }
      };
      if (raw_key.find('\\') != std::string_view::npos) {
        auto unescaped = std::array<char, max_key_length>{};
        auto const decoded = frozenchars::detail::unescape_json_key(raw_key, unescaped);
        if (decoded.status == frozenchars::detail::unescape_json_key_status::invalid_escape) {
          ctx.error = error_code::syntax_error;
          return;
        }
        if (decoded.status == frozenchars::detail::unescape_json_key_status::ok) {
          handle_key(decoded.value);
        } else {
          skip_value<JSON>::op<opening_and_closing_handled_off<Opts>()>(ctx, it, end);
        }
      } else {
        handle_key(raw_key);
      }
      if (ctx.error != error_code::none) {
        return;
      }
      if (skip_ws<Opts>(ctx, it, end)) {
        return;
      }
      if (it == end) {
        if constexpr (!check_closing_handled(Opts)) {
          ctx.error = error_code::unexpected_end;
        }
        return;
      }
      if (*it == '}') {
        if constexpr (!check_closing_handled(Opts)) {
          ++it;
          --ctx.depth;
        }
        return;
      }
      if (*it != ',') {
        ctx.error = error_code::syntax_error;
        return;
      }
      ++it;
      if (skip_ws<Opts>(ctx, it, end)) {
        return;
      }
      if (it == end) {
        ctx.error = error_code::unexpected_end;
        return;
      }
    }
  };
};

/**
 * @brief frozen_map を JSON オブジェクトへ直接書き出す（ヒープ確保・値コピーなし）
 */
template <typename T, frozenchars::FrozenString... Keys>
struct to<JSON, frozenchars::frozen_map<T, Keys...>> {
  template <auto Opts>
  static auto op(frozenchars::frozen_map<T, Keys...> const& value, is_context auto&& ctx, auto&& b, auto& ix) -> void {
    if constexpr (!check_opening_handled(Opts)) {
      if (!ensure_space(ctx, b, ix + 1)) [[unlikely]] {
        return;
      }
      dump('{', b, ix);
    }
    if constexpr (Opts.prettify && !check_opening_handled(Opts)) {
      ctx.depth += check_indentation_width(Opts);
    }
    auto first = true;
    for (auto const& [key, mapped] : value) {
      // glz::opts::skip_null_members（既定 true）に従い null 値のキーを省略する
      if (skip_member<Opts>(mapped))
        continue;
      if (first) {
        if constexpr (Opts.prettify && !check_opening_handled(Opts)) {
          if (!ensure_space(ctx, b, ix + 1 + ctx.depth)) [[unlikely]] {
            return;
          }
          dump('\n', b, ix);
          dumpn(check_indentation_char(Opts), ctx.depth, b, ix);
        }
      } else {
        if constexpr (Opts.prettify) {
          if (!ensure_space(ctx, b, ix + 2 + ctx.depth)) [[unlikely]] {
            return;
          }
          dump(",\n", b, ix);
          dumpn(check_indentation_char(Opts), ctx.depth, b, ix);
        } else {
          if (!ensure_space(ctx, b, ix + 1)) [[unlikely]] {
            return;
          }
          dump(',', b, ix);
        }
      }
      first = false;
      serialize<JSON>::op<opening_and_closing_handled_off<Opts>()>(key, ctx, b, ix);
      // キー書き込みがバッファ不足などで失敗したら、以降の区切り文字を書かない
      if (bool(ctx.error)) [[unlikely]] {
        return;
      }
      if constexpr (Opts.prettify) {
        if (!ensure_space(ctx, b, ix + 2)) [[unlikely]] {
          return;
        }
        dump(": ", b, ix);
      } else {
        if (!ensure_space(ctx, b, ix + 1)) [[unlikely]] {
          return;
        }
        dump(':', b, ix);
      }
      serialize<JSON>::op<opening_and_closing_handled_off<Opts>()>(mapped, ctx, b, ix);
      if (bool(ctx.error)) [[unlikely]] {
        return;
      }
    }
    if constexpr (Opts.prettify && !check_closing_handled(Opts)) {
      ctx.depth -= check_indentation_width(Opts);
      if (!first) {
        if (!ensure_space(ctx, b, ix + 1 + ctx.depth)) [[unlikely]] {
          return;
        }
        dump('\n', b, ix);
        dumpn(check_indentation_char(Opts), ctx.depth, b, ix);
      }
    }
    if constexpr (!check_closing_handled(Opts)) {
      if (!ensure_space(ctx, b, ix + 1)) [[unlikely]] {
        return;
      }
      dump('}', b, ix);
    }
  }
};

} // namespace glz

#endif
