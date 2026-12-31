#pragma once

#include <cstddef>
#include <limits>
#include <string_view>

#include "string.hpp"
#include "string_ops.hpp"
#include "detail/char_utils.hpp"

namespace frozenchars::detail {

/**
 * @brief 文字列中の改行文字 '\n' の数を数える
 *
 * @tparam Str カウント対象の FrozenString 値
 * @return std::size_t 改行文字の数
 */
template <auto Str>
  requires is_frozen_string_v<decltype(Str)>
[[nodiscard]] consteval auto count_newlines() noexcept -> std::size_t {
  auto count = 0uz;
  for (auto i = 0uz; i < Str.length; ++i) {
    if (Str.buffer[i] == '\n') {
      ++count;
    }
  }
  return count;
}

/**
 * @brief join_lines で結合されたときの論理行数を返す
 * 末尾が '\n' で終わる行は空行として数えない
 *
 * @tparam Str カウント対象の FrozenString 値
 * @return std::size_t 論理行数
 */
template <auto Str>
  requires is_frozen_string_v<decltype(Str)>
[[nodiscard]] consteval auto count_logical_lines() noexcept -> std::size_t {
  if (Str.length == 0) {
    return 0uz;
  }
  auto count = 1uz;
  for (auto i = 0uz; i + 1 < Str.length; ++i) {
    if (Str.buffer[i] == '\n') {
      ++count;
    }
  }
  return count;
}

/**
 * @brief 行末が CRLF の場合に内容の終端位置（'\r' の位置）を返す
 */
template <size_t N>
[[nodiscard]] consteval auto line_content_end(FrozenString<N> const& str, size_t const line_start, size_t const line_end) noexcept -> size_t {
  if (line_end > line_start && line_end < str.length && str.buffer[line_end] == '\n' && str.buffer[line_end - 1] == '\r') {
    return line_end - 1;
  }
  return line_end;
}

} // namespace frozenchars::detail

