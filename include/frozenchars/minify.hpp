/// @file minify.hpp
/// @brief HTML/XML/JSON/YAML/SQL/Cypher のコンパイル時・実行時ミニファイ関数

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

#include "detail/char_utils.hpp"
#include "string_ops.hpp"

namespace frozenchars {

// ─── HTML/XML minify オプション ──────────────────────────────────────────────

/**
 * @brief HTML/XML minify オプション（ビットフィールド）
 */
enum class minify_markup_opt : uint8_t {
  none            = 0,
  remove_quotes   = 1 << 0, ///< 属性値のクォートを除去する
  remove_end_tags = 1 << 1, ///< 省略可能な終了タグを除去する
  preserve_script = 1 << 2, ///< script 内の内容を加工せずそのまま保持
};

// 変更履歴（日本語）:
//  - script[type=...] が Python 系（py, mpy, text/python, text/py, application/python, text/x-python）
//    と判定された場合、script 内の内容を自動的に非加工（preserve）扱いにする機能を追加しました。
//  - この機能はデフォルトで有効であり、従来のオプション preserve_script とは別に
//    script の type 属性を解析して自動判定します。

// ─── SQL minify オプション ──────────────────────────────────────────────────

/**
 * @brief SQL minify オプション（ビットフィールド）
 */
enum class minify_sql_opt : uint8_t {
  none           = 0,
  shorten_types  = 1 << 0, ///< 型キーワードを短縮する (INTEGER→INT 等)
  remove_as      = 1 << 1, ///< AS キーワードを除去する
  simplify_join  = 1 << 2, ///< INNER JOIN → JOIN に簡略化する
};

// ─── Lua/Luau minify オプション ─────────────────────────────────────────────

/**
 * @brief Lua/Luau minify オプション（ビットフィールド）
 */
enum class minify_lua_opt : uint8_t {
  none = 0,
  keep_directives = 1 << 0, ///< Luau 型ディレクティブ (--!strict 等) を保持する
};

// minify オプション共通のビット演算（3 enum で重複していた 9 関数を 3 テンプレートに集約）
template <typename T>
  requires std::is_same_v<T, minify_markup_opt> || std::is_same_v<T, minify_sql_opt> || std::is_same_v<T, minify_lua_opt>
inline constexpr auto operator|(T a, T b) noexcept {
  return static_cast<T>(std::to_underlying(a) | std::to_underlying(b));
}

template <typename T>
  requires std::is_same_v<T, minify_markup_opt> || std::is_same_v<T, minify_sql_opt> || std::is_same_v<T, minify_lua_opt>
inline constexpr auto operator&(T a, T b) noexcept {
  return static_cast<T>(std::to_underlying(a) & std::to_underlying(b));
}

template <typename T>
  requires std::is_same_v<T, minify_markup_opt> || std::is_same_v<T, minify_sql_opt> || std::is_same_v<T, minify_lua_opt>
inline constexpr auto has_flag(T value, T flag) noexcept -> bool {
  return (std::to_underlying(value) & std::to_underlying(flag)) != 0;
}

// ─── 内部補助関数 ───────────────────────────────────────────────────────────

namespace detail {

/**
 * @brief HTML/XML 向けの空白文字判定を行う
 */
auto constexpr is_markup_space(char c) noexcept {
  return is_any_whitespace(c);
}

/**
 * @brief 文字列 a を小文字化して参照文字列 b（小文字前提）と一致するか判定する
 */
auto constexpr ci_equal(char const* a, size_t a_len, std::string_view b) noexcept -> bool {
  if (a_len != b.size()) {
    return false;
  }
  for (size_t j = 0; j < a_len; ++j) {
    auto ca = a[j];
    if (ca >= 'A' && ca <= 'Z') {
      ca = static_cast<char>(ca + 32);
    }
    if (ca != b[j]) {
      return false;
    }
  }
  return true;
}

/**
 * @brief 文字列がテーブル内のいずれかと一致するか判定する（大文字小文字不区別）
 */
template <size_t M>
auto constexpr table_contains_ci(char const* value, size_t len, std::string_view const (&table)[M]) noexcept -> bool {
  // テーブルは長さ昇順に並べておき、長さで二分探索する
  auto lo = 0uz;
  auto hi = M;
  while (lo < hi) {
    auto const mid = lo + (hi - lo) / 2;
    if (table[mid].size() < len) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  for (; lo < M && table[lo].size() == len; ++lo) {
    if (ci_equal(value, len, table[lo])) {
      return true;
    }
  }
  return false;
}

/**
 * @brief SQL で前後空白の削除対象にできる記号か判定する
 */
auto constexpr is_sql_punct(char c) noexcept {
  return c == ',' || c == ';' || c == '(' || c == '=' || c == '+' || c == '-' || c == '/' || c == '<' || c == '>' || c == ':' || c == '|' || c == '@' || c == '#';
}

inline constexpr std::string_view BOOLEAN_ATTRIBUTE_NAMES[] = {
    "loop",     "open",     "async",    "defer",    "ismap",    "muted",    "hidden",   "nowrap",    "scoped",    "checked",    "autoplay",
    "controls", "disabled", "readonly", "required", "reversed", "seamless", "selected", "autofocus", "itemscope", "novalidate", "formnovalidate",
};

/**
 * @brief HTML 属性の冗長削除ルールを表す
 */
struct redundant_attribute_rule {
  std::string_view tag;
  std::string_view attr;
  std::string_view value;
};

// type="module" は ES Module の指定なので除去しない
inline constexpr redundant_attribute_rule REDUNDANT_ATTRIBUTE_RULES[] = {
    {"script", "type", "text/javascript"}, {"script", "type", "application/javascript"}, {"style", "type", "text/css"}, {"input", "type", "text"}, {"form", "method", "get"},
    {"button", "type", "submit"},
};

inline constexpr std::string_view OPTIONAL_END_TAG_NAMES[] = {
    "p", "dd", "dt", "li", "td", "th", "tr", "tbody", "tfoot", "thead", "option", "colgroup", "optgroup",
};

inline constexpr std::string_view VOID_ELEMENT_NAMES[] = {
    "br", "hr", "col", "img", "wbr", "area", "base", "link", "meta", "embed", "input", "param", "track", "source",
};

inline constexpr std::string_view INLINE_TAG_NAMES[] = {
    "a",   "b",   "i",    "q",    "s",    "u",    "em",   "bdi",  "bdo",  "del",  "dfn",   "img",   "ins",   "kbd",    "sub",
    "sup", "var", "abbr", "cite", "code", "data", "mark", "samp", "span", "time", "input", "label", "small", "button", "strong",
};

// CSS 文字種フラグ（1: エスケープ, 2: 文字列引用符）
inline constexpr std::array<uint8_t, 256> CSS_CHAR_FLAGS = [] {
  std::array<uint8_t, 256> flags{};
  flags[static_cast<unsigned char>('\\')] = 1;
  flags[static_cast<unsigned char>('"')] = 2;
  flags[static_cast<unsigned char>('\'')] = 2;
  return flags;
}();

/**
 * @brief boolean属性名か判定する
 */
auto constexpr is_boolean_attribute(char const* name, size_t len) noexcept {
  return table_contains_ci(name, len, BOOLEAN_ATTRIBUTE_NAMES);
}

/**
 * @brief 冗長な属性か判定する（デフォルト値と一致する場合）
 */
auto constexpr is_redundant_attribute(char const* tag, size_t tag_len, char const* attr_name, size_t attr_len, char const* attr_val, size_t val_len) noexcept {
  for (auto const& rule : REDUNDANT_ATTRIBUTE_RULES) {
    if (ci_equal(tag, tag_len, rule.tag) && ci_equal(attr_name, attr_len, rule.attr) && ci_equal(attr_val, val_len, rule.value)) {
      return true;
    }
  }
  return false;
}

/**
 * @brief 省略可能な終了タグか判定する
 */
auto constexpr is_optional_end_tag(char const* tag, size_t tag_len) noexcept {
  return table_contains_ci(tag, tag_len, OPTIONAL_END_TAG_NAMES);
}

/**
 * @brief 属性値がクォート不要か判定する
 */
auto constexpr can_remove_attribute_quotes(char const* val, size_t len) noexcept {
  if (len == 0) {
    return false;
  }
  for (size_t j = 0; j < len; ++j) {
    auto const ch = val[j];
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\f' || ch == '\r' || ch == '"' || ch == '\'' || ch == '`' || ch == '=' || ch == '<' || ch == '>') {
      return false;
    }
  }
  return true;
}

/**
 * @brief void 要素タグか判定する（閉じタグが不要な HTML5 void 要素）
 */
auto constexpr is_void_element(char const* tag, size_t tag_len) noexcept {
  return table_contains_ci(tag, tag_len, VOID_ELEMENT_NAMES);
}

/**
 * @brief 2 つのタグ名を大文字小文字を無視して比較する
 *
 * @param tag 比較するタグ名
 * @param tag_len タグ名の長さ
 * @param ref 比較対象のタグ名
 * @param ref_len 比較対象の長さ
 * @return bool 一致すれば true
 */
auto constexpr tag_equal_ci(char const* tag, size_t tag_len, char const* ref, size_t ref_len) noexcept -> bool;

/**
 * @brief HTML のインライン(フレージング)要素か判定する
 *
 * インライン要素に隣接する空白は単語区切りとして意味を持つため 1 個に畳んで残す。
 * それ以外(ブロック要素・未知のタグ・XML)に隣接する空白は削除する。
 *
 * @param tag タグ名
 * @param tag_len タグ名の長さ
 * @return bool インライン要素なら true
 */
auto constexpr is_inline_tag(char const* tag, size_t tag_len) noexcept -> bool {
  return table_contains_ci(tag, tag_len, INLINE_TAG_NAMES);
}

/**
 * @brief 位置 pos 以降を見て </p> を省略できるか判定する
 *
 * HTML 仕様: 直後(空白を除く)が親要素の終了タグ、入力終端、または特定のブロック要素の
 * 開始タグである場合に限り省略できる。インライン要素やテキストが続く場合は省略すると
 * それらが p の中に取り込まれて DOM が変わるため省略しない。
 */
auto constexpr can_omit_p_end_tag(char const* buf, size_t len, size_t pos) noexcept -> bool {
  // 空白とコメントは読み飛ばす
  while (true) {
    while (pos < len && is_markup_space(buf[pos])) ++pos;
    if (pos + 3 < len && buf[pos] == '<' && buf[pos + 1] == '!' && buf[pos + 2] == '-' && buf[pos + 3] == '-') {
      pos += 4;
      while (pos + 2 < len && !(buf[pos] == '-' && buf[pos + 1] == '-' && buf[pos + 2] == '>')) ++pos;
      pos = pos + 2 < len ? pos + 3 : len;
      continue;
    }
    break;
  }
  if (pos >= len) return true;
  if (buf[pos] != '<') return false;
  if (pos + 1 < len && buf[pos + 1] == '/') {
    auto end_start = pos + 2;
    auto end_end = end_start;
    while (end_end < len && buf[end_end] != '>' && buf[end_end] != '/' && !is_markup_space(buf[end_end]))
      ++end_end;
    auto const end_name = buf + end_start;
    auto const end_len = end_end - end_start;
    if (end_len == 0)
      return false;
    constexpr std::string_view disallowed[] = {"a", "audio", "del", "ins", "map", "noscript", "video"};
    for (auto const d : disallowed) {
      if (tag_equal_ci(end_name, end_len, d.data(), d.size()))
        return false;
    }
    for (auto k = 0uz; k < end_len; ++k) {
      if (end_name[k] == '-')
        return false;
    }
    return true;
  }
  auto name_end = pos + 1;
  while (name_end < len && buf[name_end] != '>' && buf[name_end] != '/' && !is_markup_space(buf[name_end])) ++name_end;
  auto const name     = buf + pos + 1;
  auto const name_len = name_end - (pos + 1);
  constexpr std::string_view blocks[] = {
    "address", "article", "aside", "blockquote", "details", "div", "dl", "fieldset", "figcaption", "figure",
    "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6", "header", "hgroup", "hr", "main", "menu", "nav",
    "ol", "p", "pre", "section", "table", "ul",
  };
  for (auto const b : blocks) {
    if (tag_equal_ci(name, name_len, b.data(), b.size())) return true;
  }
  return false;
}

/**
 * @brief タグ名が一致するか判定する（大文字小文字不区別）
 */
auto constexpr tag_equal_ci(char const* tag, size_t tag_len, char const* ref, size_t ref_len) noexcept -> bool {
  if (tag_len != ref_len) {
    return false;
  }
  for (size_t j = 0; j < tag_len; ++j) {
    auto a = tag[j];
    auto b = ref[j];
    if (a >= 'A' && a <= 'Z') {
      a = static_cast<char>(a + 32);
    }
    if (b >= 'A' && b <= 'Z') {
      b = static_cast<char>(b + 32);
    }
    if (a != b) {
      return false;
    }
  }
  return true;
}

/**
 * @brief HTML/XML 本文を最小限の空白へ圧縮する内部実装
 *
 * 文字列リテラル内の文字は保持し、タグ周辺の不要空白と
 * コメント（`<!-- ... -->`）を除去します。
 * さらに、冗長な属性の削除、布爾属性の圧縮、省略可能な終了タグの除去、
 * 属性値のクォート除去を行います。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 入力文字列
 * @param options minify オプション（ビットフィールド）
 * @return auto 圧縮後の文字列
 */
/// @brief スキップすべき HTML/XML コメント <!-- ... --> を検出し、開始位置を進める
/// @return true ならコメントをスキップ済み（呼び出し側は continue すること）
constexpr auto skip_markup_comment(char const* buf, size_t len, size_t& i) noexcept -> bool {
  if (i + 3 < len && buf[i] == '<' && buf[i + 1] == '!' && buf[i + 2] == '-' && buf[i + 3] == '-') {
    i += 4;
    while (i + 2 < len && !(buf[i] == '-' && buf[i + 1] == '-' && buf[i + 2] == '>')) {
      ++i;
    }
    i = i + 2 < len ? i + 3 : len;
    return true;
  }
  return false;
}

/// @brief 入力を出力バッファの空き容量までコピーし、書き込んだ分だけ offset を進める
constexpr void emit_range(char const* src, size_t len, char* out, size_t& offset, size_t output_capacity) noexcept {
  auto const room = offset < output_capacity ? output_capacity - offset : 0;
  auto const n = len < room ? len : room;
  for (auto k = 0uz; k < n; ++k) {
    out[offset + k] = src[k];
  }
  offset += n;
}

/// @brief 閉じタグ </tag> を処理する
/// @return true なら出力バッファへ書き込み済み（呼び出し側は continue すること）
constexpr auto emit_close_tag(char const* buf, size_t len, size_t& i, char* out, size_t& offset, size_t output_capacity, minify_markup_opt options, bool is_xml = false) noexcept -> bool {
  if (i + 1 >= len || buf[i + 1] != '/') {
    return false;
  }
  auto tag_start = i + 2;
  auto tag_end   = tag_start;
  while (tag_end < len && buf[tag_end] != '>' && buf[tag_end] != '/' && !is_markup_space(buf[tag_end])) {
    ++tag_end;
  }
  // タグ全体の終端 '>'（を含む）までスキャン
  auto scan = tag_end;
  while (scan < len && buf[scan] != '>') {
    ++scan;
  }
  if (scan < len) {
    ++scan;
  }
  auto const tag_len = tag_end - tag_start;
  // void 要素の閉じタグは HTML5 仕様上不正なので常に除去（XML では通常の終了タグとして扱う）
  if (!is_xml && is_void_element(buf + tag_start, tag_len)) {
    i = scan;
    return true;
  }
  // 省略可能な終了タグはオプション指定時に除去 (</p> は後続がブロック要素/親の終了のときのみ)
  if (!is_xml && has_flag(options, minify_markup_opt::remove_end_tags) && is_optional_end_tag(buf + tag_start, tag_len)) {
    auto const is_p = tag_len == 1 && (buf[tag_start] | 0x20) == 'p';
    auto next_pos = scan;
    while (true) {
      while (next_pos < len && is_markup_space(buf[next_pos]))
        ++next_pos;
      if (skip_markup_comment(buf, len, next_pos))
        continue;
      break;
    }
    auto const followed_by_tag_or_eof = next_pos >= len || buf[next_pos] == '<';
    if (is_p ? can_omit_p_end_tag(buf, len, scan) : followed_by_tag_or_eof) {
      i = scan;
      return true;
    }
  }
  // 省略不可の閉じタグはそのまま出力
  emit_range(buf + i, scan - i, out, offset, output_capacity);
  i = scan;
  return true;
}

/// @brief 属性値を出力バッファへ書き込む（冗長/空/布爾/クォート除去を適用）
/// @return 次に処理すべき入力位置（値の終端）
constexpr auto emit_attribute(char const* buf, size_t len, size_t attr_start, size_t attr_len, size_t eq_pos, size_t val_start, char val_quote, size_t val_end, char* out, size_t& offset,
                              size_t output_capacity, char const* tag_name, size_t tag_len, minify_markup_opt options, bool is_xml, bool& value_unquoted) noexcept -> size_t {
  // '=' が無ければ布爾属性（= なし）としてそのまま出力
  if (!(eq_pos < len && buf[eq_pos] == '=')) {
    emit_range(buf + attr_start, val_start - attr_start, out, offset, output_capacity);
    value_unquoted = false;
    return val_start;
  }
  // 引用符を除いた値本体の範囲を計算
  auto const val_content_start = val_quote != '\0' ? val_start + 1 : val_start;
  auto const val_content_end   = val_quote != '\0' ? val_end - 1 : val_end;
  auto const val_content_len   = val_content_end - val_content_start;

  // XML では属性値・クォート・空値をそのまま保持する
  if (!is_xml) {
    // 冗長属性（デフォルト値と一致）は丸ごと除去
    if (is_redundant_attribute(tag_name, tag_len, buf + attr_start, attr_len, buf + val_content_start, val_content_len)) {
      return val_end;
    }
    // 空値: <div class=""> → <div class>
    if (val_content_len == 0 && val_quote != '\0') {
      emit_range(buf + attr_start, attr_len, out, offset, output_capacity);
      value_unquoted = false;
      return val_end;
    }
    // 布爾属性: value が属性名と同一なら value を省略
    if (val_content_len == attr_len) {
      auto is_same = true;
      for (size_t k = 0; k < attr_len; ++k) {
        if (buf[attr_start + k] != buf[val_content_start + k]) {
          is_same = false;
          break;
        }
      }
      if (is_same && is_boolean_attribute(buf + attr_start, attr_len)) {
        emit_range(buf + attr_start, attr_len, out, offset, output_capacity);
        value_unquoted = false;
        return val_end;
      }
    }
  }
  // 通常属性: 安全ならクォートなしで出力（XML では常に保持）
  auto can_unquote = !is_xml && has_flag(options, minify_markup_opt::remove_quotes) && val_quote != '\0' && can_remove_attribute_quotes(buf + val_content_start, val_content_len);
  if (can_unquote) {
    // 非クォート属性値の直後に自己閉じ '/' が来ると値に '/' が取り込まれるためクォートを保持する
    auto next = val_end;
    while (next < len && is_markup_space(buf[next])) {
      ++next;
    }
    if (next < len && buf[next] == '/') {
      can_unquote = false;
    }
  }
  auto const value_from = can_unquote ? val_content_start : val_start;
  auto const value_to = can_unquote ? val_content_end : val_end;
  emit_range(buf + attr_start, attr_len, out, offset, output_capacity);
  if (offset < output_capacity) {
    out[offset++] = '=';
  }
  emit_range(buf + value_from, value_to - value_from, out, offset, output_capacity);
  value_unquoted = val_quote == '\0' || can_unquote;
  return val_end;
}

/// @brief 開きタグ <tag ...> を処理し、属性の最適化を施して出力する
/// @param script_mode_out script の内容モード（0=JS, 1=JSON, 2=preserve）の出力先（省略可）
/// @param self_closing_out 自己閉じタグなら true を返す出力ポインタ（省略可）
/// @return 次に処理すべき入力位置（タグの終端 '>' の直後）
constexpr auto emit_open_tag(char const* buf, size_t len, size_t i, char* out, size_t& offset, size_t output_capacity, minify_markup_opt options, unsigned* script_mode_out = nullptr,
                             bool* self_closing_out = nullptr, bool is_xml = false, unsigned* xml_space_mode_out = nullptr) noexcept -> size_t {
  auto tag_start = i + 1;
  auto tag_end   = tag_start;
  while (tag_end < len && buf[tag_end] != '>' && !is_markup_space(buf[tag_end])) {
    ++tag_end;
  }
  auto const tag_len = tag_end - tag_start;

  // '<' とタグ名を出力
  if (offset < output_capacity) {
    out[offset++] = '<';
  }
  emit_range(buf + tag_start, tag_len, out, offset, output_capacity);

  // タグ種別判定（小文字化を避けつつケース非依存で比較）
  auto const is_script_tag = (tag_len == 6
      && ((buf[tag_start] | 0x20) == 's') && ((buf[tag_start + 1] | 0x20) == 'c') && ((buf[tag_start + 2] | 0x20) == 'r')
      && ((buf[tag_start + 3] | 0x20) == 'i') && ((buf[tag_start + 4] | 0x20) == 'p') && ((buf[tag_start + 5] | 0x20) == 't'));
  // script の type 属性に基づくモード: 0 = JS (デフォルト/no type), 1 = importmap(JSON), 2 = preserve (その他)
  auto mode = 0u;
  // xml:space 属性: 0 = 未指定、1 = preserve、2 = default
  auto xml_space_mode = 0u;

  // 属性を順次解析・出力する
  auto pos = tag_end;
  auto last_value_unquoted = false;
  auto self_closing = tag_len > 0 && buf[tag_end - 1] == '/';
  while (pos < len && buf[pos] != '>') {
    // 空白は次に有効な属性名（アルファベット/_/:）がある場合のみ単一空白に集約
    if (is_markup_space(buf[pos])) {
      auto peek = pos;
      while (peek < len && is_markup_space(buf[peek])) {
        ++peek;
      }
      if (peek < len && buf[peek] != '>' && buf[peek] != '/') {
        if (offset > 0 && out[offset - 1] != ' ' && offset < output_capacity) {
          out[offset++] = ' ';
        }
      }
      pos = peek;
      continue;
    }
    // 自己閉じ '/' は直前の空白を落として出力（空白を足して出力を膨張させない）
    if (buf[pos] == '/') {
      if (last_value_unquoted) {
        if (offset > 0 && out[offset - 1] != ' ' && offset < output_capacity) {
          out[offset++] = ' ';
        }
      } else if (offset > 0 && out[offset - 1] == ' ') {
        --offset;
      }
      if (offset < output_capacity) {
        out[offset++] = '/';
      }
      ++pos;
      last_value_unquoted = false;
      self_closing = true;
      continue;
    }
    // 属性名の開始: 名前・'='・値を解析して emit_attribute へ委譲
    auto const is_attr_start = (buf[pos] >= 'a' && buf[pos] <= 'z') || (buf[pos] >= 'A' && buf[pos] <= 'Z') || buf[pos] == '_' || buf[pos] == ':';
    if (!is_attr_start) {
      if (offset < output_capacity) {
        out[offset++] = buf[pos];
      }
      ++pos;
      last_value_unquoted = false;
      self_closing = false;
      continue;
    }
    self_closing = false;
    auto attr_start = pos;
    while (pos < len && buf[pos] != '=' && buf[pos] != '>' && buf[pos] != '/' && !is_markup_space(buf[pos])) {
      ++pos;
    }
    auto eq_pos = pos;
    while (eq_pos < len && is_markup_space(buf[eq_pos])) {
      ++eq_pos;
    }
    auto const has_eq = eq_pos < len && buf[eq_pos] == '=';
    auto val_start    = has_eq ? eq_pos + 1 : pos;
    while (val_start < len && is_markup_space(buf[val_start])) {
      ++val_start;
    }
    auto val_quote = '\0';
    auto val_end   = val_start;
    if (val_start < len && (buf[val_start] == '"' || buf[val_start] == '\'')) {
      val_quote = buf[val_start];
      ++val_end;
      while (val_end < len && buf[val_end] != val_quote) {
        ++val_end;
      }
      if (val_end < len) {
        ++val_end;
      } else {
        // 閉じ引用符が無い場合は引用符なしとして末尾までそのまま扱う
        val_quote = '\0';
      }
    } else {
      while (val_end < len && !is_markup_space(buf[val_end]) && buf[val_end] != '>') {
        ++val_end;
      }
    }
    auto const attr_len = pos - attr_start;
    if (is_xml && has_eq && attr_len == 9 && std::string_view{buf + attr_start, 9} == "xml:space") {
      auto const val_content_start = val_quote != '\0' ? val_start + 1 : val_start;
      auto const val_content_len = val_quote != '\0' ? (val_end - val_start - 2) : (val_end - val_start);
      if (val_content_len == 8 && std::string_view{buf + val_content_start, 8} == "preserve") {
        xml_space_mode = 1;
      } else if (val_content_len == 7 && std::string_view{buf + val_content_start, 7} == "default") {
        xml_space_mode = 2;
      }
    }

    // script タグかつ type 属性で PyScript 系が指定されているか判定
    if (is_script_tag && attr_len == 4
        && ((buf[attr_start] | 0x20) == 't') && ((buf[attr_start + 1] | 0x20) == 'y') && ((buf[attr_start + 2] | 0x20) == 'p') && ((buf[attr_start + 3] | 0x20) == 'e')) {
      auto val_content_start = val_quote != '\0' ? val_start + 1 : val_start;
      auto val_content_len = val_quote != '\0' ? (val_end - val_start - 2) : (val_end - val_start);
      // 簡易大文字小文字非依存比較
      auto equals_ci = [&](size_t off, size_t l, char const* s, size_t sl) noexcept -> bool {
        if (l != sl) return false;
        for (size_t z = 0; z < l; ++z) {
          if ((buf[off + z] | 0x20) != (s[z] | 0x20)) return false;
        }
        return true;
      };
      // type 属性の判定: JavaScript 関連は mode=0、importmap は mode=1、その他は mode=2 (preserve)
      if (val_content_len >= 1) {
        if (equals_ci(val_content_start, val_content_len, "py", 2)
            || equals_ci(val_content_start, val_content_len, "mpy", 3)
            || equals_ci(val_content_start, val_content_len, "text/python", 11)
            || equals_ci(val_content_start, val_content_len, "text/py", 7)
            || equals_ci(val_content_start, val_content_len, "application/python", 18)
            || equals_ci(val_content_start, val_content_len, "text/x-python", 13)) {
          mode = 2u; // preserve for python types
        } else if (equals_ci(val_content_start, val_content_len, "importmap", 9)) {
          mode = 1u; // importmap -> JSON minify
        } else if (equals_ci(val_content_start, val_content_len, "module", 6)
                   || equals_ci(val_content_start, val_content_len, "text/javascript", 15)
                   || equals_ci(val_content_start, val_content_len, "application/javascript", 22)
                   || equals_ci(val_content_start, val_content_len, "text/ecmascript", 15)
                   || equals_ci(val_content_start, val_content_len, "application/ecmascript", 22)
                   || equals_ci(val_content_start, val_content_len, "application/x-javascript", 24)) {
          mode = 0u; // JS
        } else {
          mode = 2u; // unknown -> preserve
        }
      }
    }

    pos = emit_attribute(buf, len, attr_start, attr_len, eq_pos, val_start, val_quote, val_end, out, offset, output_capacity, buf + tag_start, tag_len, options, is_xml, last_value_unquoted);
  }

  // 不要な末尾空白を削って '>' を出力
  while (offset > 0 && out[offset - 1] == ' ') {
    --offset;
  }
  if (self_closing_out)
    *self_closing_out = self_closing;
  if (pos < len && buf[pos] == '>') {
    if (offset < output_capacity) {
      out[offset++] = '>';
    }
    ++pos;
  }

  if (script_mode_out)
    *script_mode_out = mode;
  if (xml_space_mode_out)
    *xml_space_mode_out = xml_space_mode;
  return pos;
}

/// @brief 遅延空白を出力するか判定し、必要なら 1 文字出力する
constexpr void flush_pending_space(char prev, char* out, size_t& offset, size_t output_capacity, bool& pending_space, bool after_tag, bool after_inline_tag = false) noexcept {
  auto const prev_ok = prev != '\0' && prev != '<' && !(after_tag && !after_inline_tag);
  if (prev_ok && offset < output_capacity) {
    out[offset++] = ' ';
  }
  pending_space = false;
}

/// @brief 位置 i 以降で最初に現れる終了タグ </name>（大文字小文字非依存）の '<' 位置を返す
///
/// 見つからなければ len を返す。HTML 仕様どおり、JS 文字列内であっても </script> は要素を終了させる。
constexpr auto find_close_tag(char const* buf, size_t len, size_t i, std::string_view name) noexcept -> size_t {
  for (; i + 1 < len; ++i) {
    if (buf[i] != '<' || buf[i + 1] != '/') continue;
    auto name_end = i + 2;
    while (name_end < len && buf[name_end] != '>' && buf[name_end] != '/' && !is_markup_space(buf[name_end]))
      ++name_end;
    if (tag_equal_ci(buf + i + 2, name_end - (i + 2), name.data(), name.size())) return i;
  }
  return len;
}

/// @brief XML タグの xml:space 属性値（0=未指定, 1=preserve, 2=default）を調べる
constexpr auto xml_space_attr_mode(char const* buf, size_t len, size_t pos) noexcept -> unsigned {
  while (pos < len && buf[pos] != '>' && !is_markup_space(buf[pos]))
    ++pos;
  while (pos < len && buf[pos] != '>') {
    while (pos < len && is_markup_space(buf[pos]))
      ++pos;
    if (pos >= len || buf[pos] == '>' || buf[pos] == '/')
      break;
    auto name_start = pos;
    while (pos < len && buf[pos] != '=' && buf[pos] != '>' && buf[pos] != '/' && !is_markup_space(buf[pos]))
      ++pos;
    auto name_end = pos;
    while (pos < len && is_markup_space(buf[pos]))
      ++pos;
    if (pos >= len || buf[pos] != '=')
      continue;
    ++pos;
    while (pos < len && is_markup_space(buf[pos]))
      ++pos;
    if (pos >= len)
      break;
    char quote = '\0';
    if (buf[pos] == '"' || buf[pos] == '\'')
      quote = buf[pos++];
    auto val_start = pos;
    while (pos < len && (quote != '\0' ? buf[pos] != quote : (buf[pos] != '>' && !is_markup_space(buf[pos]))))
      ++pos;
    auto val_end = pos;
    if (quote != '\0' && pos < len)
      ++pos;
    if (name_end - name_start == 9 && std::string_view{buf + name_start, 9} == "xml:space") {
      auto const val_len = val_end - val_start;
      if (val_len == 8 && std::string_view{buf + val_start, 8} == "preserve")
        return 1;
      if (val_len == 7 && std::string_view{buf + val_start, 7} == "default")
        return 2;
    }
  }
  return 0;
}

/// @brief XML で同名タグの入れ子を数えながら対応する終了タグの位置を返す
constexpr auto find_matching_close_tag_xml(char const* buf, size_t len, size_t pos, std::string_view name) noexcept -> size_t {
  auto depth = 1uz;
  while (pos < len) {
    if (buf[pos] != '<') {
      ++pos;
      continue;
    }
    if (pos + 3 < len && buf[pos + 1] == '!' && buf[pos + 2] == '-' && buf[pos + 3] == '-') {
      pos += 4;
      while (pos + 2 < len && !(buf[pos] == '-' && buf[pos + 1] == '-' && buf[pos + 2] == '>'))
        ++pos;
      pos = pos + 2 < len ? pos + 3 : len;
      continue;
    }
    if (pos + 8 < len && std::string_view{buf + pos, 9} == "<![CDATA[") {
      pos += 9;
      while (pos + 2 < len && !(buf[pos] == ']' && buf[pos + 1] == ']' && buf[pos + 2] == '>'))
        ++pos;
      pos = pos + 2 < len ? pos + 3 : len;
      continue;
    }
    if (pos + 1 < len && buf[pos + 1] == '?') {
      pos += 2;
      while (pos + 1 < len && !(buf[pos] == '?' && buf[pos + 1] == '>'))
        ++pos;
      pos = pos + 1 < len ? pos + 2 : len;
      continue;
    }
    if (pos + 1 < len && buf[pos + 1] == '!') {
      ++pos;
      char quote = '\0';
      while (pos < len) {
        auto const ch = buf[pos++];
        if (quote != '\0') {
          if (ch == quote)
            quote = '\0';
        } else if (ch == '"' || ch == '\'') {
          quote = ch;
        } else if (ch == '>') {
          break;
        }
      }
      continue;
    }
    auto const closing = pos + 1 < len && buf[pos + 1] == '/';
    auto name_start = pos + (closing ? 2 : 1);
    auto name_end = name_start;
    while (name_end < len && buf[name_end] != '>' && buf[name_end] != '/' && !is_markup_space(buf[name_end]))
      ++name_end;
    auto const name_view = std::string_view{buf + name_start, name_end - name_start};
    auto scan = name_end;
    char quote = '\0';
    while (scan < len) {
      auto const ch = buf[scan++];
      if (quote != '\0') {
        if (ch == quote)
          quote = '\0';
      } else if (ch == '"' || ch == '\'') {
        quote = ch;
      } else if (ch == '>') {
        break;
      }
    }
    auto slash = scan >= 2 ? scan - 2 : 0uz;
    while (slash > name_end && is_markup_space(buf[slash]))
      --slash;
    auto const self_closing = scan > 0 && scan <= len && buf[scan - 1] == '>' && slash >= name_end && buf[slash] == '/';
    if (closing && name_view == name) {
      --depth;
      if (depth == 0)
        return pos;
    } else if (!closing && name_view == name && !self_closing) {
      ++depth;
    }
    pos = scan;
  }
  return len;
}

/// @brief JSON を最小化する内部実装（バッファベース）
///
/// 文字列リテラル内は保持し、リテラル外の空白と行コメント `//`・ブロックコメントを除去する。
///
/// @param input 入力（終端文字は不要）
/// @param len 入力長
/// @param output 出力バッファ
/// @param output_capacity 出力バッファの容量
/// @return 圧縮後の長さ（終端文字は書き込まない）
constexpr auto minify_json(char const* input, size_t len, char* output, size_t output_capacity) noexcept -> size_t {
  auto offset    = 0uz;
  auto in_string = false;
  auto escaped   = false;
  auto const put = [&](char ch) noexcept { if (offset < output_capacity) output[offset++] = ch; };

  for (auto i = 0uz; i < len;) {
    auto const c = input[i];
    // 文字列リテラル内部: エスケープ状態を管理しながらそのままコピーする
    if (in_string) {
      put(c);
      if (escaped) {
        escaped = false;
      } else if (c == '\\') {
        escaped = true;
      } else if (c == '"') {
        in_string = false;
      }
      ++i;
      continue;
    }
    if (c == '"') {
      in_string = true;
      put(c);
      ++i;
      continue;
    }
    // 行コメント // とブロックコメント /* */ を除去する
    if (c == '/' && i + 1 < len && input[i + 1] == '/') {
      i += 2;
      while (i < len && input[i] != '\n') ++i;
      continue;
    }
    if (c == '/' && i + 1 < len && input[i + 1] == '*') {
      i += 2;
      while (i + 1 < len && !(input[i] == '*' && input[i + 1] == '/')) ++i;
      i = i + 1 < len ? i + 2 : len;
      continue;
    }
    // 文字列外の空白は捨て、それ以外のトークンはそのまま出力する
    if (!is_any_whitespace(c)) put(c);
    ++i;
  }
  return offset;
}

/// @brief JS で隣接する 2 文字の間に空白が必要か判定する
///
/// 識別子/数値同士の結合、`+ +` `- -` `/ /` が別トークンへ融合するのを防ぐ場合と、
/// 数値リテラル直後の `.`（`1 .toString()`）を保持する場合に true。
constexpr auto js_needs_space(char prev, char c) noexcept -> bool {
  auto const word = [](char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')
        || ch == '_' || ch == '$' || static_cast<unsigned char>(ch) >= 0x80;
  };
  return (word(prev) && word(c)) || (prev == c && (c == '+' || c == '-' || c == '/')) || ((prev >= '0' && prev <= '9') && c == '.');
}

/// @brief 改行を挟む 2 トークンの間で改行を捨てても ASI（自動セミコロン挿入）の結果が変わらないか判定する
///
/// 直前が式を必ず継続させる記号、または直後が閉じ括弧・区切りなら改行は意味を持たない。
/// `+` `-` `/` は後置 `++` / `--` や正規表現リテラルの終端になり得るため改行を残す。
constexpr auto js_newline_droppable(char prev, char c) noexcept -> bool {
  constexpr auto continues = std::string_view{"{([,;:?=<>*%&|^!~"};
  constexpr auto closes = std::string_view{"})],"};
  return continues.find(prev) != std::string_view::npos || closes.find(c) != std::string_view::npos;
}

/// @brief output[0, offset) の末尾が単語 word で終わるか（直前が識別子文字でない）判定する
constexpr auto js_output_ends_with_word(char const* output, size_t offset, std::string_view word) noexcept -> bool {
  if (offset < word.size() || std::string_view{output + offset - word.size(), word.size()} != word) {
    return false;
  }
  if (offset == word.size()) {
    return true;
  }
  auto const before = output[offset - word.size() - 1];
  if (before == '.') {
    return false;
  }
  return !js_needs_space(before, 'a');
}

// 先頭の '{' の判定は hot な minify_js ループへ展開するとコード生成が悪化するため別関数にする
#if defined(_MSC_VER)
#define FROZENCHARS_DETAIL_JS_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define FROZENCHARS_DETAIL_JS_NOINLINE __attribute__((noinline))
#else
#define FROZENCHARS_DETAIL_JS_NOINLINE
#endif

/// @brief 先頭の '{' がオブジェクトリテラルに見えるか（先頭のキー直後が ':' か）を入力から判定する
///
/// @param input 入力
/// @param len 入力長
/// @param open '{' の位置
FROZENCHARS_DETAIL_JS_NOINLINE constexpr auto js_leading_brace_is_object(char const* input, size_t len, size_t open) noexcept -> bool {
  auto j = open + 1;
  while (j < len && is_any_whitespace(input[j]))
    ++j;
  if (j >= len)
    return false;
  if (input[j] == '"' || input[j] == '\'') {
    auto const q = input[j++];
    while (j < len && input[j] != q) {
      if (input[j] == '\\' && j + 1 < len)
        ++j;
      ++j;
    }
    if (j < len)
      ++j;
  } else if (input[j] == '[') {
    // 計算プロパティキー `[expr]:` のみオブジェクト。先頭ブロックの `[` はブロック
    auto depth = 0;
    auto q = '\0';
    while (j < len) {
      auto const ch = input[j];
      if (q != '\0') {
        if (ch == '\\' && j + 1 < len) {
          j += 2;
          continue;
        }
        if (ch == q)
          q = '\0';
        ++j;
        continue;
      }
      if (ch == '"' || ch == '\'' || ch == '`') {
        q = ch;
      } else if (ch == '[') {
        ++depth;
      } else if (ch == ']') {
        --depth;
        if (depth == 0) {
          ++j;
          break;
        }
      }
      ++j;
    }
    if (depth != 0)
      return false;
  } else if (input[j] == '.') {
    // スプレッド `...` のみオブジェクト。`.5` はブロック内の数値リテラル
    if (!(j + 2 < len && input[j + 1] == '.' && input[j + 2] == '.'))
      return false;
    return true;
  } else {
    auto const is_word = [](char ch) noexcept {
      return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '$' || static_cast<unsigned char>(ch) >= 0x80;
    };
    if (!is_word(input[j]))
      return false;
    while (j < len && is_word(input[j]))
      ++j;
  }
  while (j < len && is_any_whitespace(input[j]))
    ++j;
  return j < len && input[j] == ':';
}

/// @brief 三項演算子の保留 `?` と直近の `:` が三項演算子のものかを追跡する
struct js_ternary_state {
  std::array<std::uint8_t, 16> depths; ///< 保留中の `?` のネスト深度
  std::uint8_t count;                  ///< 保留中の `?` 数
  bool last_colon_ternary;             ///< 直近の有意な `:` が三項演算子の対応か

  /// @brief 三項演算子の `?` を記録する
  constexpr void on_question(size_t depth) noexcept {
    if (count < depths.size() && depth < 255) {
      depths[count++] = static_cast<std::uint8_t>(depth);
    }
  }

  /// @brief `:` が保留中の `?` に対応するか判定し、対応するなら消費する
  constexpr void on_colon(size_t depth) noexcept {
    auto const d = depth < 255 ? static_cast<std::uint8_t>(depth) : std::uint8_t{255};
    last_colon_ternary = count > 0 && depths[count - 1] == d;
    if (last_colon_ternary) {
      --count;
    }
  }
};

/// @brief '{' がオブジェクトリテラルかブロックかを直前の出力から判定する
///
/// 戻り値は 1 がオブジェクト、0 がブロック、2 が ':' 直後で囲む波括弧の種別待ち。
/// @param output 出力バッファ
/// @param offset 出力長
/// @param at_expr_start テンプレート補間式の先頭（式がまだ始まっていない）か
/// @param saw_newline_before 直前の有意なトークン以降に改行があったか
FROZENCHARS_DETAIL_JS_NOINLINE constexpr auto js_brace_kind(char const* output, size_t offset, bool at_expr_start, bool saw_newline_before) noexcept -> int {
  if (at_expr_start) {
    return 1;
  }
  auto j = offset;
  auto had_newline = saw_newline_before;
  while (j > 0 && (output[j - 1] == ' ' || output[j - 1] == '\t' || output[j - 1] == '\n' || output[j - 1] == '\r')) {
    if (output[j - 1] == '\n' || output[j - 1] == '\r')
      had_newline = true;
    --j;
  }
  // 式の先頭にある '{' はオブジェクトリテラルとして扱う（Issue #261）
  if (j == 0) {
    return 1;
  }
  // アロー関数の本体はブロック
  if (j >= 2 && output[j - 2] == '=' && output[j - 1] == '>') {
    return 0;
  }
  auto const is_word = [](char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '$' || static_cast<unsigned char>(ch) >= 0x80;
  };
  if (!is_word(output[j - 1])) {
    auto const prev = output[j - 1];
    // 後置 ++/-- の後の改行は ASI で式が終わるためブロック
    if (had_newline && j >= 2 && output[j - 2] == prev && (prev == '+' || prev == '-')) {
      return 0;
    }
    // ':' の後は呼び出し側で囲む波括弧の種別（オブジェクト内ならオブジェクト、他はブロック）から判定する
    if (prev == ':') {
      return 2;
    }
    // 閉じ括弧・閉じ波括弧・文字列・';' の後はブロック（制御構文や関数本体）
    if (prev == ')' || prev == ']' || prev == '}' || prev == '"' || prev == '\'' || prev == '`' || prev == ';' || prev == '{') {
      return 0;
    }
    return 1;
  }
  auto start = j;
  while (start > 0 && is_word(output[start - 1]))
    --start;
  auto const word = std::string_view{output + start, j - start};
  // return / yield の直後の改行は ASI で式が終わるためブロック
  if (had_newline && (word == "return" || word == "yield")) {
    return 0;
  }
  // export default の '{' はオブジェクトリテラル（default: のラベルは ':' 経由で判定済み）
  if (word == "default") {
    auto k = start;
    while (k > 0 && (output[k - 1] == ' ' || output[k - 1] == '\t' || output[k - 1] == '\n' || output[k - 1] == '\r'))
      --k;
    auto const prev_end = k;
    while (k > 0 && is_word(output[k - 1]))
      --k;
    return k < prev_end && std::string_view{output + k, prev_end - k} == "export" ? 1 : 0;
  }
  constexpr std::string_view keywords[] = {"return", "yield", "await", "typeof", "case", "in", "of", "new", "delete", "void", "throw"};
  for (auto const kw : keywords) {
    if (word == kw)
      return 1;
  }
  // else/do/try/finally/class/function や識別子の後はブロック
  return 0;
}

#undef FROZENCHARS_DETAIL_JS_NOINLINE

/// @brief '/' が正規表現リテラルの開始か（除算ではないか）を直前の出力から判定する
///
/// @param output 出力バッファ
/// @param offset 出力長
/// @param after_control 直前が if/while/for/with の条件式 `)` 直後か
/// @param after_object_brace 直前がオブジェクトリテラルの閉じ `}` か
constexpr auto js_regex_can_start(char const* output, size_t offset, bool after_control, bool after_object_brace) noexcept -> bool {
  if (after_control) {
    return true;
  }
  if (after_object_brace) {
    return false;
  }
  // 後置 `++` / `--` の直後は除算（`a++ / b`）
  if (offset >= 2 && output[offset - 1] == output[offset - 2] && (output[offset - 1] == '+' || output[offset - 1] == '-')) {
    return false;
  }
  auto const is_word = [](char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '$' || static_cast<unsigned char>(ch) >= 0x80;
  };
  auto start = offset;
  while (start > 0 && is_word(output[start - 1]))
    --start;
  if (start == offset) {
    // 直前が記号または先頭。閉じ括弧・文字列の直後は除算とみなす
    if (offset == 0)
      return true;
    auto const prev = output[offset - 1];
    return prev != ')' && prev != ']' && prev != '"' && prev != '\'' && prev != '`';
  }
  if (start > 0 && output[start - 1] == '.') {
    return false;
  }
  // 式の先頭に来るキーワードの直後は正規表現リテラル
  auto const word = std::string_view{output + start, offset - start};
  constexpr std::string_view keywords[] = {"return", "typeof", "case", "in", "of", "new", "delete", "void", "throw", "else", "do", "yield", "await", "default"};
  for (auto const kw : keywords) {
    if (word == kw)
      return true;
  }
  return false;
}

/// @brief ';' の直後（空白・コメントを飛ばした先）が '}' か EOF なら ASI 上省略可能と判定する
constexpr auto js_semicolon_redundant(char const* input, size_t len, size_t j) noexcept -> bool {
  while (true) {
    while (j < len && is_any_whitespace(input[j])) ++j;
    if (j + 1 < len && input[j] == '/' && input[j + 1] == '/') {
      while (j < len && input[j] != '\n' && input[j] != '\r')
        ++j;
      continue;
    }
    if (j + 1 < len && input[j] == '/' && input[j + 1] == '*') {
      j += 2;
      while (j + 1 < len && !(input[j] == '*' && input[j + 1] == '/')) ++j;
      j = j + 1 < len ? j + 2 : len;
      continue;
    }
    return j >= len || input[j] == '}';
  }
}

/// @brief JavaScript を限定的に最小化する内部実装（バッファベース）
///
/// コメント除去・空白圧縮・ASI 安全な範囲でのセミコロン除去を行う。
/// 文字列リテラル（" ' `）とテンプレートリテラルの補間 ${} の内容は保持する。
///
/// @param input 入力（終端文字は不要）
/// @param len 入力長
/// @param output 出力バッファ
/// @param output_capacity 出力バッファの容量
/// @return 圧縮後の長さ（終端文字は書き込まない）
constexpr auto minify_js(char const* input, size_t len, char* output, size_t output_capacity) noexcept -> size_t {
  auto offset        = 0uz;
  auto quote         = '\0';
  // テンプレートリテラル内の ${} 補間状態（ネスト対応）
  /**
   * @brief テンプレートリテラルの補間式の解析状態を保持する
   */
  struct template_frame {
    size_t brace_depth;                  ///< 0 はテンプレート本文、>0 は補間式 ${...} 内
    char expr_quote;                     ///< 補間式内の文字列クォート
    bool escaped;                        ///< 補間式内の文字列エスケープ状態
    bool after_control;                  ///< 補間式内で制御構文の直後か
    bool after_object_brace;             ///< 補間式内で最後のトークンがオブジェクトの閉じ '}' か
    bool expr_started;                   ///< 補間式で有意なトークンを出力したか
    size_t last_sig_offset;              ///< 補間式内で最後に有意な文字を出力した位置
    std::uint64_t brace_object_mask;     ///< 補間式内の '{' 深度ごとのオブジェクトリテラル判定
    std::array<bool, 64> control_parens; ///< 補間式内で制御構文の条件部か
    size_t paren_depth;                  ///< 補間式内の括弧深度
    js_ternary_state ternary;            ///< 補間式内の三項演算子状態
    bool saw_newline;                    ///< 補間式内で最後の有意なトークン以降に改行があったか
    std::uint8_t bracket_depth;          ///< 補間式内の角括弧深度
  };
  std::array<template_frame, 16> template_stack;
  auto template_depth = 0uz;
  auto pending_space = false;
  auto pending_newline = false; // 遅延空白に改行が含まれるか（ASI に影響する）
  // 開き括弧が if / while / for / with の条件部か（64 段まで追跡）。
  // 直後の ';' は空文なので、'}' の前でも省略できない
  auto control_parens = std::array<bool, 64>{};
  auto paren_depth = 0uz;
  auto after_control = false;
  auto brace_object_mask = std::uint64_t{0};
  auto brace_depth = 0uz;
  auto after_object_brace = false;
  auto ternary = js_ternary_state{};
  auto bracket_depth = std::uint8_t{0};
  auto const put = [&](char ch) noexcept { if (offset < output_capacity) output[offset++] = ch; };

  for (auto i = 0uz; i < len;) {
    auto const c = input[i];

    // 文字列/テンプレートリテラル内部: エスケープを含めそのまま出力し、閉じクォートを検出する
    if (quote != '\0') {
      if (quote == '`') {
        auto& frame = template_stack[template_depth - 1];
        // テンプレート本文
        if (frame.brace_depth == 0) {
          put(c);
          if (c == '\\') {
            if (i + 1 < len)
              put(input[i + 1]);
            i += 2;
            continue;
          }
          if (c == '`') {
            --template_depth;
            if (template_depth == 0) {
              quote = '\0';
            } else {
              auto& parent = template_stack[template_depth - 1];
              parent.last_sig_offset = offset;
              parent.after_control = false;
              parent.after_object_brace = false;
              parent.saw_newline = false;
            }
            ++i;
            continue;
          }
          if (c == '$' && i + 1 < len && input[i + 1] == '{') {
            put('{');
            frame.brace_depth = 1;
            frame.expr_quote = '\0';
            frame.escaped = false;
            frame.last_sig_offset = offset;
            frame.brace_object_mask = 0;
            frame.control_parens.fill(false);
            frame.paren_depth = 0;
            frame.after_control = false;
            frame.after_object_brace = false;
            frame.expr_started = false;
            frame.saw_newline = false;
            frame.ternary = {};
            frame.bracket_depth = 0;
            i += 2;
            continue;
          }
          ++i;
          continue;
        }
        // 補間式 ${...} 内: クォートとネストしたテンプレートを追跡しつつそのまま保持する
        if (frame.expr_quote != '\0') {
          put(c);
          frame.last_sig_offset = offset;
          frame.after_object_brace = false;
          frame.expr_started = true;
          frame.saw_newline = false;
          if (frame.escaped) {
            frame.escaped = false;
          } else if (c == '\\') {
            frame.escaped = true;
          } else if (c == frame.expr_quote) {
            frame.expr_quote = '\0';
            frame.after_control = false;
          }
          ++i;
          continue;
        }
        if (c == '\'' || c == '"') {
          frame.expr_quote = c;
          frame.after_control = false;
          frame.after_object_brace = false;
          frame.expr_started = true;
          frame.saw_newline = false;
          put(c);
          frame.last_sig_offset = offset;
          ++i;
          continue;
        }
        if (c == '`') {
          if (template_depth >= template_stack.size()) {
            // 入れ子上限超過時は意味を壊さないよう残りを未圧縮のまま出力する
            for (; i < len; ++i) {
              put(input[i]);
            }
            return offset;
          }
          put(c);
          frame.last_sig_offset = offset;
          frame.after_control = false;
          frame.after_object_brace = false;
          frame.expr_started = true;
          frame.saw_newline = false;
          template_stack[template_depth] = {};
          ++template_depth;
          ++i;
          continue;
        }
        // 補間式内のコメントと正規表現は文字列リテラルと同様に追跡し、内部の ` や {} で状態を壊さない
        if (c == '/' && i + 1 < len && input[i + 1] == '/') {
          while (i < len && input[i] != '\n' && input[i] != '\r') {
            put(input[i++]);
          }
          continue;
        }
        if (c == '/' && i + 1 < len && input[i + 1] == '*') {
          put(input[i++]);
          put(input[i++]);
          while (i < len) {
            auto const cc = input[i++];
            put(cc);
            if (cc == '\n' || cc == '\r') {
              frame.saw_newline = true;
              frame.after_object_brace = false;
            }
            if (i < len && cc == '*' && input[i] == '/') {
              put(input[i++]);
              break;
            }
          }
          continue;
        }
        if (c == '/' && js_regex_can_start(output, frame.last_sig_offset, frame.after_control, frame.after_object_brace)) {
          put('/');
          ++i;
          bool in_class = false;
          while (i < len) {
            auto const rc = input[i];
            if (rc == '\\' && i + 1 < len) {
              put(rc);
              put(input[i + 1]);
              i += 2;
              continue;
            }
            if (rc == '\n' || rc == '\r') {
              break;
            }
            put(rc);
            ++i;
            if (rc == '[') {
              in_class = true;
            } else if (rc == ']') {
              in_class = false;
            } else if (rc == '/' && !in_class) {
              break;
            }
          }
          frame.last_sig_offset = offset;
          frame.after_control = false;
          frame.after_object_brace = false;
          frame.expr_started = true;
          frame.saw_newline = false;
          continue;
        }
        if (is_any_whitespace(c)) {
          put(c);
          if (c == '\n' || c == '\r') {
            frame.saw_newline = true;
            frame.after_object_brace = false;
          }
          ++i;
          continue;
        }
        frame.after_control = false;
        frame.after_object_brace = false;
        switch (c) {
        case '(':
          if (frame.paren_depth < frame.control_parens.size()) {
            frame.control_parens[frame.paren_depth] = js_output_ends_with_word(output, frame.last_sig_offset, "if") || js_output_ends_with_word(output, frame.last_sig_offset, "while") ||
                                                      js_output_ends_with_word(output, frame.last_sig_offset, "for") || js_output_ends_with_word(output, frame.last_sig_offset, "with");
          }
          ++frame.paren_depth;
          break;
        case ')':
          if (frame.paren_depth > 0) {
            --frame.paren_depth;
            frame.after_control = frame.paren_depth < frame.control_parens.size() && frame.control_parens[frame.paren_depth];
          }
          break;
        case '{':
          if (frame.brace_depth < 64) {
            auto const bit = std::uint64_t{1} << frame.brace_depth;
            auto const kind = js_brace_kind(output, frame.last_sig_offset, !frame.expr_started, frame.saw_newline);
            auto const enclosing_object = frame.brace_depth > 1 && ((frame.brace_object_mask >> (frame.brace_depth - 1)) & 1) != 0;
            if (kind == 1 || (kind == 2 && (frame.ternary.last_colon_ternary || enclosing_object))) {
              frame.brace_object_mask |= bit;
            } else {
              frame.brace_object_mask &= ~bit;
            }
          }
          ++frame.brace_depth;
          break;
        case '}':
          if (frame.brace_depth > 1) {
            --frame.brace_depth;
            if (frame.brace_depth < 64) {
              frame.after_object_brace = ((frame.brace_object_mask >> frame.brace_depth) & 1) != 0;
            }
          } else {
            --frame.brace_depth;
          }
          break;
        case '[':
          if (frame.bracket_depth < 255)
            ++frame.bracket_depth;
          break;
        case ']':
          if (frame.bracket_depth > 0)
            --frame.bracket_depth;
          break;
        case '?': {
          auto const optional_chain = i + 1 < len && input[i + 1] == '.' && !(i + 2 < len && input[i + 2] >= '0' && input[i + 2] <= '9');
          auto const non_ternary_q = (optional_chain || (i + 1 < len && input[i + 1] == '?')) || (i > 0 && input[i - 1] == '?');
          if (non_ternary_q) {
          } else {
            frame.ternary.on_question(frame.brace_depth + frame.paren_depth + frame.bracket_depth);
          }
          break;
        }
        case ':':
          frame.ternary.on_colon(frame.brace_depth + frame.paren_depth + frame.bracket_depth);
          break;
        default:
          break;
        }
        put(c);
        frame.last_sig_offset = offset;
        frame.saw_newline = false;
        frame.expr_started = true;
        ++i;
        continue;
      }
      put(c);
      if (c == '\\') {
        if (i + 1 < len) put(input[i + 1]);
        i += 2;
        continue;
      }
      if (c == quote)
        quote = '\0';
      ++i;
      continue;
    }

    // 行コメント // とブロックコメント /* */ は除去し、空白として扱う
    if (c == '/' && i + 1 < len && input[i + 1] == '/') {
      i += 2;
      while (i < len && input[i] != '\n' && input[i] != '\r')
        ++i;
      pending_space = true;
      continue;
    }
    if (c == '/' && i + 1 < len && input[i + 1] == '*') {
      i += 2;
      while (i + 1 < len && !(input[i] == '*' && input[i + 1] == '/')) {
        // 改行を含むブロックコメントは ASI 上は改行として扱われる
        if (input[i] == '\n' || input[i] == '\r')
          pending_newline = true;
        ++i;
      }
      i = i + 1 < len ? i + 2 : len;
      pending_space = true;
      continue;
    }

    if (is_any_whitespace(c)) {
      pending_space = true;
      if (c == '\n' || c == '\r')
        pending_newline = true;
      ++i;
      continue;
    }

    // セミコロン除去（ASI 安全な範囲）。制御構文の直後・else / do の直後の ';' は空文なので残す
    if (c == ';') {
      auto const empty_statement = after_control || js_output_ends_with_word(output, offset, "else") || js_output_ends_with_word(output, offset, "do");
      if (empty_statement || !js_semicolon_redundant(input, len, i + 1))
        put(';');
      pending_space = false;
      pending_newline = false;
      after_control = false;
      after_object_brace = false;
      ++i;
      continue;
    }

    // 遅延空白はトークンの結合を防ぐ場合か、改行が ASI に影響し得る場合のみ出力する
    if (pending_space && offset > 0) {
      auto const prev = output[offset - 1];
      if (pending_newline && !js_newline_droppable(prev, c)) {
        put('\n');
        after_object_brace = false;
      } else if (js_needs_space(prev, c)) {
        put(' ');
      }
    }
    pending_space = false;
    pending_newline = false;

    // 正規表現リテラル: 式の先頭に現れる '/' はコメントではなくリテラル。
    // 文字列と同様に閉じ '/' までをエスケープと文字クラスを考慮してそのまま出力する。
    if (c == '/' && js_regex_can_start(output, offset, after_control, after_object_brace)) {
      put('/');
      ++i;
      bool in_class = false;
      while (i < len) {
        auto const rc = input[i];
        if (rc == '\\' && i + 1 < len) {
          put(rc);
          put(input[i + 1]);
          i += 2;
          continue;
        }
        if (rc == '\n' || rc == '\r')
          break; // 未終端のリテラルは行末で打ち切る
        put(rc);
        ++i;
        if (rc == '[')
          in_class = true;
        else if (rc == ']')
          in_class = false;
        else if (rc == '/' && !in_class)
          break;
      }
      after_control = false;
      after_object_brace = false;
      continue;
    }

    after_control = false;
    after_object_brace = false;
    switch (c) {
    case '(':
      if (paren_depth < control_parens.size()) {
        control_parens[paren_depth] = js_output_ends_with_word(output, offset, "if") || js_output_ends_with_word(output, offset, "while") || js_output_ends_with_word(output, offset, "for") ||
                                      js_output_ends_with_word(output, offset, "with");
      }
      ++paren_depth;
      break;
    case ')':
      if (paren_depth > 0) {
        --paren_depth;
        after_control = paren_depth < control_parens.size() && control_parens[paren_depth];
      }
      break;
    case '{':
      if (brace_depth < 64) {
        auto const bit = std::uint64_t{1} << brace_depth;
        auto const kind = offset == 0 ? (js_leading_brace_is_object(input, len, i) ? 1 : 0) : js_brace_kind(output, offset, false, false);
        auto const enclosing_object = brace_depth > 0 && ((brace_object_mask >> (brace_depth - 1)) & 1) != 0;
        if (kind == 1 || (kind == 2 && (ternary.last_colon_ternary || enclosing_object))) {
          brace_object_mask |= bit;
        } else {
          brace_object_mask &= ~bit;
        }
      }
      ++brace_depth;
      break;
    case '}':
      if (brace_depth > 0) {
        --brace_depth;
        if (brace_depth < 64) {
          after_object_brace = ((brace_object_mask >> brace_depth) & 1) != 0;
        }
      }
      break;
    case '[':
      if (bracket_depth < 255)
        ++bracket_depth;
      break;
    case ']':
      if (bracket_depth > 0)
        --bracket_depth;
      break;
    case '?': {
      auto const optional_chain = i + 1 < len && input[i + 1] == '.' && !(i + 2 < len && input[i + 2] >= '0' && input[i + 2] <= '9');
      auto const non_ternary_q = (optional_chain || (i + 1 < len && input[i + 1] == '?')) || (i > 0 && input[i - 1] == '?');
      if (non_ternary_q) {
      } else {
        ternary.on_question(brace_depth + paren_depth + bracket_depth);
      }
      break;
    }
    case ':':
      ternary.on_colon(brace_depth + paren_depth + bracket_depth);
      break;
    default:
      break;
    }

    if (c == '"' || c == '\'') {
      quote = c;
    } else if (c == '`') {
      quote = '`';
      if (template_depth < template_stack.size()) {
        template_stack[template_depth] = {};
        ++template_depth;
      }
    }
    put(c);
    ++i;
  }
  return offset;
}

/// @brief HTML/XML 本文を最小限の空白へ圧縮する内部実装（バッファベース）
///
/// 文字列リテラル内の文字は保持し、タグ周辺の不要空白とコメント（<!-- ... -->）を除去します。
/// さらに、冗長な属性の削除、布爾属性の圧縮、省略可能な終了タグの除去、
/// 属性値のクォート除去を行います。
///
/// @param input 入力文字列
/// @param output 出力バッファ
/// @param output_capacity 出力バッファの容量
/// @param options minify オプション（ビットフィールド）
/// @param is_xml true なら XML モード（HTML 固有最適化を無効化し、CDATA を透過コピーする）
/// @return constexpr std::size_t 圧縮後の長さ
constexpr auto minify_markup_len(char const* input, std::size_t len, char* output, std::size_t output_capacity, minify_markup_opt options, bool is_xml) noexcept -> std::size_t {
  // 出力位置・入力位置・空白遅延フラグの初期化
  auto offset          = 0uz;
  auto i               = 0uz;
  auto pending_space   = false;
  // 直前に出力したタグがインライン要素なら、その後ろの空白は 1 個残す
  auto last_tag_inline = false;
  // 直前の出力がタグ終端 '>' か（本文中の '>' と区別する）
  auto after_tag = false;
  auto in_style        = false;
  char css_quote = '\0';
  auto css_escaped = false;
  auto css_last_escaped = false;
  auto xml_last_tag_closed = false;
  auto xml_after_cdata = false;
  auto pending_space_multiline = false;

  auto const is_style_close = [&](std::size_t pos) noexcept {
    if (pos + 7 >= len || input[pos] != '<' || input[pos + 1] != '/') {
      return false;
    }
    if (((input[pos + 2] | 0x20) != 's') || ((input[pos + 3] | 0x20) != 't') || ((input[pos + 4] | 0x20) != 'y') || ((input[pos + 5] | 0x20) != 'l') || ((input[pos + 6] | 0x20) != 'e')) {
      return false;
    }
    auto const after = input[pos + 7];
    return after == '>' || after == '/' || is_markup_space(after);
  };

  // 入力全体を1文字ずつ走査し、コメント除去・空白正規化・属性最適化を施しながら出力バッファに詰める
  while (i < len) {
    // XML の CDATA セクションは内部を一切加工せず透過コピー
    if (is_xml && i + 8 < len && input[i] == '<' && input[i + 1] == '!' && input[i + 2] == '[' && input[i + 3] == 'C' && input[i + 4] == 'D' && input[i + 5] == 'A' && input[i + 6] == 'T' &&
        input[i + 7] == 'A' && input[i + 8] == '[') {
      if (pending_space && offset > 0 && offset < output_capacity) {
        if (is_xml && after_tag && !pending_space_multiline && xml_last_tag_closed) {
          output[offset++] = ' ';
        } else {
          flush_pending_space(output[offset - 1], output, offset, output_capacity, pending_space, after_tag, last_tag_inline);
        }
      }
      pending_space = false;
      pending_space_multiline = false;
      auto end = i + 9;
      while (end + 2 < len && !(input[end] == ']' && input[end + 1] == ']' && input[end + 2] == '>')) {
        ++end;
      }
      end = end + 2 < len ? end + 3 : len;
      for (; i < end; ++i) {
        if (offset < output_capacity)
          output[offset++] = input[i];
      }
      // CDATA はテキスト扱いなので、直後の空白をブロック境界として捨てない
      last_tag_inline = true;
      after_tag = false;
      xml_after_cdata = true;
      continue;
    }
    // HTML/XML コメントをブロックごとスキップ（<style> は RAWTEXT 要素なので解釈しない）
    if (!in_style && skip_markup_comment(input, len, i)) {
      continue;
    }

    auto const c = input[i];

    // <style> 内の CSS を minify
    if (in_style) {
      // </style> 閉じタグ検出
      if (is_style_close(i)) {
        in_style = false;
        pending_space = false;
        css_quote = '\0';
        css_escaped = false;
        css_last_escaped = false;
        if (emit_close_tag(input, len, i, output, offset, output_capacity, options, is_xml)) {
          last_tag_inline = false;
          after_tag = true;
          continue;
        }
      }

      if (in_style) {
        if (css_quote != '\0') {
          if (offset < output_capacity)
            output[offset++] = c;
          css_last_escaped = false;
          if (css_escaped) {
            if (!(c == '\r' && i + 1 < len && input[i + 1] == '\n')) {
              css_escaped = false;
            }
          } else if (c == '\\') {
            css_escaped = true;
          } else if (c == css_quote || c == '\n' || c == '\r' || c == '\f') {
            css_quote = '\0';
          }
          ++i;
          continue;
        }

        // /* */ コメント除去（</style> はコメント内でも要素を終了させるため超えて走査しない）
        if (c == '/' && i + 1 < len && input[i + 1] == '*') {
          i += 2;
          while (i + 1 < len && !(input[i] == '*' && input[i + 1] == '/') && !is_style_close(i))
            ++i;
          if (!is_style_close(i)) {
            i = i + 1 < len ? i + 2 : len;
          }
          pending_space = true;
          continue;
        }

        // 空白を遅延して詰める
        if (is_markup_space(c)) {
          pending_space = true;
          ++i;
          continue;
        }

        // 末尾のセミコロンを } の前に除去
        if (!css_last_escaped && c == '}' && offset > 0 && output[offset - 1] == ';') {
          --offset;
        }

        // ネスト規則・@media 内のセレクタを区別できないため ':' 前空白は常に保持し、`--prop: ;` / `--prop: }` の空白も保持する
        if (pending_space) {
          auto const preserve_custom_prop_space = (c == ';' || c == '}') && offset > 0 && output[offset - 1] == ':';
          // CSS 構文文字の前の不要な空白を除去
          if ((c == '{' || c == '}' || c == ';') && !preserve_custom_prop_space) {
            if (!css_last_escaped && offset > 0 && output[offset - 1] == ' ' && !(offset >= 2 && output[offset - 2] == ':'))
              --offset;
            pending_space = false;
          }
          // 遅延空白を出力（セレクタ間のスペースは保持）
          // CSS 構文文字の直後の空白は除去（{ : ; の後の空白）
          if (pending_space && offset > 0) {
            auto const prev = output[offset - 1];
            auto const prev_ok = prev != '\0' && (css_last_escaped || (prev != '<' && prev != '>' && prev != '=' && prev != '/' && prev != '{' && prev != ':' && prev != ';'));
            auto const next_ok = c != '>' && c != '=' && c != '/' && c != '{' && (c != '}' || preserve_custom_prop_space);
            auto const emit_css = (prev_ok || preserve_custom_prop_space) && next_ok;
            if (emit_css && offset < output_capacity) {
              output[offset++] = ' ';
              css_last_escaped = false;
            }
            pending_space = false;
          }
        }

        auto const flags = CSS_CHAR_FLAGS[static_cast<unsigned char>(c)];
        if (flags != 0) {
          if (flags & 1) {
            if (offset < output_capacity)
              output[offset++] = c;
            ++i;
            if (i < len && !is_style_close(i)) {
              if (offset < output_capacity)
                output[offset++] = input[i];
              css_last_escaped = true;
              ++i;
            } else {
              css_last_escaped = false;
            }
            continue;
          }
          if (flags & 2) {
            css_quote = c;
            css_escaped = false;
          }
        }
        if (offset < output_capacity) output[offset++] = c;
        css_last_escaped = false;
        ++i;
        continue;
      }
    }

    // テンプレートタグ {{ ... }} は保護区間として透過コピーする（Mustache/injamm 対応）
    if (c == '{' && i + 1 < len && input[i + 1] == '{') {
      // セクション/コメント/パーシャル ({{# {{/ {{^ {{! {{>) は構造タグなので前後の空白を捨てる。
      // それ以外 ({{name}} 等) はインラインテキスト扱いで、前の空白は 1 個残す
      auto const sigil = i + 2 < len ? input[i + 2] : '\0';
      auto const structural = sigil == '#' || sigil == '/' || sigil == '^' || sigil == '!' || sigil == '>';
      if (structural) {
        if (offset > 0 && output[offset - 1] == ' ')
          --offset;
      } else if (pending_space && offset > 0 && offset < output_capacity) {
        flush_pending_space(output[offset - 1], output, offset, output_capacity, pending_space, after_tag, last_tag_inline);
      }
      pending_space = false;
      pending_space_multiline = false;
      // {{ から最初に現れる }} までをそのまま出力する
      auto j = i;
      if (offset < output_capacity) {
        output[offset++] = '{';
      }
      if (offset < output_capacity) {
        output[offset++] = '{';
      }
      j += 2;
      while (j + 1 < len && !(input[j] == '}' && input[j + 1] == '}')) {
        if (offset < output_capacity) {
          output[offset++] = input[j];
        }
        ++j;
      }
      if (j + 1 < len) {
        if (offset < output_capacity) {
          output[offset++] = '}';
        }
        if (offset < output_capacity) {
          output[offset++] = '}';
        }
        j += 2;
      }
      i = j;
      pending_space = false;
      pending_space_multiline = false;
      after_tag = false;
      if (structural) {
        while (i < len && is_markup_space(input[i]))
          ++i;
      }
      continue;
    }

    // タグ境界の前後空白は削除し、タグ内では単一空白に正規化する
    if (c == '<') {
      // タグ名を取り出し、インライン要素なら直前の空白を 1 個残す (それ以外は削除)
      auto tag_name_start = i + 1;
      auto const is_closing_tag = tag_name_start < len && input[tag_name_start] == '/';
      if (is_closing_tag)
        ++tag_name_start;
      auto tag_name_end = tag_name_start;
      while (tag_name_end < len && input[tag_name_end] != '>' && input[tag_name_end] != '/' && !is_markup_space(input[tag_name_end]))
        ++tag_name_end;
      auto const tag_name = std::string_view{input + tag_name_start, tag_name_end - tag_name_start};
      auto const is_tag = [&](std::string_view ref) noexcept { return tag_equal_ci(tag_name.data(), tag_name.size(), ref.data(), ref.size()); };
      auto const is_xml_pre = is_xml && tag_name.size() == 3 && tag_name[0] == 'p' && tag_name[1] == 'r' && tag_name[2] == 'e';
      auto const this_tag_inline = !is_xml && is_inline_tag(tag_name.data(), tag_name.size());
      auto const xml_preserve_before_open = is_xml && !is_closing_tag && pending_space && offset > 0 &&
                                            ((!after_tag && (!xml_after_cdata || !pending_space_multiline)) || (after_tag && !pending_space_multiline && xml_last_tag_closed));
      if (offset > 0 && output[offset - 1] == ' ') {
        --offset;
      }
      if (((this_tag_inline && pending_space && offset > 0 && offset < output_capacity && (!after_tag || last_tag_inline)) || xml_preserve_before_open) && offset < output_capacity) {
        output[offset++] = ' ';
      }
      pending_space = false;
      pending_space_multiline = false;

      // XML 宣言・DOCTYPE・処理命令はそのまま透過コピーし、テキストとして扱わない
      if (is_xml && i + 1 < len && (input[i + 1] == '?' || input[i + 1] == '!')) {
        auto end = i + 2;
        if (input[i + 1] == '?') {
          while (end + 1 < len && !(input[end] == '?' && input[end + 1] == '>')) {
            ++end;
          }
          end = end + 1 < len ? end + 2 : len;
        } else {
          char quote = '\0';
          auto brackets = 0;
          while (end < len) {
            if (quote == '\0' && end + 3 < len && input[end] == '<' && input[end + 1] == '!' && input[end + 2] == '-' && input[end + 3] == '-') {
              end += 4;
              while (end + 2 < len && !(input[end] == '-' && input[end + 1] == '-' && input[end + 2] == '>'))
                ++end;
              end = end + 2 < len ? end + 3 : len;
              continue;
            }
            if (quote == '\0' && end + 1 < len && input[end] == '<' && input[end + 1] == '?') {
              end += 2;
              while (end + 1 < len && !(input[end] == '?' && input[end + 1] == '>'))
                ++end;
              end = end + 1 < len ? end + 2 : len;
              continue;
            }
            auto const ch = input[end++];
            if (quote != '\0') {
              if (ch == quote)
                quote = '\0';
            } else if (ch == '"' || ch == '\'') {
              quote = ch;
            } else if (ch == '[') {
              ++brackets;
            } else if (ch == ']' && brackets > 0) {
              --brackets;
            } else if (ch == '>' && brackets == 0) {
              break;
            }
          }
        }
        for (; i < end; ++i) {
          if (offset < output_capacity)
            output[offset++] = input[i];
        }
        last_tag_inline = false;
        after_tag = true;
        xml_last_tag_closed = true;
        xml_after_cdata = false;
        continue;
      }

      // 閉じタグ処理（void / 省略可能ならスキップ、それ以外は出力）
      auto const before_close = offset;
      if (emit_close_tag(input, len, i, output, offset, output_capacity, options, is_xml)) {
        last_tag_inline = this_tag_inline;
        if (offset > before_close) {
          after_tag = true;
        }
        if (is_xml) {
          xml_last_tag_closed = true;
          xml_after_cdata = false;
        }
        continue;
      }
      // 開いたタグ: <! や <? 等はそのまま出力、通常タグは属性最適化
      if (i + 1 < len && input[i + 1] != '/' && input[i + 1] != '!' && input[i + 1] != '?') {
        // script_mode: 0 = JS (minify_js), 1 = importmap (minify_json), 2 = preserve
        auto script_mode = 0u;
        auto self_closing = false;
        auto xml_space_mode = 0u;
        i = emit_open_tag(input, len, i, output, offset, output_capacity, options, &script_mode, &self_closing, is_xml, &xml_space_mode);
        last_tag_inline = this_tag_inline;
        after_tag = true;
        if (!is_xml && is_tag("style") && !self_closing) {
          in_style = true;
          css_quote = '\0';
          css_escaped = false;
          css_last_escaped = false;
          after_tag = false;
        }
        // <script> は type に応じて JS / JSON 最小化、<pre> / <textarea> と preserve_script 指定時は終了タグまで透過コピーする
        auto const is_script = is_tag("script");
        auto const is_pre = is_tag("pre");
        auto const raw_tag = !self_closing && !is_xml && (is_script || is_pre || is_tag("textarea"));
        if (raw_tag) {
          auto const close = find_close_tag(input, len, i, tag_name);
          auto const mode = is_script && !has_flag(options, minify_markup_opt::preserve_script) ? script_mode : 2u;
          if (mode == 0u) {
            if (offset < output_capacity) {
              offset += minify_js(input + i, close - i, output + offset, output_capacity - offset);
            }
          } else if (mode == 1u) {
            if (offset < output_capacity) {
              offset += minify_json(input + i, close - i, output + offset, output_capacity - offset);
            }
          } else {
            for (; i < close; ++i) {
              if (offset < output_capacity)
                output[offset++] = input[i];
            }
          }
          i = close;
          auto const before_close_content = offset;
          emit_close_tag(input, len, i, output, offset, output_capacity, options, is_xml);
          after_tag = offset > before_close_content;
        } else if (is_xml && !self_closing && (xml_space_mode == 1 || (is_xml_pre && xml_space_mode != 2))) {
          // xml:space="preserve" / <pre> は終了タグまで内容を保持し、xml:space="default" の子だけ再帰的に minify する
          auto const close = find_matching_close_tag_xml(input, len, i, tag_name);
          auto pos = i;
          while (pos < close) {
            auto text_end = pos;
            while (text_end < close && input[text_end] != '<')
              ++text_end;
            for (; pos < text_end; ++pos) {
              if (offset < output_capacity)
                output[offset++] = input[pos];
            }
            if (pos >= close)
              break;
            if (pos + 3 < close && input[pos + 1] == '!' && input[pos + 2] == '-' && input[pos + 3] == '-') {
              auto end = pos + 4;
              while (end + 2 < close && !(input[end] == '-' && input[end + 1] == '-' && input[end + 2] == '>'))
                ++end;
              end = end + 2 < close ? end + 3 : close;
              for (; pos < end; ++pos) {
                if (offset < output_capacity)
                  output[offset++] = input[pos];
              }
              continue;
            }
            if (pos + 8 < close && std::string_view{input + pos, 9} == "<![CDATA[") {
              auto end = pos + 9;
              while (end + 2 < close && !(input[end] == ']' && input[end + 1] == ']' && input[end + 2] == '>'))
                ++end;
              end = end + 2 < close ? end + 3 : close;
              for (; pos < end; ++pos) {
                if (offset < output_capacity)
                  output[offset++] = input[pos];
              }
              continue;
            }
            if (pos + 1 < close && input[pos + 1] == '?') {
              auto end = pos + 2;
              while (end + 1 < close && !(input[end] == '?' && input[end + 1] == '>'))
                ++end;
              end = end + 1 < close ? end + 2 : close;
              for (; pos < end; ++pos) {
                if (offset < output_capacity)
                  output[offset++] = input[pos];
              }
              continue;
            }
            auto const child_closing = pos + 1 < close && input[pos + 1] == '/';
            auto name_start = pos + (child_closing ? 2 : 1);
            auto name_end = name_start;
            while (name_end < close && input[name_end] != '>' && input[name_end] != '/' && !is_markup_space(input[name_end]))
              ++name_end;
            auto tag_end = name_end;
            char quote = '\0';
            while (tag_end < close) {
              auto const ch = input[tag_end++];
              if (quote != '\0') {
                if (ch == quote)
                  quote = '\0';
              } else if (ch == '"' || ch == '\'') {
                quote = ch;
              } else if (ch == '>') {
                break;
              }
            }
            auto slash_pos = tag_end >= 2 ? tag_end - 2 : 0uz;
            while (slash_pos > name_end && is_markup_space(input[slash_pos]))
              --slash_pos;
            auto const tag_self_closing = tag_end > 0 && input[tag_end - 1] == '>' && slash_pos >= name_end && input[slash_pos] == '/';
            if (!child_closing && !tag_self_closing && xml_space_attr_mode(input, close, pos) == 2) {
              auto const child_name = std::string_view{input + name_start, name_end - name_start};
              auto child_close = find_matching_close_tag_xml(input, close, tag_end, child_name);
              auto child_end = child_close;
              while (child_end < close && input[child_end] != '>')
                ++child_end;
              child_end = child_end < close ? child_end + 1 : close;
              if (offset < output_capacity) {
                offset += minify_markup_len(input + pos, child_end - pos, output + offset, output_capacity - offset, options, true);
              }
              pos = child_end;
              continue;
            }
            for (; pos < tag_end; ++pos) {
              if (offset < output_capacity)
                output[offset++] = input[pos];
            }
          }
          i = close;
          auto const before_close_content = offset;
          emit_close_tag(input, len, i, output, offset, output_capacity, options, is_xml);
          after_tag = offset > before_close_content;
          xml_last_tag_closed = true;
          xml_after_cdata = false;
        } else if (is_xml) {
          xml_last_tag_closed = self_closing;
          xml_after_cdata = false;
        }
        continue;
      }

      after_tag = false;
      if (offset < output_capacity) {
        output[offset++] = c;
      }
      ++i;
      continue;
    }

    // 空白文字は遅延フラグを立ててスキップ
    if (is_markup_space(c)) {
      pending_space = true;
      if (is_xml && (c == '\n' || c == '\r')) {
        pending_space_multiline = true;
      }
      ++i;
      continue;
    }

    // 遅延された空白を出力するか判定してから文字を出力
    if (pending_space) {
      if (offset > 0) {
        if (is_xml && after_tag && xml_last_tag_closed) {
          if (offset < output_capacity)
            output[offset++] = ' ';
        } else {
          flush_pending_space(output[offset - 1], output, offset, output_capacity, pending_space, after_tag, last_tag_inline);
        }
      }
      pending_space = false;
      pending_space_multiline = false;
    }
    if (offset < output_capacity) {
      output[offset++] = c;
    }
    after_tag = false;
    xml_after_cdata = false;
    ++i;
  }

  // 末尾の余分な空白を除去して終端し、圧縮結果を返す
  if (offset > 0 && output[offset - 1] == ' ') {
    --offset;
  }
  if (offset < output_capacity) {
    output[offset] = '\0';
  }
  return offset;
}

/// @brief HTML/XML 本文を最小限の空白へ圧縮する内部実装（バッファベース）
constexpr auto minify_markup(char const* input, char* output, std::size_t output_capacity, minify_markup_opt options = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags,
                             bool is_xml = false) noexcept -> std::size_t {
  return minify_markup_len(input, std::char_traits<char>::length(input), output, output_capacity, options, is_xml);
}

/// @brief HTML/XML 本文を最小限の空白へ圧縮する内部実装（FrozenString ラッパ）
///
/// @tparam N 文字列長（終端文字を含む）
/// @param str 入力文字列
/// @param options minify オプション（ビットフィールド）
/// @return auto 圧縮後の文字列
template <size_t N>
[[nodiscard]] auto consteval minify_markup(FrozenString<N> const& str, minify_markup_opt options = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags,
                                           bool is_xml = false) noexcept {
  auto res = FrozenString<N>{};
  res.length = detail::minify_markup(str.buffer.data(), res.buffer.data(), N, options, is_xml);
  return res;
}

}  // namespace detail

// ─── HTML ─────────────────────────────────────────────────────────────────────

/**
 * @brief HTML 文字列を minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @param options minify オプション（ビットフィールド）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_html(FrozenString<N> const& str, minify_markup_opt options = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags) noexcept {
  return detail::minify_markup(str, options);
}

/**
 * @brief HTML 文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @param options minify オプション（ビットフィールド）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_html(char const (&str)[N], minify_markup_opt options = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags) noexcept {
  return minify_html(FrozenString{str}, options);
}

// ─── XML ──────────────────────────────────────────────────────────────────────

/**
 * @brief XML 文字列を minify する
 *
 * HTML5 固有の最適化（void 要素・省略可能終了タグの除去、属性値の省略・クォート除去、
 * `<style>` / `<script>` の特殊処理）は行わず、`<![CDATA[...]]>` はそのまま保持します。
 * テキストと子要素が混在する混合コンテンツの要素境界の空白、`xml:space="preserve"`
 * のサブツリー、`<pre>` の内容は保持します。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @param options minify オプション（ビットフィールド、デフォルトは none）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_xml(FrozenString<N> const& str, minify_markup_opt options = minify_markup_opt::none) noexcept {
  return detail::minify_markup(str, options, true);
}

/**
 * @brief XML 文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @param options minify オプション（ビットフィールド）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_xml(char const (&str)[N], minify_markup_opt options = minify_markup_opt::none) noexcept {
  return minify_xml(FrozenString{str}, options);
}

// ─── JSON ─────────────────────────────────────────────────────────────────────

/**
 * @brief JSON 文字列を minify する
 *
 * 文字列リテラル内は保持し、リテラル外の空白とコメント
 * （行コメント `//` およびブロックコメント）を除去します。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_json(FrozenString<N> const& str) noexcept {
  auto res   = FrozenString<N>{};
  res.length = detail::minify_json(str.buffer.data(), str.length, res.buffer.data(), N);
  return res;
}

/**
 * @brief JSON 文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_json(char const (&str)[N]) noexcept {
  return minify_json(FrozenString{str});
}

// ─── JavaScript ───────────────────────────────────────────────────────────────

/**
 * @brief JavaScript コードを限定的に minify する
 *
 * 以下の処理を行います:
 * - 行コメント `//` とブロックコメントの除去
 * - 文字列リテラル外の空白の除去（識別子同士の結合を防ぐ箇所のみ 1 個残す）
 * - ASI 上省略可能なセミコロン（直後が `}` か終端）の除去
 *
 * 文字列リテラル（"、'、\`）、テンプレートリテラルの補間（${}）、
 * およびエスケープシーケンス内の内容は保持します。
 *
 * @note このミニファイヤーは上記の限定的な処理のみを行います。
 *       変数名の短縮、デッドコード除去などは行いません。テンプレート補間
 *       `${...}` の入れ子は 16 段まで追跡し、上限を超えた場合は以降を
 *       テンプレート内として未圧縮のまま出力します（意味は壊しません）。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_js(FrozenString<N> const& str) noexcept {
  auto res   = FrozenString<N>{};
  res.length = detail::minify_js(str.buffer.data(), str.length, res.buffer.data(), N);
  return res;
}

/**
 * @brief JavaScript コードリテラルを限定的に minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_js(char const (&str)[N]) noexcept {
  return minify_js(FrozenString{str});
}

// ─── YAML ─────────────────────────────────────────────────────────────────────

/**
 * @brief YAML 文字列を minify する
 *
 * インデント構造を壊さない範囲で、行末空白とコメント・空行を削除します。
 * - 引用符内の `#` と、直前が空白でない `#`（`http://x/#frag` など）はコメントとして扱いません
 * - ブロックスカラー（`|` / `>`）の本文は空行・`#` を含めてそのまま保持します
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_yaml(FrozenString<N> const& str) noexcept {
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto in_block = false;                         // ブロックスカラー本文の内側か
  auto block_parent_indent = std::ptrdiff_t{-1}; // ブロックスカラーを開始した行のインデント（ルートは -1）

  auto const is_blank = [](char ch) noexcept { return ch == ' ' || ch == '\t' || ch == '\r'; };
  auto in_single = false;
  auto in_double = false;
  auto escaped = false;
  auto skip_leading_spaces = false;
  auto flow_depth = 0;
  auto json_like_end = false;
  auto after_json_like_colon = false;
  auto in_property = false;
  auto property_verbatim = false;
  auto plain_scalar_open = false;
  auto plain_parent_indent = 0uz;
  auto quote_start_indent = 0uz;

  // 1 行ずつ処理する: [ls, le) が改行を除いた行の範囲
  for (auto ls = 0uz; ls < str.length;) {
    auto le = ls;
    while (le < str.length && str.buffer[le] != '\n') {
      ++le;
    }
    auto const has_newline = le < str.length;
    auto const content_end = (le > ls && str.buffer[le - 1] == '\r') ? le - 1 : le;
    auto indent = 0uz;
    while (ls + indent < content_end && str.buffer[ls + indent] == ' ') {
      ++indent;
    }
    auto blank_line = true;
    for (auto j = ls; j < content_end; ++j) {
      if (!is_blank(str.buffer[j])) {
        blank_line = false;
        break;
      }
    }
    auto line_content_indent = indent;
    {
      auto p = ls + indent;
      while (p < content_end) {
        auto const token_start = p;
        while (p < content_end && !is_blank(str.buffer[p])) {
          ++p;
        }
        auto const len = p - token_start;
        auto const first = str.buffer[token_start];
        if (len == 1 && (first == '-' || first == ':' || first == '?')) {
          while (p < content_end && is_blank(str.buffer[p])) {
            ++p;
          }
          line_content_indent = p - ls;
          continue;
        }
        break;
      }
    }

    // 列 0 の `---` / `...` は文書マーカー。ルートブロックスカラー（親 -1）もここで終端する
    auto const is_doc_marker = indent == 0 && content_end - ls >= 3 && (str.buffer[ls] == '-' || str.buffer[ls] == '.') && str.buffer[ls + 1] == str.buffer[ls] &&
                               str.buffer[ls + 2] == str.buffer[ls] && (content_end - ls == 3 || is_blank(str.buffer[ls + 3]));

    // ブロックスカラー本文（空行または親より深いインデントの行）は内容なのでそのまま保持する
    if (in_block && (blank_line || (!is_doc_marker && static_cast<std::ptrdiff_t>(indent) > block_parent_indent))) {
      for (auto j = ls; j < content_end; ++j) {
        res.buffer[offset++] = str.buffer[j];
      }
      if (has_newline) {
        res.buffer[offset++] = '\n';
      }
      ls = le + 1;
      continue;
    }
    in_block = false;

    auto content_start = ls;
    if (skip_leading_spaces) {
      while (content_start < content_end && (str.buffer[content_start] == ' ' || str.buffer[content_start] == '\t')) {
        ++content_start;
      }
      skip_leading_spaces = false;
    }

    auto plain_continuation = plain_scalar_open && !in_single && !in_double && (flow_depth > 0 || indent > plain_parent_indent);
    in_property = false;
    property_verbatim = false;

    auto const block_indicators_only = [&](size_t end) noexcept {
      auto p = content_start;
      while (p < end) {
        if (str.buffer[p] == ' ' || str.buffer[p] == '\t') {
          ++p;
          continue;
        }
        auto const token_start = p;
        while (p < end && str.buffer[p] != ' ' && str.buffer[p] != '\t') {
          ++p;
        }
        auto const len = p - token_start;
        auto const first = str.buffer[token_start];
        auto const is_single = len == 1 && (first == '-' || first == '?' || first == ':');
        auto const is_doc = token_start == ls && len == 3 && (first == '-' || first == '.') && str.buffer[token_start + 1] == first && str.buffer[token_start + 2] == first;
        if (!is_single && !is_doc) {
          return false;
        }
      }
      return true;
    };

    auto const at_node_start = [&](size_t j) noexcept {
      auto pos = j;
      auto token_j = j;
      while (true) {
        while (pos > content_start && (str.buffer[pos - 1] == ' ' || str.buffer[pos - 1] == '\t')) {
          --pos;
        }
        if (pos == content_start) {
          return !plain_continuation;
        }
        auto const has_space = pos < token_j;
        auto const prev = str.buffer[pos - 1];
        if ((prev == '[' || prev == '{') && flow_depth > 0) {
          return true;
        }
        if (prev == ':') {
          if (has_space || (flow_depth > 0 && after_json_like_colon)) {
            return true;
          }
        }
        if (prev == ',' && flow_depth > 0) {
          return true;
        }
        if (prev == '-' && has_space && !plain_continuation && flow_depth == 0 && block_indicators_only(pos)) {
          return true;
        }
        if (prev == '?' && has_space && !plain_continuation) {
          if (flow_depth == 0 && block_indicators_only(pos)) {
            return true;
          }
          if (flow_depth > 0) {
            auto q = pos - 1;
            while (q > content_start && (str.buffer[q - 1] == ' ' || str.buffer[q - 1] == '\t')) {
              --q;
            }
            if (q == content_start || str.buffer[q - 1] == '[' || str.buffer[q - 1] == '{' || str.buffer[q - 1] == ',') {
              return true;
            }
          }
        }
        auto token_start = pos;
        auto found_verbatim = false;
        auto invalid_verbatim = false;
        if (has_space && str.buffer[pos - 1] == '>') {
          auto k = pos - 1;
          while (k > content_start) {
            --k;
            auto const ch = str.buffer[k];
            if (ch == ' ' || ch == '\t' || ch == '>') {
              break;
            }
            if (ch == '<' && k > content_start && str.buffer[k - 1] == '!') {
              auto const bang = k - 1;
              auto const at_token_start =
                  bang == content_start || is_blank(str.buffer[bang - 1]) ||
                  (flow_depth > 0 && (str.buffer[bang - 1] == '[' || str.buffer[bang - 1] == '{' || str.buffer[bang - 1] == ',' || (after_json_like_colon && str.buffer[bang - 1] == ':')));
              if (at_token_start) {
                if (k + 1 < pos - 1) {
                  token_start = bang;
                  found_verbatim = true;
                } else {
                  invalid_verbatim = true;
                }
                break;
              }
            }
          }
        }
        if (!found_verbatim && !invalid_verbatim) {
          while (token_start > content_start) {
            auto const ch = str.buffer[token_start - 1];
            if (ch == ' ' || ch == '\t' ||
                (flow_depth > 0 && (ch == '[' || ch == '{' || ch == ',' || (ch == ':' && after_json_like_colon && (str.buffer[token_start] == '!' || str.buffer[token_start] == '&'))))) {
              break;
            }
            --token_start;
          }
        }
        auto const first = str.buffer[token_start];
        if (!invalid_verbatim && has_space && (first == '!' || first == '&')) {
          token_j = token_start;
          pos = token_start;
          continue;
        }
        return false;
      }
    };

    // 通常行: 引用符外のコメントを除去し、行末空白を落とす
    auto const line_start = offset;
    auto last_non_space = std::string_view::npos;
    auto line_plain_value = false;
    auto quote_closed_on_line = false;
    auto property_start = 0uz;
    for (auto j = content_start; j < content_end; ++j) {
      auto const c = str.buffer[j];
      // YAML のコメントは行頭か空白の直後の '#' から始まる
      if (!in_single && !in_double && c == '#' && (j == content_start || is_blank(str.buffer[j - 1]))) {
        break;
      }
      res.buffer[offset++] = c;
      auto consumed_property = false;
      if (!in_double && !in_single && in_property) {
        auto const flow_delim = c == ',' || c == '[' || c == '{' || c == ']' || c == '}';
        if (property_verbatim) {
          if (c == '>') {
            property_verbatim = false;
            in_property = false;
          }
          json_like_end = false;
          line_plain_value = false;
          consumed_property = true;
        } else if (is_blank(c) || (flow_depth > 0 && flow_delim)) {
          in_property = false;
        } else {
          if (j == property_start + 1 && str.buffer[property_start] == '!' && c == '<') {
            property_verbatim = true;
          }
          json_like_end = false;
          line_plain_value = false;
          consumed_property = true;
        }
      }

      if (in_double) {
        if (escaped) {
          escaped = false;
        } else if (c == '\\') {
          escaped = true;
        } else if (c == '"') {
          in_double = false;
          quote_closed_on_line = true;
          json_like_end = true;
          after_json_like_colon = false;
          line_plain_value = false;
        }
      } else if (in_single) {
        if (c == '\'') {
          if (j + 1 < content_end && str.buffer[j + 1] == '\'') {
            res.buffer[offset++] = str.buffer[++j];
          } else {
            in_single = false;
            quote_closed_on_line = true;
            json_like_end = true;
            after_json_like_colon = false;
            line_plain_value = false;
          }
        }
      } else if (consumed_property) {
        // タグ・アンカー本体の文字は状態を変えずに出力する
      } else if (is_blank(c)) {
        // 空白は直前のノード状態を維持する
      } else if ((c == '[' || c == '{') && (flow_depth > 0 || at_node_start(j))) {
        ++flow_depth;
        json_like_end = false;
        after_json_like_colon = false;
        line_plain_value = false;
        plain_continuation = false;
      } else if ((c == ']' || c == '}') && flow_depth > 0) {
        --flow_depth;
        json_like_end = true;
        after_json_like_colon = false;
        line_plain_value = false;
        plain_continuation = false;
      } else if (c == '"' && at_node_start(j)) {
        in_double = true;
        quote_start_indent = line_content_indent;
        json_like_end = false;
        after_json_like_colon = false;
        line_plain_value = false;
      } else if (c == '\'' && at_node_start(j)) {
        in_single = true;
        quote_start_indent = line_content_indent;
        json_like_end = false;
        after_json_like_colon = false;
        line_plain_value = false;
      } else if ((c == '!' || c == '&') && at_node_start(j)) {
        in_property = true;
        property_verbatim = false;
        property_start = j;
        json_like_end = false;
        line_plain_value = false;
      } else if (c == '?' && flow_depth > 0 && !plain_continuation) {
        auto prev = j;
        while (prev > content_start && is_blank(str.buffer[prev - 1])) {
          --prev;
        }
        auto const prev_ch = prev > content_start ? str.buffer[prev - 1] : char{0};
        auto const at_key_start = prev == content_start || prev_ch == '[' || prev_ch == '{' || prev_ch == ',';
        auto const next_ok = j + 1 == content_end || is_blank(str.buffer[j + 1]);
        json_like_end = false;
        after_json_like_colon = false;
        line_plain_value = !(at_key_start && next_ok);
      } else if (c == ',') {
        json_like_end = false;
        after_json_like_colon = false;
        line_plain_value = flow_depth == 0;
        if (flow_depth > 0) {
          plain_continuation = false;
        }
      } else if (c == ':') {
        after_json_like_colon = flow_depth > 0 && json_like_end;
        json_like_end = false;
        line_plain_value = false;
        if (flow_depth > 0) {
          plain_continuation = false;
        }
      } else {
        json_like_end = false;
        after_json_like_colon = false;
        line_plain_value = true;
      }
      if (!is_blank(c)) {
        last_non_space = offset - 1;
      }
    }

    // 引用符が閉じていない行は、引用符スカラー内の内容として空行・空白・行末を保持する
    if (in_single || in_double) {
      auto collapse_escaped_break = false;
      if (in_double && escaped) {
        if (has_newline) {
          auto next_start = le + 1;
          auto next_end = next_start;
          while (next_end < str.length && str.buffer[next_end] != '\n') {
            ++next_end;
          }
          auto next_blank = true;
          for (auto p = next_start; p < next_end; ++p) {
            if (str.buffer[p] != ' ' && str.buffer[p] != '\t' && str.buffer[p] != '\r') {
              next_blank = false;
              break;
            }
          }
          collapse_escaped_break = !next_blank;
        }
        if (collapse_escaped_break) {
          // 次行が非空のときだけ行末 '\' と改行を除去し、次行先頭の空白も無視する
          if (offset > line_start && res.buffer[offset - 1] == '\\') {
            --offset;
          }
          skip_leading_spaces = true;
        }
        escaped = false;
      } else {
        escaped = false;
      }
      if (!collapse_escaped_break && has_newline) {
        res.buffer[offset++] = '\n';
      }
      plain_scalar_open = false;
      ls = le + 1;
      continue;
    }

    // 空行・コメントのみの行は出力しない
    if (last_non_space == std::string_view::npos) {
      offset = line_start;
      ls = le + 1;
      continue;
    }
    offset = last_non_space + 1;
    escaped = false;

    // 行末が空白区切りのブロックスカラー指示子（| / > に chomping・インデント指示が続く）なら本文が始まる
    auto k = offset;
    while (k > line_start && (res.buffer[k - 1] == '+' || res.buffer[k - 1] == '-' || (res.buffer[k - 1] >= '0' && res.buffer[k - 1] <= '9'))) {
      --k;
    }
    auto const effective_indent = quote_closed_on_line ? quote_start_indent : indent;
    auto const indicator_output = k > line_start ? k - 1 : line_start;
    // at_node_start は入力バッファの位置を期待するため、出力位置を入力位置へ変換する
    auto const indicator_input = content_start + (indicator_output - line_start);
    if (flow_depth == 0 && k > line_start && (res.buffer[indicator_output] == '|' || res.buffer[indicator_output] == '>') &&
        (indicator_output == line_start || is_blank(res.buffer[indicator_output - 1])) && at_node_start(indicator_input)) {
      in_block = true;
      // 列 0 の文書開始マーカー・任意のノードプロパティ（タグ/アンカー）のみが指示子に先行する場合はルート（親 -1）
      auto const is_root_block = [&]() noexcept -> bool {
        if (indent != 0 || quote_closed_on_line) {
          return false;
        }
        auto p = line_start;
        if (p + 3 <= indicator_output && res.buffer[p] == '-' && res.buffer[p + 1] == '-' && res.buffer[p + 2] == '-' && (p + 3 == indicator_output || is_blank(res.buffer[p + 3]))) {
          p += 3;
          while (p < indicator_output && is_blank(res.buffer[p])) {
            ++p;
          }
        }
        while (p < indicator_output) {
          auto const ch = res.buffer[p];
          if (ch != '!' && ch != '&') {
            return false;
          }
          if (ch == '!' && p + 1 < indicator_output && res.buffer[p + 1] == '<') {
            p += 2;
            while (p < indicator_output && res.buffer[p] != '>') {
              ++p;
            }
            if (p >= indicator_output) {
              return false;
            }
            ++p;
          } else {
            while (p < indicator_output && !is_blank(res.buffer[p])) {
              ++p;
            }
          }
          if (p >= indicator_output || !is_blank(res.buffer[p])) {
            return false;
          }
          while (p < indicator_output && is_blank(res.buffer[p])) {
            ++p;
          }
        }
        return p == indicator_output;
      }();
      auto const has_prefix_content = [&]() noexcept -> bool {
        auto p = ls + line_content_indent;
        while (p < indicator_input) {
          auto const ch = str.buffer[p];
          if (ch != '!' && ch != '&')
            return true;
          if (ch == '!' && p + 1 < indicator_input && str.buffer[p + 1] == '<') {
            p += 2;
            while (p < indicator_input && str.buffer[p] != '>')
              ++p;
            if (p >= indicator_input)
              return true;
            ++p;
          } else {
            while (p < indicator_input && !is_blank(str.buffer[p]))
              ++p;
          }
          while (p < indicator_input && is_blank(str.buffer[p]))
            ++p;
        }
        return false;
      }();
      auto const parent_indent = (!quote_closed_on_line && has_prefix_content) ? line_content_indent : effective_indent;
      block_parent_indent = is_root_block ? std::ptrdiff_t{-1} : static_cast<std::ptrdiff_t>(parent_indent);
      plain_scalar_open = false;
    } else {
      auto only_indicators = true;
      auto p = line_start;
      while (p < offset) {
        while (p < offset && is_blank(res.buffer[p])) {
          ++p;
        }
        if (p >= offset) {
          break;
        }
        auto const token_start = p;
        while (p < offset && !is_blank(res.buffer[p])) {
          ++p;
        }
        auto const len = p - token_start;
        auto const first = res.buffer[token_start];
        auto const is_single = len == 1 && (first == '-' || first == '?' || first == ':');
        auto const is_doc = len == 3 && (first == '-' || first == '.') && res.buffer[token_start + 1] == first && res.buffer[token_start + 2] == first;
        if (!is_single && !is_doc) {
          only_indicators = false;
          break;
        }
      }
      if (!plain_continuation && only_indicators && flow_depth == 0) {
        plain_scalar_open = false;
      } else if (only_indicators && flow_depth > 0 && offset > line_start) {
        auto p = line_start;
        while (p < offset && is_blank(res.buffer[p])) {
          ++p;
        }
        auto q = offset;
        while (q > p && is_blank(res.buffer[q - 1])) {
          --q;
        }
        plain_scalar_open = !(res.buffer[q - 1] == ':' || (!plain_continuation && res.buffer[q - 1] == '?'));
      } else {
        plain_scalar_open = line_plain_value;
      }
      if (plain_scalar_open && !plain_continuation) {
        plain_parent_indent = effective_indent;
        if (flow_depth == 0 && !quote_closed_on_line) {
          auto p = line_start;
          while (p < offset && res.buffer[p] == ' ') {
            ++p;
          }
          auto inner_start = p;
          auto last_nested_indicator = line_start;
          auto indicator_count = 0uz;
          while (p < offset) {
            auto const token_start = p;
            while (p < offset && !is_blank(res.buffer[p])) {
              ++p;
            }
            auto const len = p - token_start;
            auto const first = res.buffer[token_start];
            if (len == 1 && (first == '-' || first == ':' || first == '?')) {
              ++indicator_count;
              if (indicator_count >= 2) {
                last_nested_indicator = token_start;
              }
              while (p < offset && is_blank(res.buffer[p])) {
                ++p;
              }
              inner_start = p;
              continue;
            }
            inner_start = token_start;
            break;
          }
          auto nested_mapping = false;
          for (auto q = inner_start; q < offset; ++q) {
            if (res.buffer[q] == ':' && (q + 1 == offset || is_blank(res.buffer[q + 1]))) {
              nested_mapping = true;
              break;
            }
          }
          if (nested_mapping) {
            plain_parent_indent = inner_start - line_start;
          } else if (indicator_count >= 2) {
            plain_parent_indent = last_nested_indicator - line_start;
          }
        }
      }
    }

    if (has_newline) {
      res.buffer[offset++] = '\n';
    }
    ls = le + 1;
  }

  // 巻き戻した書き込みが length 以降に残ると operator== が壊れるためゼロクリアする
  for (auto j = offset; j < N; ++j) {
    res.buffer[j] = '\0';
  }
  res.length = offset;
  return res;
}

/**
 * @brief YAML 文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_yaml(char const (&str)[N]) noexcept {
  return minify_yaml(FrozenString{str});
}

// ─── SQL ──────────────────────────────────────────────────────────────────────

/**
 * @brief SQL 文字列を minify する
 *
 * 文字列リテラル・識別子引用を保持しつつ、コメントと不要空白を削除します。
 * shorten_types フラグを指定した場合、型キーワードも短縮します（INTEGER→INT 等）。
 * 列名と型名を字句だけでは区別できないため、短縮は既定では無効です。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @param options minify オプション（ビットフィールド）
 * @return auto minify 後の文字列
 */
namespace detail {

/// @brief 識別子トークンを大文字に正規化して buf に書き込む（長さ word_len）
constexpr void to_upper_into(char const* src, size_t word_len, char* buf) noexcept {
  for (auto j = 0uz; j < word_len; ++j) {
    auto const ch = src[j];
    buf[j]        = (ch >= 'a' && ch <= 'z') ? static_cast<char>(ch - ('a' - 'A')) : ch;
  }
}

/// @brief 型キーワードの短縮を試みる（shorten_types が無効なら常に失敗）
///
/// 短縮できた場合は出力バッファへ短縮形を書き込み、入力を消費済みの
/// 位置へ @p i を進めて true を返す。できなかった場合は false を返す。
constexpr auto sql_try_shorten(char const* input, size_t len, size_t& i, size_t word_start, size_t word_len, minify_sql_opt options, char* out, size_t& offset, size_t output_capacity,
                               bool& pending_space) noexcept -> bool {
  if (!has_flag(options, minify_sql_opt::shorten_types)) {
    return false;
  }
  auto upper_buf = std::array<char, 256>{};
  if (word_len > upper_buf.size()) {
    return false;
  }
  to_upper_into(input + word_start, word_len, upper_buf.data());

  auto const* mapping = detail::sql_find_type_shortening(upper_buf.data(), word_len);
  if (mapping == nullptr) {
    return false;
  }
  // CHARACTER VARYING → VARCHAR の特殊処理
  if (word_len == 9 && upper_buf[0] == 'C') {
    auto peek = i;
    while (peek < len && detail::is_any_whitespace(input[peek])) {
      ++peek;
    }
    if (peek + 7 <= len && (peek + 7 == len || !detail::is_sql_id_char(input[peek + 7]))) {
      auto varying_match = true;
      for (auto j = 0uz; j < 7; ++j) {
        auto const upper_ch = (input[peek + j] >= 'a' && input[peek + j] <= 'z') ? static_cast<char>(input[peek + j] - ('a' - 'A')) : input[peek + j];
        if (upper_ch != "VARYING"[j]) {
          varying_match = false;
          break;
        }
      }
      if (varying_match) {
        constexpr char VARCHAR[] = "VARCHAR";
        for (auto j = 0uz; j < 7; ++j) {
          if (offset < output_capacity) {
            out[offset++] = VARCHAR[j];
          }
        }
        i             = peek + 7;
        pending_space = true;
        return true;
      }
    }
  }
  for (auto j = 0uz; j < mapping->short_len; ++j) {
    if (offset < output_capacity) {
      out[offset++] = mapping->short_form[j];
    }
  }
  return true;
}

/// @brief input[start, start+len) が英大文字の word と大文字小文字を無視して一致するか判定する
constexpr auto sql_word_equal_ci(char const* input, size_t start, size_t len, std::string_view word) noexcept -> bool {
  if (len != word.size()) {
    return false;
  }
  for (auto j = 0uz; j < len; ++j) {
    auto const ch = input[start + j];
    auto const upper = (ch >= 'a' && ch <= 'z') ? static_cast<char>(ch - ('a' - 'A')) : ch;
    if (upper != word[j]) {
      return false;
    }
  }
  return true;
}

/// @brief 識別子トークンから AS 除去 / INNER JOIN 簡略化を試みる
/// @param in_cast 直近の開き括弧が CAST( / TRY_CAST( / SAFE_CAST( のものか（その AS は構文上必須）
/// @return 最適化を適用して入力を消費したら true（呼び出し側は continue）
constexpr auto sql_optimize_keyword(char const* input, size_t len, size_t& i, size_t word_start, size_t word_len, minify_sql_opt options, bool in_cast) noexcept -> bool {
  // AS キーワードの除去（別名の AS のみ。次が識別子なら AS をスキップ）
  if (has_flag(options, minify_sql_opt::remove_as) && !in_cast && sql_word_equal_ci(input, word_start, word_len, "AS")) {
    auto peek = i;
    while (peek < len && detail::is_any_whitespace(input[peek])) {
      ++peek;
    }
    auto next_end = peek;
    while (next_end < len && detail::is_sql_id_char(input[next_end])) {
      ++next_end;
    }
    // CREATE VIEW v AS SELECT ... や CREATE TYPE ... AS ENUM / PROCEDURE ... AS BEGIN 等の文レベルの AS は残す
    constexpr std::string_view statement_keywords[] = {"SELECT", "WITH",     "VALUES",   "TABLE",  "ENUM",   "BEGIN", "RETURN", "RETURNS", "MATERIALIZED", "NOT",
                                                       "OBJECT", "EXTERNAL", "IDENTITY", "RANGE",  "VARRAY", "RULE",  "ON",     "DECLARE", "SET",          "INSERT",
                                                       "UPDATE", "DELETE",   "MERGE",    "CREATE", "DROP",   "ALTER", "EXEC",   "EXECUTE", "DO",           "CALL"};
    bool statement_follows = false;
    for (auto const keyword : statement_keywords) {
      if (sql_word_equal_ci(input, peek, next_end - peek, keyword)) {
        statement_follows = true;
        break;
      }
    }
    if (peek < len && detail::is_sql_id_start(input[peek]) && !statement_follows) {
      i = peek;
      return true;
    }
  }
  // INNER JOIN の簡略化（INNER をスキップして次の JOIN から処理）
  if (has_flag(options, minify_sql_opt::simplify_join) && word_len == 5) {
    auto upper = std::array<char, 5>{};
    to_upper_into(input + word_start, 5, upper.data());
    if (upper[0] == 'I' && upper[1] == 'N' && upper[2] == 'N' && upper[3] == 'E' && upper[4] == 'R') {
      auto peek = i;
      while (peek < len && detail::is_any_whitespace(input[peek])) {
        ++peek;
      }
      if (peek + 4 <= len && (peek + 4 == len || !detail::is_sql_id_char(input[peek + 4]))) {
        auto join_match = true;
        for (auto j = 0uz; j < 4; ++j) {
          auto const upper_ch = (input[peek + j] >= 'a' && input[peek + j] <= 'z') ? static_cast<char>(input[peek + j] - ('a' - 'A')) : input[peek + j];
          if (upper_ch != "JOIN"[j]) {
            join_match = false;
            break;
          }
        }
        if (join_match) {
          i = peek;
          return true;
        }
      }
    }
  }
  return false;
}

/// @brief 識別子トークンを出力する（型短縮を試み、失敗ならそのまま出力）
constexpr void sql_emit_identifier(char const* input, size_t len, size_t& i, size_t word_start, size_t word_len, minify_sql_opt options, char* out, size_t& offset, size_t output_capacity,
                                   bool& pending_space) noexcept {
  if (sql_try_shorten(input, len, i, word_start, word_len, options, out, offset, output_capacity, pending_space)) {
    return;
  }
  for (auto j = 0uz; j < word_len; ++j) {
    if (offset < output_capacity) {
      out[offset++] = input[word_start + j];
    }
  }
}

/// @brief SQL 文字列を minify する（バッファベース）
///
/// 文字列リテラル・識別子引用を保持しつつ、コメントと不要空白を削除します。
/// shorten_types フラグを指定した場合、型キーワードも短縮します（INTEGER→INT 等）。
/// 列名と型名を字句だけでは区別できないため、短縮は既定では無効です。
///
/// @param input 入力文字列
/// @param output 出力バッファ
/// @param output_capacity 出力バッファの容量
/// @param options minify オプション（ビットフィールド）
/// @return constexpr std::size_t 圧縮後の長さ
constexpr auto minify_sql(char const* input, char* output, std::size_t output_capacity, minify_sql_opt options = minify_sql_opt::none) noexcept -> std::size_t {
  // 出力位置・入力位置・各種引用符モード・空白遅延フラグの初期化
  auto offset        = 0uz;
  auto i             = 0uz;
  auto in_single     = false;
  auto in_double     = false;
  auto in_backtick   = false;
  auto in_bracket    = false;
  auto bracket_nested = false;
  auto bracket_quote = '\0';
  auto bracket_depth = 0uz;
  auto pending_space = false;
  auto const len     = std::char_traits<char>::length(input);
  // 括弧の深さと、各深さの開き括弧が CAST 系関数のものかのビット集合（64 段まで追跡）
  auto paren_depth = 0uz;
  auto cast_parens = std::uint64_t{0};
  auto last_word_cast = false;

  // 入力を1文字ずつ走査し、引用符内部の保持・コメント除去・空白正規化・キーワード短縮を施す
  while (i < len) {
    auto const c = input[i];

    // 引用符内部は内容をそのまま保持し、エスケープを処理する
    if (in_single) {
      if (offset < output_capacity) {
        output[offset++] = c;
      }
      if (c == '\'') {
        if (i + 1 < len && input[i + 1] == '\'') {
          if (offset < output_capacity) {
            output[offset++] = '\'';
          }
          i += 2;
          continue;
        }
        in_single = false;
      }
      ++i;
      continue;
    }
    if (in_double) {
      if (offset < output_capacity) {
        output[offset++] = c;
      }
      if (c == '"') {
        if (i + 1 < len && input[i + 1] == '"') {
          if (offset < output_capacity) {
            output[offset++] = '"';
          }
          i += 2;
          continue;
        }
        in_double = false;
      }
      ++i;
      continue;
    }
    if (in_backtick) {
      if (offset < output_capacity) {
        output[offset++] = c;
      }
      if (c == '`') {
        in_backtick = false;
      }
      ++i;
      continue;
    }
    if (in_bracket) {
      if (offset < output_capacity) {
        output[offset++] = c;
      }
      if (bracket_nested) {
        // 配列添字など式に続く `[` は入れ子を数える
        if (bracket_quote != '\0') {
          if (c == bracket_quote) {
            if ((c == '\'' || c == '"') && i + 1 < len && input[i + 1] == c) {
              if (offset < output_capacity) {
                output[offset++] = c;
              }
              i += 2;
              continue;
            }
            bracket_quote = '\0';
          }
        } else if (c == '\'' || c == '"' || c == '`') {
          bracket_quote = c;
        } else if (c == '[') {
          ++bracket_depth;
        } else if (c == ']' && --bracket_depth == 0) {
          in_bracket = false;
          bracket_quote = '\0';
        }
      } else if (c == ']') {
        if (i + 1 < len && input[i + 1] == ']') {
          // SQL Server のブラケット識別子は `]]` で `]` をエスケープする
          if (offset < output_capacity) {
            output[offset++] = ']';
          }
          i += 2;
          continue;
        }
        in_bracket = false;
        bracket_depth = 0;
      }
      ++i;
      continue;
    }

    // ラインコメント --  / ブロックコメント /* */ を削除する
    if (c == '-' && i + 1 < len && input[i + 1] == '-') {
      i += 2;
      while (i < len && input[i] != '\n') {
        ++i;
      }
      pending_space = true;
      continue;
    }
    if (c == '/' && i + 1 < len && input[i + 1] == '*') {
      i += 2;
      while (i + 1 < len && !(input[i] == '*' && input[i + 1] == '/')) {
        ++i;
      }
      i = (i + 1 < len) ? i + 2 : len;
      pending_space = true;
      continue;
    }

    // 空白は遅延出力し、前後が記号でない場合のみ1文字出力する
    if (detail::is_any_whitespace(c)) {
      pending_space = true;
      ++i;
      continue;
    }
    if (pending_space) {
      auto const prev          = offset == 0 ? '\0' : output[offset - 1];
      auto const prev_is_punct = detail::is_sql_punct(prev);
      auto const next_is_punct = detail::is_sql_punct(c);
      auto const next_is_close = c == ')';
      // `- -` を詰めると `--` 行コメントになるため、この組み合わせだけは空白を残す
      auto const would_fuse    = prev == '-' && c == '-';
      if (prev != '\0' && ((!prev_is_punct && !next_is_punct && !next_is_close) || would_fuse)) {
        if (offset < output_capacity) {
          output[offset++] = ' ';
        }
      }
      pending_space = false;
    }

    // 識別子トークンの開始: AS 除去 / INNER JOIN 簡略化 / 型短縮を順に試みる
    if (detail::is_sql_id_start(c)) {
      auto const word_start = i;
      while (i < len && detail::is_sql_id_char(input[i])) {
        ++i;
      }
      auto const word_len = i - word_start;
      auto const in_cast = paren_depth > 0 && paren_depth <= 64 && ((cast_parens >> (paren_depth - 1)) & 1u) != 0;
      last_word_cast =
          sql_word_equal_ci(input, word_start, word_len, "CAST") || sql_word_equal_ci(input, word_start, word_len, "TRY_CAST") || sql_word_equal_ci(input, word_start, word_len, "SAFE_CAST");
      if ((has_flag(options, minify_sql_opt::remove_as) || has_flag(options, minify_sql_opt::simplify_join)) && sql_optimize_keyword(input, len, i, word_start, word_len, options, in_cast)) {
        continue;
      }
      sql_emit_identifier(input, len, i, word_start, word_len, options, output, offset, output_capacity, pending_space);
      continue;
    }

    if (c == '(') {
      ++paren_depth;
      if (paren_depth <= 64) {
        auto const bit = std::uint64_t{1} << (paren_depth - 1);
        cast_parens = last_word_cast ? (cast_parens | bit) : (cast_parens & ~bit);
      }
    } else if (c == ')' && paren_depth > 0) {
      --paren_depth;
    }
    last_word_cast = false;

    if (c == '$') {
      auto tag_end = i + 1;
      if ((i == 0 || !detail::is_sql_id_char(input[i - 1])) && tag_end < len && (input[tag_end] == '$' || detail::is_sql_id_start(input[tag_end]))) {
        while (tag_end < len && input[tag_end] != '$' && detail::is_sql_id_char(input[tag_end])) {
          ++tag_end;
        }
        if (tag_end < len && input[tag_end] == '$') {
          auto const delim = std::string_view{input + i, tag_end - i + 1};
          auto const close = std::string_view{input, len}.find(delim, tag_end + 1);
          auto const copy_end = close == std::string_view::npos ? len : close + delim.size();
          for (; i < copy_end; ++i) {
            if (offset < output_capacity) {
              output[offset++] = input[i];
            }
          }
          continue;
        }
      }
    }

    if (c == '\'') {
      in_single = true;
    } else if (c == '"') {
      in_double = true;
    } else if (c == '`') {
      in_backtick = true;
    } else if (c == '[') {
      in_bracket = true;
      bracket_depth = 1;
      bracket_quote = '\0';
      bracket_nested = detail::sql_bracket_opens_nested(input, i);
    }
    if (offset < output_capacity) {
      output[offset++] = c;
    }
    ++i;
  }

  // 末尾の余分な空白を除去して終端し、圧縮結果を返す
  if (offset > 0 && output[offset - 1] == ' ') {
    --offset;
  }
  if (offset < output_capacity) {
    output[offset] = '\0';
  }
  return offset;
}

}  // namespace detail

/// @brief SQL 文字列を minify する（FrozenString ラッパ）
///
/// @tparam N 文字列長（終端文字を含む）
/// @param str 対象文字列
/// @param options minify オプション（ビットフィールド）
/// @return auto minify 後の文字列
template <size_t N>
[[nodiscard]] auto consteval minify_sql(FrozenString<N> const& str, minify_sql_opt options = minify_sql_opt::none) noexcept {
  auto res = FrozenString<N>{};
  res.length = detail::minify_sql(str.buffer.data(), res.buffer.data(), N, options);
  return res;
}

/**
 * @brief SQL 文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @param options minify オプション（ビットフィールド）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_sql(char const (&str)[N], minify_sql_opt options = minify_sql_opt::none) noexcept {
  return minify_sql(FrozenString{str}, options);
}

// ─── Cypher ───────────────────────────────────────────────────────────────────

namespace detail {

/// @brief 文字が識別子文字 [a-zA-Z0-9_] かどうかを判定する
constexpr bool isIdentChar(char c) noexcept {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9') || c == '_';
}

/// @brief 文字列リテラル・リスト・関数呼び出しなどの終端文字かどうかを判定する
constexpr bool isCloseChar(char c) noexcept {
  return c == '\'' || c == '"' || c == '`' || c == ')' || c == ']' || c == '}';
}

/// @brief 識別子トークンが指定キーワードと一致するかを大文字小文字を無視して判定する
constexpr bool cypher_token_eq(char const* tok, std::size_t len, char const* ref) noexcept {
  std::size_t rlen = 0;
  while (ref[rlen] != '\0') {
    ++rlen;
  }
  if (len != rlen) {
    return false;
  }
  for (std::size_t k = 0; k < len; ++k) {
    char a = tok[k];
    if (a >= 'a' && a <= 'z') {
      a = static_cast<char>(a - ('a' - 'A'));
    }
    char b = ref[k];
    if (b >= 'a' && b <= 'z') {
      b = static_cast<char>(b - ('a' - 'A'));
    }
    if (a != b) {
      return false;
    }
  }
  return true;
}

/// @brief 直後の '(' の前に空白が必須な Cypher キーワードか判定する
/// （文法 iC_CopyTO: COPY SP '(' が SP を必須とする）
constexpr bool needs_space_before_paren(char const* tok, std::size_t len) noexcept {
  return cypher_token_eq(tok, len, "COPY");
}

/// @brief 直前の空白を維持すべきか判定する（識別子-識別子間など必要な場合のみ空白を挿入）
constexpr bool cypher_needs_space(char last_out, char c, char const* last_id, std::size_t last_id_len) noexcept {
  auto const id_to_id      = isIdentChar(last_out) && isIdentChar(c);
  auto const id_to_q       = isIdentChar(last_out) && (c == '\'' || c == '"' || c == '`');
  auto const close_to_id   = isCloseChar(last_out) && isIdentChar(c);
  auto const wild_to_id    = last_out == '*' && isIdentChar(c);
  auto const id_to_wild    = isIdentChar(last_out) && c == '*';
  auto const id_to_paren   = isIdentChar(last_out) && c == '(';
  auto const close_to_paren = isCloseChar(last_out) && c == '(';
  if (id_to_id || id_to_q || close_to_id || wild_to_id || id_to_wild || close_to_paren) {
    return true;
  }
  // COPY 等、直後の '(' の前に空白が必須なキーワードのみ空白を残す
  return id_to_paren && needs_space_before_paren(last_id, last_id_len);
}

/// @brief output[0, len) の末尾が Lua/Luau の 16 進数リテラル（0x...）で終わるか判定する
constexpr bool lua_output_ends_hex_number(char const* output, std::size_t len) noexcept {
  auto const is_hex_digit = [](char ch) noexcept { return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'); };
  auto const is_digit_part = [&](char ch) noexcept { return is_hex_digit(ch) || ch == '_'; };
  auto pos = len;
  while (pos > 0 && (is_digit_part(output[pos - 1]) || output[pos - 1] == '.' || output[pos - 1] == 'p' || output[pos - 1] == 'P' || output[pos - 1] == '+' || output[pos - 1] == '-')) {
    --pos;
  }
  if (pos < 2 || output[pos - 2] != '0' || (output[pos - 1] != 'x' && output[pos - 1] != 'X')) {
    return false;
  }
  if (pos - 2 > 0 && isIdentChar(output[pos - 3])) {
    return false;
  }
  auto i = pos;
  bool has_digit = false;
  while (i < len && is_digit_part(output[i])) {
    if (output[i] != '_') {
      has_digit = true;
    }
    ++i;
  }
  if (i < len && output[i] == '.') {
    ++i;
    while (i < len && is_digit_part(output[i])) {
      if (output[i] != '_') {
        has_digit = true;
      }
      ++i;
    }
  }
  if (!has_digit) {
    return false;
  }
  if (i < len && (output[i] == 'p' || output[i] == 'P')) {
    ++i;
    if (i < len && (output[i] == '+' || output[i] == '-')) {
      ++i;
    }
    bool exp_has_digit = false;
    while (i < len && ((output[i] >= '0' && output[i] <= '9') || output[i] == '_')) {
      if (output[i] != '_') {
        exp_has_digit = true;
      }
      ++i;
    }
    if (!exp_has_digit) {
      return false;
    }
  }
  return i == len;
}

// ホットな字句解析ループへ展開するとコード生成が悪化するため、低温の補間文字列処理は別関数にする
#if defined(_MSC_VER)
#define FROZENCHARS_DETAIL_LUA_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define FROZENCHARS_DETAIL_LUA_NOINLINE __attribute__((noinline))
#else
#define FROZENCHARS_DETAIL_LUA_NOINLINE
#endif

/**
 * @brief Lua の長括弧 `[=...=[` のレベルを取得する
 *
 * @param input 入力文字列
 * @param i 長括弧の開始位置
 * @return int 長括弧のレベル（長括弧でなければ -1）
 */
constexpr int long_bracket_level(char const* input, std::size_t i) noexcept;
/**
 * @brief Lua の長括弧の閉じ位置を探索する
 *
 * @param input 入力文字列
 * @param from 探索開始位置
 * @param level 長括弧のレベル
 * @return std::size_t 閉じ位置（見つからなければ入力長）
 */
constexpr std::size_t find_long_bracket_close(char const* input, std::size_t from, int level) noexcept;

/// @brief Luau バッククォート補間文字列を 1 トークン分そのまま出力する
FROZENCHARS_DETAIL_LUA_NOINLINE constexpr std::size_t lua_consume_backtick(char const* input, std::size_t pos, char* output, std::size_t output_capacity, std::size_t& out_len,
                                                                           char& last_out) noexcept {
  auto const put = [&](char ch) noexcept {
    if (out_len < output_capacity - 1) {
      output[out_len++] = ch;
      last_out = ch;
    }
  };
  put(input[pos++]);
  constexpr std::size_t MAX_NESTED_BACKTICKS = 64;
  std::array<std::size_t, MAX_NESTED_BACKTICKS> saved_brace_depths{};
  std::size_t nested_depth = 0;
  std::size_t brace_depth = 0;
  char expr_quote = '\0';
  while (input[pos] != '\0') {
    char const c = input[pos];
    if (brace_depth > 0 && expr_quote == '\0') {
      // 補間式内の長括弧/コメントは内部の ` や {} を無視して verbatim コピーする
      if (c == '-' && input[pos + 1] == '-') {
        if (input[pos + 2] == '[') {
          int const level = long_bracket_level(input, pos + 2);
          if (level >= 0) {
            std::size_t const close = find_long_bracket_close(input, pos + 2, level);
            if (close != static_cast<std::size_t>(-1)) {
              auto const end = close + static_cast<std::size_t>(level) + 2;
              while (pos < end && input[pos] != '\0')
                put(input[pos++]);
              continue;
            }
            while (input[pos] != '\0')
              put(input[pos++]);
            return pos;
          }
        }
        while (input[pos] != '\0' && input[pos] != '\n' && input[pos] != '\r')
          put(input[pos++]);
        if (input[pos] == '\n' || input[pos] == '\r')
          put(input[pos++]);
        continue;
      }
      if (c == '[') {
        int const level = long_bracket_level(input, pos);
        if (level >= 0) {
          std::size_t const close = find_long_bracket_close(input, pos, level);
          if (close != static_cast<std::size_t>(-1)) {
            auto const end = close + static_cast<std::size_t>(level) + 2;
            while (pos < end && input[pos] != '\0')
              put(input[pos++]);
            continue;
          }
          while (input[pos] != '\0')
            put(input[pos++]);
          return pos;
        }
      }
    }
    if (c == '`' && expr_quote == '\0') {
      if (brace_depth > 0 && nested_depth < MAX_NESTED_BACKTICKS) {
        // 補間式内の入れ子バッククォート文字列を開始する
        saved_brace_depths[nested_depth++] = brace_depth;
        brace_depth = 0;
        put(c);
        ++pos;
        continue;
      }
      if (brace_depth == 0) {
        put(c);
        ++pos;
        if (nested_depth == 0) {
          break;
        }
        brace_depth = saved_brace_depths[--nested_depth];
        continue;
      }
    }
    put(c);
    if (c == '\\') {
      ++pos;
      if (input[pos] != '\0') {
        put(input[pos]);
        ++pos;
      }
    } else if (expr_quote != '\0') {
      if (c == expr_quote) {
        expr_quote = '\0';
      }
      ++pos;
    } else if (brace_depth > 0 && (c == '\'' || c == '"')) {
      expr_quote = c;
      ++pos;
    } else if (c == '{') {
      ++brace_depth;
      ++pos;
    } else if (c == '}' && brace_depth > 0) {
      --brace_depth;
      ++pos;
    } else {
      ++pos;
    }
  }
  return pos;
}

#undef FROZENCHARS_DETAIL_LUA_NOINLINE

/// @brief Lua 用: 直前の空白を維持すべきか判定する（識別子-識別子間など）
constexpr bool lua_needs_space(char last_out, char c, bool last_was_hex_number = false) noexcept {
  auto const id_to_id    = isIdentChar(last_out) && isIdentChar(c);
  auto const id_to_q = isIdentChar(last_out) && (c == '\'' || c == '"' || c == '`');
  auto const close_to_id = isCloseChar(last_out) && isIdentChar(c);
  // `- -` → `--` (コメント化)、`1 ..` → `1..` (不正な数値リテラル) の融合を防ぐ
  auto const minus_minus = last_out == '-' && c == '-';
  auto const num_to_dot  = (last_out >= '0' && last_out <= '9') && c == '.';
  // `1.` + `..` → `1...`、`..` + `...` → `.....`、`0xA` + `..` → 16 進浮動小数点の誤認を防ぐ
  auto const dot_to_dot = last_out == '.' && c == '.';
  auto const hex_to_dot = last_was_hex_number && c == '.';
  return id_to_id || id_to_q || close_to_id || minus_minus || num_to_dot || dot_to_dot || hex_to_dot;
}

/// @brief Cypher ミニファイ用の字句解析状態
enum class minify_state : unsigned char {
  normal,        ///< 通常コード
  single_quote,  ///< シングルクォート文字列 '...'
  double_quote,  ///< ダブルクォート文字列 "..."
  backtick,      ///< バッククォート識別子 `...`
  line_comment,  ///< 行コメント // ～ 行末
  block_comment, ///< ブロックコメント /* ～ */
};

/// @brief 位置 i の '[' から始まる長括弧 `[=*[` を検出する
/// @param input 入力文字列
/// @param i 調査開始位置（'[' を指すこと）
/// @return 有効なら '=' の数（レベル）、無効なら -1
constexpr int long_bracket_level(char const *input, std::size_t i) noexcept {
  // input[i] は '[' を想定。i+1 から '=' が連続し、直後に '[' があれば長括弧開始。
  std::size_t j = i + 1;
  while (input[j] == '=') {
    ++j;
  }
  if (input[j] != '[') {
    return -1;
  }
  return static_cast<int>(j - (i + 1)); // レベル = '=' の数
}

/// @brief レベル level の長括弧閉じ `]=*]` の位置を検索する
/// @param input 入力文字列
/// @param from 検索開始位置
/// @param level 期待レベル
/// @return 閉じ位置（']' の添字）、見つからなければ npos
constexpr std::size_t find_long_bracket_close(char const *input, std::size_t from, int level) noexcept {
  for (std::size_t i = from; input[i] != '\0'; ++i) {
    if (input[i] != ']') {
      continue;
    }
    std::size_t j = i + 1;
    int k = 0;
    while (k < level && input[j] == '=') {
      ++j;
      ++k;
    }
    if (k == level && input[j] == ']') {
      return i;
    }
  }
  return static_cast<std::size_t>(-1);
}

} // namespace detail