namespace frozenchars {

/**
 * @brief 各行の先頭の特定の条件を満たす文字を指定個数分削除する
 * 条件を満たす文字がなくなった行についてはそれ以上削除しない
 *
 * @tparam Pred 削除対象を判定する述語
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param n 削除する文字の数 (0 の場合はすべて削除)
 * @return auto 変換文字列
 */
template <auto Pred, size_t N>
[[nodiscard]] auto consteval remove_leading_spaces_if(FrozenString<N> const& str, size_t n = 0) noexcept {
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  while (i < str.length) {
    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto spaces = 0uz;
    auto p = line_start;
    while (p < content_end && Pred(str.buffer[p]) && (n == 0 || spaces < n)) {
      ++p;
      ++spaces;
    }
    while (p < content_end) {
      res.buffer[offset++] = str.buffer[p++];
    }
    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 各行の先頭の空白を指定個数分削除する
 * 空白がなくなった行についてはそれ以上削除しない
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param n 削除する空白の数 (0 の場合はすべて削除)
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_leading_spaces(FrozenString<N> const& str, size_t n = 0) noexcept {
  return remove_leading_spaces_if<detail::is_space_char>(str, n);
}

/**
 * @brief 各行の先頭の空白を指定個数分削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_leading_spaces(char const (&str)[N], size_t n = 0) noexcept {
  return remove_leading_spaces(FrozenString{str}, n);
}

/**
 * @brief 指定されたコメント開始文字列で始まる行を削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param comment_seq コメント開始文字列 (デフォルト: "#")
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_comment_lines(FrozenString<N> const& str, std::string_view comment_seq = "#") noexcept {
  if (comment_seq.empty()) {
    return str;
  }
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  while (i < str.length) {
    auto const line_start = i;
    while (i < str.length && str.buffer[i] != '\n') {
      ++i;
    }
    auto const line_end = i;
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto const line = str.sv().substr(line_start, content_end - line_start);

    if (!line.starts_with(comment_seq)) {
      for (auto j = line_start; j < content_end; ++j) {
        res.buffer[offset++] = str.buffer[j];
      }
      if (line_end < str.length && str.buffer[line_end] == '\n') {
        if (content_end < line_end) {
          res.buffer[offset++] = '\r';
        }
        res.buffer[offset++] = '\n';
      }
    }
    if (line_end < str.length && str.buffer[line_end] == '\n') {
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 指定されたコメント開始文字列で始まる行を削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_comment_lines(char const (&str)[N], std::string_view comment_seq = "#") noexcept {
  return remove_comment_lines(FrozenString{str}, comment_seq);
}

/**
 * @brief 各行のコメント（指定されたコメント開始文字列以降）を削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param comment_seq コメント開始文字列 (デフォルト: "#")
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_comments(FrozenString<N> const& str, std::string_view comment_seq = "#") noexcept {
  if (comment_seq.empty()) {
    return str;
  }
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  auto const sv = str.sv();

  while (i < str.length) {
    auto const line_start = i;
    while (i < str.length && str.buffer[i] != '\n') {
      ++i;
    }
    auto const line_end = i;
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto const line = sv.substr(line_start, content_end - line_start);

    auto const comment_pos = line.find(comment_seq);
    if (comment_pos == std::string_view::npos) {
      // コメントなし
      for (auto j = line_start; j < content_end; ++j) {
        res.buffer[offset++] = str.buffer[j];
      }
    } else {
      // コメントあり。コメント開始文字列から行末まで削除
      for (auto j = 0uz; j < comment_pos; ++j) {
        res.buffer[offset++] = line[j];
      }
    }

    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 各行のコメント（指定されたコメント開始文字列以降）を削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_comments(char const (&str)[N], std::string_view comment_seq = "#") noexcept {
  return remove_comments(FrozenString{str}, comment_seq);
}

/**
 * @brief 各行の末尾の特定の条件を満たす文字を指定個数分削除する
 *
 * @tparam Pred 削除対象を判定する述語
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param n 削除する文字の最大数 (0 の場合はすべて削除)
 * @return auto 変換文字列
 */
template <auto Pred, size_t N>
[[nodiscard]] auto consteval remove_trailing_spaces_if(FrozenString<N> const& str, size_t n = 0) noexcept {
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  while (i < str.length) {
    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto trimmed_end = content_end;
    auto spaces = 0uz;
    while (trimmed_end > line_start && Pred(str.buffer[trimmed_end - 1]) && (n == 0 || spaces < n)) {
      --trimmed_end;
      ++spaces;
    }
    for (auto j = line_start; j < trimmed_end; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }
    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 各行の末尾の連続した半角スペースを削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param n 削除する空白の最大数 (0 の場合はすべて削除)
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_trailing_spaces(FrozenString<N> const& str, size_t n = 0) noexcept {
  return remove_trailing_spaces_if<detail::is_space_char>(str, n);
}

/**
 * @brief 各行の末尾の連続した半角スペースを削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_trailing_spaces(char const (&str)[N], size_t n = 0) noexcept {
  return remove_trailing_spaces(FrozenString{str}, n);
}

/**
 * @brief すべての行末の空白を削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval trim_trailing_spaces(FrozenString<N> const& str) noexcept {
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  while (i < str.length) {
    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto last_non_space = content_end;
    while (last_non_space > line_start && detail::is_any_whitespace(str.buffer[last_non_space - 1])) {
      --last_non_space;
    }
    for (auto j = line_start; j < last_non_space; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }
    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief すべての行末の空白を削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval trim_trailing_spaces(char const (&str)[N]) noexcept {
  return trim_trailing_spaces(FrozenString{str});
}

/**
 * @brief 指定した開始文字列から終了文字列までの範囲を繰り返し削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param start_seq 削除範囲の開始文字列
 * @param end_seq 削除範囲の終了文字列
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_range_comments(FrozenString<N> const& str, std::string_view start_seq, std::string_view end_seq) noexcept {
  if (start_seq.empty() || end_seq.empty()) {
    return str;
  }
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  auto const sv = str.sv();

  while (i < str.length) {
    auto const start_pos = sv.find(start_seq, i);
    if (start_pos == std::string_view::npos) {
      // これ以降開始シーケンスなし
      while (i < str.length) {
        res.buffer[offset++] = str.buffer[i++];
      }
      break;
    }

    // 開始シーケンスまでをコピー
    while (i < start_pos) {
      res.buffer[offset++] = str.buffer[i++];
    }

    // 終了シーケンスを探す
    auto const end_pos = sv.find(end_seq, i + start_seq.length());
    if (end_pos == std::string_view::npos) {
      // 終了シーケンスがない場合は最後まで削除
      i = str.length;
      break;
    }

    // 終了シーケンスの直後まで飛ばす
    i = end_pos + end_seq.length();
  }

  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 指定した開始文字列から終了文字列までの範囲を繰り返し削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_range_comments(char const (&str)[N], std::string_view start_seq, std::string_view end_seq) noexcept {
  return remove_range_comments(FrozenString{str}, start_seq, end_seq);
}

/**
 * @brief すべての行を結合する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param sep 行の間に入れる文字列 (デフォルト: "")
 * @return auto 結合結果
 */
template <size_t N>
[[nodiscard]] auto consteval join_lines(FrozenString<N> const& str, std::string_view sep = "") {
  constexpr auto MAX_SEP_LEN = 32uz;
  if (sep.size() > MAX_SEP_LEN) {
    FROZENCHARS_CONSTEVAL_FAIL("join_lines: separator exceeds MAX_SEP_LEN (32). Use join_lines<Sep>(str) for longer separators.");
  }
  static_assert(N <= (std::numeric_limits<size_t>::max() - 1) / (MAX_SEP_LEN + 1), "join_lines: output capacity overflows size_t");
  constexpr auto OUT_CAP = N + (N * MAX_SEP_LEN) + 1;
  auto res = FrozenString<OUT_CAP>{};
  auto offset = 0uz;
  auto i = 0uz;
  auto first_line = true;

  while (i < str.length) {
    if (!first_line) {
      for (auto const c : sep) {
        res.buffer[offset++] = c;
      }
    }

    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    for (auto j = line_start; j < content_end; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }
    i = line_end < str.length && str.buffer[line_end] == '\n' ? line_end + 1 : line_end;
    first_line = false;
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief すべての行を結合する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval join_lines(char const (&str)[N], std::string_view sep = "") {
  return join_lines(FrozenString{str}, sep);
}

/**
 * @brief 文字列の全行を FrozenString セパレータで結合する（NTTP版）
 *
 * @tparam Sep セパレータ文字列（FrozenString NTTP）
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @return auto 結合文字列
 */
template <FrozenString Sep, size_t N>
[[nodiscard]] auto consteval join_lines(FrozenString<N> const& str) noexcept {
  static_assert(N <= (std::numeric_limits<size_t>::max() - 1) / (Sep.length + 1), "join_lines: output capacity overflows size_t");
  constexpr auto OUT_CAP = N + (N * Sep.length) + 1;
  auto res = FrozenString<OUT_CAP>{};
  auto offset = 0uz;
  auto i = 0uz;
  auto first_line = true;

  while (i < str.length) {
    if (!first_line) {
      for (auto const c : Sep.sv()) {
        res.buffer[offset++] = c;
      }
    }
    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    for (auto j = line_start; j < content_end; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }
    i = line_end < str.length && str.buffer[line_end] == '\n' ? line_end + 1 : line_end;
    first_line = false;
  }

  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 文字列の全行を FrozenString セパレータで結合する（NTTP版・正確なバッファサイズ）
 *
 * @tparam Str 対象文字列（FrozenString NTTP）
 * @tparam Sep セパレータ文字列（FrozenString NTTP）
 * @return auto 結合文字列
 */
template <FrozenString Str, FrozenString Sep>
[[nodiscard]] auto consteval join_lines() noexcept {
#if defined(_MSC_VER)
  return join_lines(Str, Sep);
#else
  return shrink_to_fit<join_lines<Sep>(Str)>();
#endif
}

/**
 * @brief 文字列リテラルの全行を FrozenString セパレータで結合する（NTTP版）
 *
 * @tparam Sep セパレータ文字列（FrozenString NTTP）
 * @tparam N 文字列リテラルの長さ (終端文字'\0'を含む)
 * @param str 対象文字列リテラル
 * @return auto 結合文字列
 */
template <FrozenString Sep, size_t N>
[[nodiscard]] auto consteval join_lines(char const (&str)[N]) noexcept {
#if defined(_MSC_VER)
  return join_lines(FrozenString{str}, Sep);
#else
  return join_lines<Sep>(FrozenString{str});
#endif
}

/**
 * @brief すべての空行を削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_empty_lines(FrozenString<N> const& str) noexcept {
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  while (i < str.length) {
    auto line_start = i;
    while (i < str.length && str.buffer[i] != '\n') {
      ++i;
    }
    auto const content_end = detail::line_content_end(str, line_start, i);
    if (content_end > line_start) {
      for (auto j = line_start; j < i; ++j) {
        res.buffer[offset++] = str.buffer[j];
      }
      if (i < str.length && str.buffer[i] == '\n') {
        res.buffer[offset++] = str.buffer[i++];
      }
    } else {
      if (i < str.length && str.buffer[i] == '\n') {
        ++i;
      }
    }
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief すべての空行を削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_empty_lines(char const (&str)[N]) noexcept {
  return remove_empty_lines(FrozenString{str});
}

/**
 * @brief 先頭の空行を削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param n 削除する空行の最大数 (0 の場合は先頭の連続空行をすべて削除)
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_leading_empty_lines(FrozenString<N> const& str, size_t n = 0) noexcept {
  auto copy_from = 0uz;
  auto i = 0uz;
  auto removed = 0uz;

  while (i < str.length) {
    auto const line_start = i;
    while (i < str.length && str.buffer[i] != '\n') {
      ++i;
    }
    auto const line_end = i;
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto const is_empty_line = line_start == content_end;
    auto const can_remove = n == 0 || removed < n;

    if (!is_empty_line || !can_remove) {
      copy_from = line_start;
      break;
    }

    ++removed;
    if (i < str.length && str.buffer[i] == '\n') {
      ++i;
      copy_from = i;
    } else {
      copy_from = i;
      break;
    }
  }

  auto res = FrozenString<N>{};
  auto offset = 0uz;
  for (auto j = copy_from; j < str.length; ++j) {
    res.buffer[offset++] = str.buffer[j];
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 先頭の空行を削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_leading_empty_lines(char const (&str)[N], size_t n = 0) noexcept {
  return remove_leading_empty_lines(FrozenString{str}, n);
}

/**
 * @brief 末尾の空行を削除する
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @param n 削除する空行の最大数 (0 の場合は末尾の連続空行をすべて削除)
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval remove_trailing_empty_lines(FrozenString<N> const& str, size_t n = 0) noexcept {
  auto cut = str.length;
  auto removed = 0uz;

  while (cut > 0) {
    auto const can_remove = n == 0 || removed < n;
    if (str.buffer[cut - 1] != '\n' || !can_remove) {
      break;
    }

    auto const has_cr = cut >= 2 && str.buffer[cut - 2] == '\r';
    auto const prev_end = has_cr ? cut - 2 : cut - 1;
    // 1つ前も改行であるか、または文字列の先頭であれば、この改行は空行を形成している
    if (prev_end > 0 && str.buffer[prev_end - 1] != '\n') {
      break;
    }

    ++removed;
    cut = prev_end;
  }

  auto res = FrozenString<N>{};
  auto offset = 0uz;
  for (auto j = 0uz; j < cut; ++j) {
    res.buffer[offset++] = str.buffer[j];
  }
  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 末尾の空行を削除する（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval remove_trailing_empty_lines(char const (&str)[N], size_t n = 0) noexcept {
  return remove_trailing_empty_lines(FrozenString{str}, n);
}

/**
 * @brief 連続した空行を1行にまとめる
 *
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @return auto 変換文字列
 */
template <size_t N>
[[nodiscard]] auto consteval collapse_empty_lines(FrozenString<N> const& str) noexcept {
  auto res = FrozenString<N>{};
  auto offset = 0uz;
  auto i = 0uz;
  auto previous_line_empty = false;

  while (i < str.length) {
    auto const line_start = i;
    while (i < str.length && str.buffer[i] != '\n') {
      ++i;
    }
    auto const line_end = i;
    auto const has_newline = i < str.length && str.buffer[i] == '\n';
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    auto const is_empty_line = line_start == content_end;

    if (!is_empty_line) {
      for (auto j = line_start; j < line_end; ++j) {
        res.buffer[offset++] = str.buffer[j];
      }
      if (has_newline) {
        res.buffer[offset++] = '\n';
        ++i;
      }
      previous_line_empty = false;
      continue;
    }

    if (!previous_line_empty && has_newline) {
      if (line_end > line_start && str.buffer[line_end - 1] == '\r') {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
    }
    if (has_newline) {
      ++i;
    }
    previous_line_empty = true;
  }

  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 連続した空行を1行にまとめる（文字列リテラル版）
 */
template <size_t N>
[[nodiscard]] auto consteval collapse_empty_lines(char const (&str)[N]) noexcept {
  return collapse_empty_lines(FrozenString{str});
}

/**
 * @brief 各行の先頭に文字列を追加する
 *
 * @tparam N 文字列の長さ
 * @tparam M 接頭辞の長さ
 * @param str 対象文字列
 * @param prefix 接頭辞
 * @return auto 変換文字列
 */
template <size_t N, size_t M>
[[nodiscard]] auto consteval prefix_lines(FrozenString<N> const& str, FrozenString<M> const& prefix) noexcept {
  // 最大必要サイズの見積もり
  // 各文字が改行の場合、全文字の前にprefixが付く可能性がある
  static_assert(M < std::numeric_limits<size_t>::max() && N <= std::numeric_limits<size_t>::max() / (M + 1), "prefix_lines: output capacity overflows size_t");
  constexpr auto OUT_CAP = N + (N * M);
  auto res = FrozenString<OUT_CAP>{};
  auto offset = 0uz;
  auto i = 0uz;

  while (i < str.length) {
    // 行の開始時にprefixを追加
    for (auto const c : prefix.sv()) {
      res.buffer[offset++] = c;
    }

    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    for (auto j = line_start; j < content_end; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }
    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }

  // 文字列が改行で終わっていない場合、最後の行は処理される。
  // 末尾が改行で終わっている場合、その後に「行」があるとはみなさない。

  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 各行の先頭に文字列を追加する（文字列リテラル版）
 */
template <size_t N, size_t M>
[[nodiscard]] auto consteval prefix_lines(char const (&str)[N], char const (&prefix)[M]) noexcept {
  return prefix_lines(FrozenString{str}, FrozenString{prefix});
}

/**
 * @brief 各行の末尾に文字列を追加する
 *
 * @tparam N 文字列の長さ
 * @tparam M 接尾辞の長さ
 * @param str 対象文字列
 * @param postfix 接尾辞
 * @return auto 変換文字列
 */
template <size_t N, size_t M>
[[nodiscard]] auto consteval postfix_lines(FrozenString<N> const& str, FrozenString<M> const& postfix) noexcept {
  static_assert(M < std::numeric_limits<size_t>::max() && N <= std::numeric_limits<size_t>::max() / (M + 1), "postfix_lines: output capacity overflows size_t");
  constexpr auto OUT_CAP = N + (N * M);
  auto res = FrozenString<OUT_CAP>{};
  auto offset = 0uz;
  auto i = 0uz;

  while (i < str.length) {
    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    for (auto j = line_start; j < content_end; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }

    // 行末にpostfixを追加
    for (auto const c : postfix.sv()) {
      res.buffer[offset++] = c;
    }

    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }

  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 各行の末尾に文字列を追加する（文字列リテラル版）
 */
template <size_t N, size_t M>
[[nodiscard]] auto consteval postfix_lines(char const (&str)[N], char const (&postfix)[M]) noexcept {
  return postfix_lines(FrozenString{str}, FrozenString{postfix});
}

/**
 * @brief 各行の先頭と末尾に文字列を追加する
 *
 * @tparam N 文字列の長さ
 * @tparam M1 接頭辞の長さ
 * @tparam M2 接尾辞の長さ
 * @param str 対象文字列
 * @param prefix 接頭辞
 * @param postfix 接尾辞
 * @return auto 変換文字列
 */
template <size_t N, size_t M1, size_t M2>
[[nodiscard]] auto consteval surround_lines(FrozenString<N> const& str, FrozenString<M1> const& prefix, FrozenString<M2> const& postfix) noexcept {
  static_assert(M1 < std::numeric_limits<size_t>::max() && M2 < std::numeric_limits<size_t>::max() - M1 && N <= std::numeric_limits<size_t>::max() / (M1 + M2 + 1),
                "surround_lines: output capacity overflows size_t");
  constexpr auto OUT_CAP = N + (N * (M1 + M2));
  auto res = FrozenString<OUT_CAP>{};
  auto offset = 0uz;
  auto i = 0uz;

  while (i < str.length) {
    for (auto const c : prefix.sv()) {
      res.buffer[offset++] = c;
    }

    auto const line_start = i;
    auto line_end = i;
    while (line_end < str.length && str.buffer[line_end] != '\n') {
      ++line_end;
    }
    auto const content_end = detail::line_content_end(str, line_start, line_end);
    for (auto j = line_start; j < content_end; ++j) {
      res.buffer[offset++] = str.buffer[j];
    }

    for (auto const c : postfix.sv()) {
      res.buffer[offset++] = c;
    }

    if (line_end < str.length && str.buffer[line_end] == '\n') {
      if (content_end < line_end) {
        res.buffer[offset++] = '\r';
      }
      res.buffer[offset++] = '\n';
      i = line_end + 1;
    } else {
      i = line_end;
    }
  }

  res.buffer[offset] = '\0';
  res.length = offset;
  return res;
}

/**
 * @brief 各行の先頭と末尾に同じ文字列を追加する
 *
 * @tparam N 文字列の長さ
 * @tparam M 囲む文字列の長さ
 * @param str 対象文字列
 * @param both 前後に付ける文字列
 * @return auto 変換文字列
 */
template <size_t N, size_t M>
[[nodiscard]] auto consteval surround_lines(FrozenString<N> const& str, FrozenString<M> const& both) noexcept {
  return surround_lines(str, both, both);
}

/**
 * @brief 各行の先頭と末尾に文字列を追加する（文字列リテラル版）
 */
template <size_t N, size_t M1, size_t M2>
[[nodiscard]] auto consteval surround_lines(char const (&str)[N], char const (&prefix)[M1], char const (&postfix)[M2]) noexcept {
  return surround_lines(FrozenString{str}, FrozenString{prefix}, FrozenString{postfix});
}

/**
 * @brief 各行の先頭と末尾に同じ文字列を追加する（文字列リテラル版）
 */
template <size_t N, size_t M>
[[nodiscard]] auto consteval surround_lines(char const (&str)[N], char const (&both)[M]) noexcept {
  return surround_lines(FrozenString{str}, FrozenString{both});
}

} // namespace frozenchars