/// @brief Lua/Luau ソースをミニファイする（コンパイル時・実行時共用）
constexpr std::size_t minify_lua(char const* input, char* output,
                                 std::size_t output_capacity,
                                 minify_lua_opt options = minify_lua_opt::none) noexcept;

/// @brief Cypher クエリをミニファイする（コンパイル時・実行時共用）
constexpr std::size_t minify_cypher(char const* input, char* output,
                                    std::size_t output_capacity) noexcept {
  if (output_capacity == 0) {
    return 0;
  }

  using detail::cypher_needs_space;
  using detail::isCloseChar;
  using detail::isIdentChar;
  using detail::minify_state;
  using detail::needs_space_before_paren;

  // 字句解析状態・出力長・空白遅延フラグ・最終出力文字の初期化
  auto state = minify_state::normal;
  std::size_t out_len = 0;
  bool pending_space = false;
  char last_out = '\0';

  // 直前の識別子トークン（'(' の直前に空白が必須なキーワード判定用）
  char last_id[16]{};
  std::size_t last_id_len = 0;

  // 出力ヘルパ: バッファ容量の範囲内で1文字書き込み、最終出力文字を記録する
  auto write_char = [&](char c) noexcept {
    if (out_len < output_capacity - 1) {
      output[out_len++] = c;
      last_out = c;
    }
  };

  // 入力を1文字ずつ走査: 現在の状態に応じて引用符内の保持・コメント除去・空白正規化を行う
  for (std::size_t i = 0; input[i] != '\0';) {
    char const c = input[i];
    char const next = input[i + 1];

    switch (state) {
    case minify_state::normal: {
      // 行コメント // またはブロックコメント /* */ の開始を検出する
      if (c == '/' && next == '/') {
        state = minify_state::line_comment;
        i += 2;
      } else if (c == '/' && next == '*') {
        state = minify_state::block_comment;
        i += 2;
      } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') {
        // 空白は遅延フラグを立ててスキップする
        pending_space = true;
        ++i;
      } else {
        // 遅延された空白を出力するか判定: 識別子-識別子間など必要な場合のみ空白を挿入する
        if (pending_space && cypher_needs_space(last_out, c, last_id, last_id_len)) {
          write_char(' ');
        }
        pending_space = false;

        // 直前の識別子トークンを記録する（'(' の直前判定用）
        if (isIdentChar(c)) {
          if (isIdentChar(last_out)) {
            if (last_id_len < sizeof(last_id)) {
              last_id[last_id_len++] = c;
            }
          } else {
            last_id[0] = c;
            last_id_len = 1;
          }
        } else {
          last_id_len = 0;
        }

        // 引用符開始を検出したら対応する状態へ遷移し、通常文字はそのまま出力する
        if (c == '\'') {
          write_char(c);
          state = minify_state::single_quote;
        } else if (c == '"') {
          write_char(c);
          state = minify_state::double_quote;
        } else if (c == '`') {
          write_char(c);
          state = minify_state::backtick;
        } else {
          write_char(c);
        }
        ++i;
      }
      break;
    }

    case minify_state::single_quote: {
      // シングルクォート文字列: エスケープシーケンスを処理しながら内容をそのまま出力する
      write_char(c);
      if (c == '\\') {
        ++i;
        if (input[i] != '\0') {
          write_char(input[i]);
          ++i;
        }
      } else if (c == '\'') {
        state = minify_state::normal;
        ++i;
      } else {
        ++i;
      }
      break;
    }

    case minify_state::double_quote: {
      // ダブルクォート文字列: エスケープシーケンスを処理しながら内容をそのまま出力する
      write_char(c);
      if (c == '\\') {
        ++i;
        if (input[i] != '\0') {
          write_char(input[i]);
          ++i;
        }
      } else if (c == '"') {
        state = minify_state::normal;
        ++i;
      } else {
        ++i;
      }
      break;
    }

    case minify_state::backtick: {
      // バッククォート識別子: `` エスケープを処理しながら内容をそのまま出力する
      write_char(c);
      if (c == '`') {
        if (next == '`') {
          write_char(next);
          i += 2;
        } else {
          state = minify_state::normal;
          ++i;
        }
      } else {
        ++i;
      }
      break;
    }

    case minify_state::line_comment: {
      // 行コメント: 行末まで読み飛ばし、改行で通常状態に戻る
      if (c == '\n' || c == '\r') {
        state = minify_state::normal;
        pending_space = true;
      }
      ++i;
      break;
    }

    case minify_state::block_comment: {
      // ブロックコメント: */ まで読み飛ばし、終了後に通常状態に戻る
      if (c == '*' && next == '/') {
        state = minify_state::normal;
        pending_space = true;
        i += 2;
      } else {
        ++i;
      }
      break;
    }
    }
  }

  // 末尾の余分なセミコロンを除去する（Cypher クエリの末尾セミコロンは省略可能）
  if (out_len > 0 && output[out_len - 1] == ';') {
    --out_len;
  }

  // 終端文字を設定して圧縮後の長さを返す
  output[out_len] = '\0';
  return out_len;
}

/**
 * @brief Cypher クエリ文字列を minify する
 *
 * 内部でバッファベースの minify_cypher を呼び出し、結果を FrozenString に詰めて返す。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_cypher(FrozenString<N> const& str) noexcept {
  auto res = FrozenString<N>{};
  auto len = minify_cypher(str.buffer.data(), res.buffer.data(), N);
  res.length = len;
  return res;
}

/**
 * @brief Cypher クエリ文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_cypher(char const (&str)[N]) noexcept {
  return minify_cypher(FrozenString{str});
}

// ─── Lua ──────────────────────────────────────────────────────────────────────

namespace detail {

  /// @brief Lua/Luau ミニファイ用の字句解析状態
enum class minify_lua_state : unsigned char {
  normal,        ///< 通常コード
  single_quote,  ///< シングルクォート文字列 '...'
  double_quote,  ///< ダブルクォート文字列 "..."
  line_comment,  ///< 行コメント -- ～ 行末（長括弧コメント/文字列は normal 内で一括処理）
  directive_line, ///< Luau 型ディレクティブ --!...（keep_directives 時のみ）
};

} // namespace detail

/**
 * @brief Lua/Luau ソースをミニファイする
 *
 * @param input 入力文字列（終端文字を含む）
 * @param output 出力バッファ
 * @param output_capacity 出力バッファの容量
 * @param options ミニファイオプション
 * @return constexpr std::size_t 圧縮後の長さ
 */
constexpr std::size_t minify_lua(char const* input, char* output,
                                 std::size_t output_capacity,
                                 minify_lua_opt options) noexcept {
  if (output_capacity == 0) {
    return 0;
  }

  using detail::find_long_bracket_close;
  using detail::isCloseChar;
  using detail::isIdentChar;
  using detail::long_bracket_level;
  using detail::lua_consume_backtick;
  using detail::lua_needs_space;
  using detail::lua_output_ends_hex_number;
  using detail::minify_lua_state;

  auto state = minify_lua_state::normal;
  std::size_t out_len = 0;
  bool pending_space = false;
  char last_out = '\0';

  // 対応する閉じ長括弧が無い `--[[` は行コメント、`[[` は通常の '[' として扱う
  // （Lua 5.2+ 準拠）。Luau の「EOF まで長コメント/文字列」セマンティクスは未対応。
  auto write_char = [&](char c) noexcept {
    if (out_len < output_capacity - 1) {
      output[out_len++] = c;
      last_out = c;
    }
  };

  for (std::size_t i = 0; input[i] != '\0';) {
    char const c = input[i];
    char const next = input[i + 1];

    switch (state) {
    case minify_lua_state::normal: {
      if (c == '-' && next == '-') {
        // 長括弧コメント --[=*[ ... ]=*] の開始を検出する
        if (input[i + 2] == '[') {
          int const level = long_bracket_level(input, i + 2);
          if (level >= 0) {
            std::size_t const close = find_long_bracket_close(input, i + 2, level);
            if (close != static_cast<std::size_t>(-1)) {
              i = close + static_cast<std::size_t>(level) + 2; // close の直後へ
              state = minify_lua_state::normal;
              pending_space = true;
              break;
            }
          }
        }
        // Luau 型ディレクティブ --!strict 等を保持する（オプション時のみ）
        if (has_flag(options, minify_lua_opt::keep_directives) && input[i + 2] == '!') {
          write_char('-');
          write_char('-');
          state = minify_lua_state::directive_line;
          i += 2;
          break;
        }
        // それ以外は行コメント -- ～ 行末
        state = minify_lua_state::line_comment;
        i += 2;
      } else if (c == '[') {
        // 長括弧文字列 [=*[ ... ]=*] の開始を検出する（内容はそのまま保持）
        int const level = long_bracket_level(input, i);
        if (level >= 0) {
          std::size_t const close = find_long_bracket_close(input, i, level);
          if (close != static_cast<std::size_t>(-1)) {
            if (pending_space && last_out == '[') {
              write_char(' ');
            }
            pending_space = false;
            for (std::size_t k = i; k <= close + static_cast<std::size_t>(level) + 1; ++k) {
              write_char(input[k]); // 開き～閉じまで verbatim 出力
            }
            i = close + static_cast<std::size_t>(level) + 2;
            state = minify_lua_state::normal;
            break;
          }
        }
        // 普通の '['（テーブル索引 t[1] 等）として通常文字を出力する
        if (pending_space && isIdentChar(last_out)) {
          write_char(' ');
        }
        pending_space = false;
        write_char(c);
        ++i;
      } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') {
        pending_space = true;
        ++i;
      } else if (c == ';') {
        // セミコロン除去（ASI 安全な範囲）:
        // Lua の ';' は文分離記号で省略可能な場合が多い。
        // 直後の実トークンが '}' ']' ')' EOF なら削除する。
        auto j = i + 1;
        auto keep = true;
        while (true) {
          while (input[j] == ' ' || input[j] == '\t' || input[j] == '\n' || input[j] == '\r' || input[j] == '\f') ++j;
          if (input[j] == '\0') { keep = false; break; }
          if (input[j] == '}' || input[j] == ']' || input[j] == ')') { keep = false; break; }
          // ラインコメント -- をスキップ
          if (input[j] == '-' && input[j + 1] == '-') {
            // 長括弧コメント --[=*[...]=] をスキップ
            if (input[j + 2] == '[') {
              int const level = long_bracket_level(input, j + 2);
              if (level >= 0) {
                std::size_t const close = find_long_bracket_close(input, j + 2, level);
                if (close != static_cast<std::size_t>(-1)) {
                  j = close + static_cast<std::size_t>(level) + 2;
                  continue;
                }
              }
            }
            // 行コメント
            j += 2;
            while (input[j] != '\0' && input[j] != '\n') ++j;
            continue;
          }
          break;
        }
        if (keep) {
          pending_space = false;
          write_char(';');
        } else {
          // セミコロン削除時: 次のトークンとの結合を防ぐため空白を要求
          pending_space = true;
        }
        ++i;
      } else {
        // 遅延された空白を出力するか判定: 識別子-識別子間など必要な場合のみ空白を挿入する
        if (pending_space && lua_needs_space(last_out, c, c == '.' && ((last_out >= 'a' && last_out <= 'f') || (last_out >= 'A' && last_out <= 'F')) && lua_output_ends_hex_number(output, out_len))) {
          write_char(' ');
        }
        pending_space = false;

        // 引用符開始を検出したら対応する状態へ遷移し、通常文字はそのまま出力する
        if (c == '`') {
          i = lua_consume_backtick(input, i, output, output_capacity, out_len, last_out);
        } else {
          if (c == '\'') {
            write_char(c);
            state = minify_lua_state::single_quote;
          } else if (c == '"') {
            write_char(c);
            state = minify_lua_state::double_quote;
          } else {
            write_char(c);
          }
          ++i;
        }
      }
      break;
    }

    case minify_lua_state::single_quote: {
      write_char(c);
      if (c == '\\') {
        ++i;
        if (input[i] != '\0') {
          write_char(input[i]);
          ++i;
        }
      } else if (c == '\'') {
        state = minify_lua_state::normal;
        ++i;
      } else {
        ++i;
      }
      break;
    }

    case minify_lua_state::double_quote: {
      write_char(c);
      if (c == '\\') {
        ++i;
        if (input[i] != '\0') {
          write_char(input[i]);
          ++i;
        }
      } else if (c == '"') {
        state = minify_lua_state::normal;
        ++i;
      } else {
        ++i;
      }
      break;
    }

    case minify_lua_state::line_comment: {
      // 行コメント: 行末まで読み飛ばし、改行で通常状態に戻る
      if (c == '\n' || c == '\r') {
        state = minify_lua_state::normal;
        pending_space = true;
      }
      ++i;
      break;
    }

    case minify_lua_state::directive_line: {
      // Luau 型ディレクティブ: --! から行末までをそのまま出力し、改行は LF に統一する
      write_char(c == '\r' ? '\n' : c);
      if (c == '\n' || c == '\r') {
        state = minify_lua_state::normal;
        pending_space = true;
      }
      ++i;
      break;
    }
    }
  }

  // 終端文字を設定して圧縮後の長さを返す（Lua では末尾 ';' は意味を持つため除去しない）
  output[out_len] = '\0';
  return out_len;
}

/**
 * @brief Lua/Luau ソース文字列を minify する
 *
 * 内部でバッファベースの minify_lua を呼び出し、結果を FrozenString に詰めて返す。
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列
 * @param options minify オプション（デフォルト: none）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_lua(FrozenString<N> const& str,
                                        minify_lua_opt options = minify_lua_opt::none) noexcept {
  auto res = FrozenString<N>{};
  auto len = minify_lua(str.buffer.data(), res.buffer.data(), N, options);
  res.length = len;
  return res;
}

/**
 * @brief Lua/Luau ソース文字列リテラルを minify する
 *
 * @tparam N 文字列長（終端文字を含む）
 * @param str 対象文字列リテラル
 * @param options minify オプション（デフォルト: none）
 * @return auto minify 後の文字列
 */
template <size_t N>
[[nodiscard]] auto consteval minify_lua(char const (&str)[N],
                                        minify_lua_opt options = minify_lua_opt::none) noexcept {
  return minify_lua(FrozenString{str}, options);
}

} // namespace frozenchars
