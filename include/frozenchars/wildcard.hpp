#pragma once

#include "string.hpp"
#include "frozen_regex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace frozenchars {

namespace detail {

/**
 * @brief 再帰的マッチングの中間結果
 */
struct match_result {
  bool matched;
  size_t pos;
};

/**
 * @brief '[' に対応する ']' の位置を探す
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param pos '[' の位置
 * @return size_t ']' の位置（見つからない場合は PAT.size()）
 */
template <FrozenString PAT>
[[nodiscard]] constexpr size_t find_matching_close_bracket(size_t pos) noexcept {
  auto i = pos + 1uz;
  while (i < PAT.size() && PAT.data()[i] != ']') {
    i += (PAT.data()[i] == '\\' && i + 1 < PAT.size()) ? 2 : 1;
  }
  return i;
}

/**
 * @brief '(' に対応する ')' の位置を探す（ネスト対応）
 */
template <FrozenString PAT>
[[nodiscard]] constexpr size_t find_matching_close_paren(size_t pos) noexcept {
  auto i = pos + 1uz;
  auto depth = 1;
  while (i < PAT.size() && depth > 0) {
    if (PAT.data()[i] == '\\') { i += 2; continue; }
    if (PAT.data()[i] == '[') {
      auto const close = find_matching_close_bracket<PAT>(i);
      if (close < PAT.size()) {
        i = close + 1;
        continue;
      }
    }
    if (PAT.data()[i] == '(') ++depth;
    else if (PAT.data()[i] == ')') --depth;
    ++i;
  }
  return (depth == 0) ? i - 1 : PAT.size();
}

/**
 * @brief 文字集合用の 256bit 圧縮ビットセット（32 バイト、従来の 1/8 サイズ）
 */
template <FrozenString PAT>
struct wildcard_char_class_table {
  std::array<std::uint64_t, 4> words{};

  /**
   * @brief 文字 ch が集合に含まれるか判定する
   *
   * @param ch 判定する文字
   * @return bool 含まれるなら true
   */
  [[nodiscard]] constexpr auto operator[](unsigned char ch) const noexcept -> bool { return ((words[ch >> 6] >> (ch & 63u)) & 1ull) != 0; }

  /**
   * @brief 文字 ch の集合への所属を設定する
   *
   * @param ch 設定する文字
   * @param value 含めるなら true
   */
  constexpr auto set(unsigned char ch, bool value) noexcept -> void {
    auto const mask = std::uint64_t{1} << (ch & 63u);
    if (value) {
      words[ch >> 6] |= mask;
    } else {
      words[ch >> 6] &= ~mask;
    }
  }
};

/**
 * @brief wildcard 一般 matcher 用の事前計算メタデータ
 */
template <FrozenString PAT>
struct wildcard_plan {
private:
  static constexpr auto k_char_class_count = []() noexcept -> std::size_t {
    std::size_t count = 0;
    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] == '[' && find_matching_close_bracket<PAT>(i) < PAT.size()) {
        ++count;
      }
    }
    return count;
  }();
  static constexpr std::size_t k_char_class_storage_size = k_char_class_count > 0 ? k_char_class_count : 1uz;
  using char_class_index_t = std::conditional_t<(k_char_class_count < 255uz), std::uint8_t, std::size_t>;
  static constexpr char_class_index_t k_no_char_class = static_cast<char_class_index_t>(k_char_class_count < 255uz ? 0xFFu : PAT.size());

  /**
   * @brief パターン位置から文字クラステーブルを引くためのマップ
   */
  struct char_class_table_map {
    std::array<wildcard_char_class_table<PAT>, k_char_class_storage_size> tables{};
    std::array<char_class_index_t, PAT.size()> indices{};

    static constexpr wildcard_char_class_table<PAT> k_empty{};

    /**
     * @brief パターン位置 pos の文字クラステーブルを返す
     *
     * @param pos パターン内の位置
     * @return wildcard_char_class_table<PAT> const& 文字クラステーブル（未定義なら空）
     */
    [[nodiscard]] constexpr auto operator[](std::size_t pos) const noexcept -> wildcard_char_class_table<PAT> const& {
      auto const idx = indices[pos];
      return idx == k_no_char_class ? k_empty : tables[static_cast<std::size_t>(idx)];
    }
  };

  /**
   * @brief パターン解析で事前計算するメタデータ
   */
  struct metadata {
    std::array<size_t, PAT.size()> close_brackets{};
    std::array<size_t, PAT.size()> close_parens{};
    char_class_table_map char_class_tables{};
    std::array<size_t, PAT.size()> first_branch{};
    std::array<size_t, PAT.size()> branch_end{};
    std::array<size_t, PAT.size()> next_branch{};
    std::array<bool, PAT.size() + 1uz> has_alternatives_from{};
  };

  /**
   * @brief パターン先頭の固定接頭辞長を計算する
   *
   * @return size_t 固定接頭辞の長さ
   */
  [[nodiscard]] static consteval auto compute_fixed_prefix_length() noexcept -> size_t {
    size_t len = 0;
    while (len < PAT.size()) {
      auto const c = PAT.data()[len];
      if (c == '*' || c == '?' || c == '[' || c == '(' || c == '\\') {
        break;
      }
      ++len;
    }
    return len;
  }

  /**
   * @brief 文字クラス内の 1 トークンを読み取る
   *
   * @param i 読み取り位置
   * @param close 文字クラスの閉じ位置
   * @return std::pair<unsigned char, size_t> 文字と次の位置
   */
  [[nodiscard]] static consteval auto read_char_class_token(size_t i, size_t close) noexcept -> std::pair<unsigned char, size_t> {
    if (PAT.data()[i] == '\\' && i + 1 < close) {
      return {static_cast<unsigned char>(PAT.data()[i + 1]), i + 2};
    }
    return {static_cast<unsigned char>(PAT.data()[i]), i + 1};
  }

  /**
   * @brief パターンを解析してメタデータを構築する
   * @return metadata 括弧対応・文字クラス・分岐情報・固定接頭辞長を含む解析結果
   */
  [[nodiscard]] static consteval auto make_metadata() noexcept -> metadata {
    auto data = metadata{};

    for (auto& pos : data.close_brackets) {
      pos = PAT.size();
    }
    for (auto& pos : data.close_parens) {
      pos = PAT.size();
    }
    for (auto& pos : data.first_branch) {
      pos = PAT.size();
    }
    for (auto& pos : data.branch_end) {
      pos = PAT.size();
    }
    for (auto& pos : data.next_branch) {
      pos = PAT.size();
    }

    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] == '[') {
        data.close_brackets[i] = find_matching_close_bracket<PAT>(i);
      }
      if (PAT.data()[i] == '(') {
        data.close_parens[i] = find_matching_close_paren<PAT>(i);
      }
    }

    data.has_alternatives_from[PAT.size()] = false;
    for (auto i = PAT.size(); i > 0; --i) {
      auto const idx = i - 1;
      data.has_alternatives_from[idx] = (PAT.data()[idx] == '(' && data.close_parens[idx] < PAT.size()) || data.has_alternatives_from[i];
    }

    data.char_class_tables.indices.fill(k_no_char_class);
    auto next_class_idx = 0uz;
    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] != '[') {
        continue;
      }

      auto const close = data.close_brackets[i];
      if (close >= PAT.size()) {
        continue;
      }

      data.char_class_tables.indices[i] = static_cast<char_class_index_t>(next_class_idx);
      auto& table = data.char_class_tables.tables[next_class_idx++];

      auto negated = false;
      auto si = i + 1uz;
      if (si < close && PAT.data()[si] == '!') {
        negated = true;
        ++si;
      }

      if (negated) {
        table.words.fill(~std::uint64_t{0});
      }

      for (auto j = si; j < close;) {
        auto const [lc, next_j] = read_char_class_token(j, close);
        auto const is_range_token = PAT.data()[j] != '\\' && lc == static_cast<unsigned char>('-') && j != si && next_j < close;

        if (next_j < close && PAT.data()[next_j] == '-' && !is_range_token) {
          auto const dash_i = next_j;
          if (dash_i + 1 < close) {
            auto const [rc, after_range] = read_char_class_token(dash_i + 1, close);
            if (lc <= rc) {
              for (auto ch = static_cast<size_t>(lc); ch <= static_cast<size_t>(rc); ++ch) {
                table.set(static_cast<unsigned char>(ch), !negated);
                if (ch == static_cast<size_t>(rc)) {
                  break;
                }
              }
            }
            j = after_range;
            continue;
          }
        }

        table.set(lc, !negated);
        j = next_j;
      }
    }

    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] != '(') {
        continue;
      }

      auto const close = data.close_parens[i];
      if (close >= PAT.size()) {
        continue;
      }

      data.first_branch[i] = i + 1;

      auto branch_start = i + 1uz;
      auto depth = 0;

      for (auto j = branch_start; j < close; ++j) {
        auto const bc = PAT.data()[j];
        if (bc == '\\') {
          ++j;
          continue;
        }
        if (bc == '[') {
          auto const close_bracket = find_matching_close_bracket<PAT>(j);
          if (close_bracket < PAT.size()) {
            j = close_bracket;
            continue;
          }
        }
        if (bc == '(') {
          ++depth;
          continue;
        }
        if (bc == ')') {
          --depth;
          continue;
        }
        if (bc == '|' && depth == 0) {
          data.branch_end[branch_start] = j;
          data.next_branch[branch_start] = j + 1;
          branch_start = j + 1;
        }
      }

      data.branch_end[branch_start] = close;
      data.next_branch[branch_start] = PAT.size();
    }

    return data;
  }

  static constexpr auto data = make_metadata();  // 事前計算済みメタデータ

public:
  /** @brief 分岐が存在しないことを示すセンチネル値（PAT.size()） */
  static constexpr auto NO_BRANCH = PAT.size();
  static constexpr auto close_brackets = data.close_brackets;
  static constexpr auto close_parens = data.close_parens;
  static constexpr auto char_class_tables = data.char_class_tables;
  static constexpr auto first_branch = data.first_branch;
  static constexpr auto branch_end = data.branch_end;
  static constexpr auto next_branch = data.next_branch;
  static constexpr auto has_alternatives_from = data.has_alternatives_from;
  static constexpr auto fixed_prefix_length = compute_fixed_prefix_length();
};

/**
 * @brief frozen_regex 委譲時の展開文字列数上限
 * @details GCC / Clang / MSVC の既定 constexpr 上限内で列挙できる値に抑え、
 *          超過分は O(パターン長) のネイティブマッチャへフォールバックする。
 */
inline constexpr size_t WILDCARD_REGEX_MAX_STRINGS = 128;

/**
 * @brief frozen_regex へ委譲した場合の展開文字列数を上限付きで数えるヘルパ
 *
 * 構文自体は wildcard_to_regex_helper::can_delegate で検証済みであることを前提とし、
 * 上限を超えた分は上限 + 1 で飽和させてオーバーフローを防ぐ。
 * 非委譲パターンでは評価しないため、static constexpr メンバではなく関数として提供する。
 */
template <FrozenString PAT>
struct wildcard_regex_expansion_counter {
  static constexpr size_t LIMIT = WILDCARD_REGEX_MAX_STRINGS;
  static constexpr size_t OVERFLOW_SENTINEL = LIMIT + 1uz;

  /**
   * @brief 展開文字列数の走査結果（位置と件数）
   */
  struct counted {
    size_t pos;
    size_t count;
  };

  /**
   * @brief 展開文字列数を乗算し上限で飽和させる
   *
   * @param a 左辺の件数
   * @param b 右辺の件数
   * @return size_t 乗算結果（上限超過時は OVERFLOW_SENTINEL）
   */
  [[nodiscard]] static constexpr size_t multiply(size_t a, size_t b) noexcept {
    if (a == 0 || b == 0)
      return 0;
    return a > LIMIT || b > LIMIT || a > LIMIT / b ? OVERFLOW_SENTINEL : a * b;
  }

  /**
   * @brief 展開文字列数を加算し上限で飽和させる
   *
   * @param a 左辺の件数
   * @param b 右辺の件数
   * @return size_t 加算結果（上限超過時は OVERFLOW_SENTINEL）
   */
  [[nodiscard]] static constexpr size_t add(size_t a, size_t b) noexcept { return a > LIMIT || b > LIMIT - a ? OVERFLOW_SENTINEL : a + b; }

  /**
   * @brief 文字クラス内の 1 文字を読み取る
   *
   * @param pos 読み取り位置
   * @param close 文字クラスの閉じ位置
   * @return std::pair<unsigned char, size_t> 文字と次の位置
   */
  [[nodiscard]] static consteval std::pair<unsigned char, size_t> read_class_char(size_t pos, size_t close) noexcept {
    if (PAT.data()[pos] == '\\' && pos + 1 < close) {
      return {static_cast<unsigned char>(PAT.data()[pos + 1]), pos + 2};
    }
    return {static_cast<unsigned char>(PAT.data()[pos]), pos + 1};
  }

  /**
   * @brief 文字クラスが展開する文字列数を数える
   *
   * @param pos 文字クラスの開始位置
   * @return counted 終了位置と件数
   */
  [[nodiscard]] static consteval counted count_class(size_t pos) noexcept {
    auto const close = find_matching_close_bracket<PAT>(pos);
    if (close >= PAT.size() || close == pos + 1uz) {
      return {close + 1uz, OVERFLOW_SENTINEL};
    }
    auto total = 0uz;
    for (auto j = pos + 1uz; j < close;) {
      auto const [c1, next] = read_class_char(j, close);
      if (next + 1uz < close && PAT.data()[next] == '-') {
        auto const [c2, after_range] = read_class_char(next + 1uz, close);
        if (c1 <= c2) {
          total = add(total, static_cast<size_t>(c2) - static_cast<size_t>(c1) + 1uz);
        } else {
          total = OVERFLOW_SENTINEL;
        }
        j = after_range;
      } else {
        total = add(total, 1uz);
        j = next;
      }
    }
    return {close + 1uz, total};
  }

  /**
   * @brief 連結部分が展開する文字列数を数える
   *
   * @param pos 連結部分の開始位置
   * @return counted 終了位置と件数
   */
  [[nodiscard]] static consteval counted count_concat(size_t pos) noexcept {
    auto total = 1uz;
    while (pos < PAT.size()) {
      auto const c = PAT.data()[pos];
      if (c == '|' || c == ')')
        break;
      auto count = 1uz;
      if (c == '[') {
        auto const cls = count_class(pos);
        count = cls.count;
        pos = cls.pos;
      } else if (c == '(') {
        auto const inner = count_alt(pos + 1uz);
        count = inner.count;
        pos = inner.pos + 1uz;
      } else if (c == '\\') {
        pos += 2uz;
      } else {
        ++pos;
      }
      total = multiply(total, count);
    }
    return {pos, total};
  }

  /**
   * @brief 選択（alternation）が展開する文字列数を数える
   *
   * @param pos 選択部分の開始位置
   * @return counted 終了位置と件数
   */
  [[nodiscard]] static consteval counted count_alt(size_t pos) noexcept {
    auto total = 0uz;
    for (;;) {
      auto const part = count_concat(pos);
      total = add(total, part.count);
      pos = part.pos;
      if (pos >= PAT.size() || PAT.data()[pos] != '|')
        break;
      ++pos;
    }
    return {pos, total};
  }
};

/**
 * @brief wildcard パターンを frozen_regex に委譲するためのヘルパ
 *
 * パターンに * や ? が含まれず、かつ frozen_regex で扱える構文のみで構成され、
 * 展開文字列数が上限以内の場合に can_delegate == true となる。
 * その場合 regex_pattern は frozen_regex にそのまま渡せる文字列を保持する。
 */
template <FrozenString PAT>
struct wildcard_to_regex_helper {
  static constexpr bool can_delegate = []() consteval {
    if (PAT.empty()) return false;
    int paren_depth = 0;
    for (auto i = 0uz; i < PAT.size(); ++i) {
      auto const c = PAT.data()[i];
      if (c == '*' || c == '?') return false;
      if (c == '\\') {
        if (i + 1 >= PAT.size()) return false;
        auto const n = PAT.data()[i + 1];
        switch (n) {
          case '\\': case '.': case '[': case ']':
          case '(': case ')': case '|': case '-': case '^':
            ++i; break;
          default: return false;
        }
        continue;
      }
      if (c == '[') {
        auto close = find_matching_close_bracket<PAT>(i);
        if (close >= PAT.size()) return false;
        // 空クラスは frozen_regex ではエラー
        if (close == i + 1)
          return false;
        // 否定クラスは frozen_regex が DotChars (英数字+_) に対する補集合を取るため委譲不可
        if (i + 1 < PAT.size() && (PAT.data()[i + 1] == '!' || PAT.data()[i + 1] == '^')) return false;
        // 先頭/末尾の '-' はネイティブ経路と frozen_regex で解釈が異なる
        if (PAT.data()[i + 1] == '-' || PAT.data()[close - 1] == '-')
          return false;
        // クラス内のエスケープとレンジを frozen_regex が解釈できるか検証する
        auto j = i + 1;
        while (j < close) {
          auto const read_class_char = [&](char& out) -> bool {
            if (PAT.data()[j] == '\\') {
              if (j + 1 >= close)
                return false;
              auto const esc = PAT.data()[j + 1];
              switch (esc) {
              case '\\':
              case '.':
              case '[':
              case ']':
              case '(':
              case ')':
              case '|':
              case '-':
              case '^':
                break;
              default:
                return false;
              }
              out = esc;
              j += 2;
              return true;
            }
            out = PAT.data()[j];
            ++j;
            return true;
          };
          auto const is_unescaped_dash = PAT.data()[j] == '-';
          char c1 = '\0';
          if (!read_class_char(c1))
            return false;
          if (j < close && PAT.data()[j] == '-') {
            if (is_unescaped_dash)
              return false;
            ++j;
            if (j >= close)
              return false;
            char c2 = '\0';
            if (!read_class_char(c2) || static_cast<unsigned char>(c1) > static_cast<unsigned char>(c2) || c1 > c2)
              return false;
          }
        }
        i = close;
        continue;
      }
      // 空の代替（() / (|a) / (a|) / (a||b)）は frozen_regex でエラーになる
      if (c == '(' && i + 1 < PAT.size() && (PAT.data()[i + 1] == ')' || PAT.data()[i + 1] == '|'))
        return false;
      if (c == '|' && (i + 1 >= PAT.size() || PAT.data()[i + 1] == ')' || PAT.data()[i + 1] == '|'))
        return false;
      // frozen_regex がメタ文字として解釈する（またはエラーにする）文字はリテラルとして委譲できない
      if (c == '.' || c == '{' || c == '}' || c == '+' || c == '^' || c == '$') return false;
      if (c == '(') ++paren_depth;
      if (c == ')') {
        if (paren_depth == 0) return false;
        --paren_depth;
      }
      if (c == '|' && paren_depth == 0) return false;
    }
    return paren_depth == 0 && wildcard_regex_expansion_counter<PAT>::count_alt(0).count <= WILDCARD_REGEX_MAX_STRINGS;
  }();

  /** @brief frozen_regex に渡すパターン */
  static constexpr FrozenString<PAT.size() + 1> regex_pattern = []() consteval {
    FrozenString<PAT.size() + 1> fs;
    fs.length = PAT.size();
    for (auto i = 0uz; i < PAT.size(); ++i) {
      fs.buffer[i] = PAT.data()[i];
    }
    fs.buffer[PAT.size()] = '\0';
    return fs;
  }();
};

/**
 * @brief パターンに指数バックトラック抑止用メモ化が必要か
 *
 * `*` が 2 個以上、または `*` と `(` 分岐を併せ持つ場合のみ同じ (ti, pi) 状態を
 * 再訪し得る。単一 `*` かつ `(` なしのパターンは各候補位置を最大 1 回しか試さないため
 * メモ化不要。
 */
template <FrozenString PAT>
inline constexpr bool wildcard_needs_memo_v = []() consteval {
  auto star_count = 0uz;
  auto has_paren = false;
  auto paren_count = 0uz;
  for (auto i = 0uz; i < PAT.size(); ++i) {
    auto const c = PAT.data()[i];
    if (c == '\\' && i + 1 < PAT.size()) {
      ++i;
      continue;
    }
    if (c == '[') {
      auto const close = find_matching_close_bracket<PAT>(i);
      if (close < PAT.size()) {
        i = close;
        continue;
      }
    }
    if (c == '*') {
      ++star_count;
      while (i + 1 < PAT.size() && PAT.data()[i + 1] == '*') {
        ++i;
      }
    } else if (c == '(') {
      if (find_matching_close_paren<PAT>(i) < PAT.size()) {
        has_paren = true;
        ++paren_count;
      }
    }
  }
  return star_count >= 2 || (star_count >= 1 && has_paren) || paren_count >= 2;
}();

/**
 * @brief 完全一致モード（partial == false）用の 1bit/状態 失敗ビットセットメモ
 *
 * 完全一致では成功時に即座に返却するため失敗状態の 1bit だけ記録すれば足りる。
 * wildcard_memo（uint32_t 配列）と比べてスタック使用量・ゼロ初期化コストを 1/32 に抑える。
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 */
template <FrozenString PAT>
struct wildcard_fail_bitset {
  static constexpr size_t k_stride = PAT.size() + 1uz;
  static constexpr size_t k_text_cap = (2048uz / k_stride) > 64uz ? 2048uz / k_stride : 64uz;
  static constexpr size_t k_word_count = (k_stride * k_text_cap + 63uz) / 64uz;
  size_t target_pi_end = PAT.size();
  std::array<std::uint64_t, k_word_count> failed_bits{};

  /**
   * @brief ビットセットのインデックスを計算する
   *
   * @param ti テキスト位置
   * @param pi パターン位置
   * @return size_t ビットインデックス
   */
  [[nodiscard]] constexpr auto index(size_t ti, size_t pi) const noexcept -> size_t { return ti * k_stride + pi; }

  /**
   * @brief 状態に対応する失敗結果を取得する
   *
   * @param ti テキスト位置
   * @param pi パターン位置
   * @param pi_end パターン範囲の終端
   * @return std::optional<match_result> 失敗が記録済みなら失敗結果
   */
  [[nodiscard]] constexpr auto get(size_t ti, size_t pi, size_t pi_end) const noexcept -> std::optional<match_result> {
    if (pi_end != target_pi_end || ti >= k_text_cap) {
      return std::nullopt;
    }
    auto const idx = index(ti, pi);
    if ((failed_bits[idx >> 6] & (std::uint64_t{1} << (idx & 63uz))) != 0) {
      return match_result{false, ti};
    }
    return std::nullopt;
  }

  /**
   * @brief 失敗した状態を記録する
   *
   * @param ti テキスト位置
   * @param pi パターン位置
   * @param pi_end パターン範囲の終端
   * @param result 記録するマッチ結果
   */
  constexpr void store(size_t ti, size_t pi, size_t pi_end, match_result result) noexcept {
    if (result.matched || pi_end != target_pi_end || ti >= k_text_cap) {
      return;
    }
    auto const idx = index(ti, pi);
    failed_bits[idx >> 6] |= std::uint64_t{1} << (idx & 63uz);
  }
};

/**
 * @brief バックトレッキングの成功・失敗状態を記録するメモ
 *
 * `*` の後ろに `?` / `[` / `(` / `\` が続くパターンでは、素朴なバックトレッキングは
 * `*` の個数に対して指数的に増える。このメモは (テキスト位置, パターン位置) の
 * 結果を記録し、同じ状態の再計算を省略する（メモ化により O(text × pattern) に収まる）。
 *
 * 記録対象は呼び出し時のパターン範囲（pi_end == target_pi_end）に限定し、テキスト長も上限を設ける。
 * 上限を超えた状態はメモ化しない（正確性は保たれる）。
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 */
template <FrozenString PAT>
struct wildcard_memo {
  /// パターン位置（+ 終端）の数
  static constexpr size_t k_stride = PAT.size() + 1uz;
  /// メモ化するテキスト位置の上限
  static constexpr size_t k_text_cap = (2048uz / k_stride) > 64uz ? 2048uz / k_stride : 64uz;
  static constexpr std::uint32_t k_unknown = 0u;
  static constexpr std::uint32_t k_failed = 1u;
  static constexpr std::uint32_t k_success_bias = 2u;
  static constexpr size_t k_max_pos = static_cast<size_t>(std::numeric_limits<std::uint32_t>::max()) - k_success_bias;
  /// メモ化対象のパターン範囲の終端（wildcard_match_top で設定する）
  size_t target_pi_end = PAT.size();
  /// 0 = 未計算, 1 = 失敗, 2 以上 = 成功時の終了位置 + 2
  std::array<std::uint32_t, k_stride * k_text_cap> states{};

  /**
   * @brief メモリインデックスを計算する
   *
   * @param ti テキスト位置
   * @param pi パターン位置
   * @return size_t メモリインデックス
   */
  [[nodiscard]] constexpr auto index(size_t ti, size_t pi) const noexcept -> size_t { return ti * k_stride + pi; }

  /**
   * @brief 状態に対応する記録済みの結果を取得する
   * @param ti テキスト位置
   * @param pi パターン位置
   * @param pi_end パターン範囲の終端（target_pi_end 以外では記録しない）
   * @return 記録済みなら結果。未計算または記録対象外なら nullopt
   */
  [[nodiscard]] constexpr auto get(size_t ti, size_t pi, size_t pi_end) const noexcept -> std::optional<match_result> {
    if (pi_end != target_pi_end || ti >= k_text_cap) {
      return std::nullopt;
    }
    auto const value = states[index(ti, pi)];
    if (value == k_unknown) {
      return std::nullopt;
    }
    if (value == k_failed) {
      return match_result{false, ti};
    }
    return match_result{true, static_cast<size_t>(value - k_success_bias)};
  }

  /**
   * @brief 状態に対応する結果を記録する
   */
  constexpr void store(size_t ti, size_t pi, size_t pi_end, match_result result) noexcept {
    if (pi_end != target_pi_end || ti >= k_text_cap) {
      return;
    }
    if (result.matched) {
      if (result.pos <= k_max_pos) {
        states[index(ti, pi)] = static_cast<std::uint32_t>(result.pos + k_success_bias);
      }
    } else {
      states[index(ti, pi)] = k_failed;
    }
  }
};

/**
 * @brief グループ分岐の後続パターンを引き継ぐ継続スタック
 */
struct match_continuation {
  size_t pi;
  size_t pi_end;
  match_continuation const* next;
};

/**
 * @brief パターン範囲に対して再帰的ワイルドカードマッチングを実行する（メモなし）
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @param ti テキスト内の現在位置
 * @param pi パターン内の開始位置
 * @param pi_end パターン内の終了位置（この範囲をマッチングに使う）
 * @param partial 途中までFuelするモードか
 * @param memo 失敗状態のメモ（nullptr なら記録しない）
 * @return match_result1
 */
template <FrozenString PAT, typename Memo>
[[nodiscard]] constexpr match_result wildcard_match_uncached(std::string_view text, size_t ti, size_t pi, size_t pi_end, bool partial, Memo* memo, size_t match_start = 0,
                                                             match_continuation const* cont = nullptr) noexcept {
  for (;;) {
    while (pi < pi_end) {
      auto c = PAT.data()[pi];

      // Escape: match next char literally
      if (c == '\\') {
        if (pi + 1 >= pi_end)
          return {false, ti};
        ++pi;
        if (ti >= text.size() || text[ti] != PAT.data()[pi])
          return {false, ti};
        ++ti;
        ++pi;
        continue;
      }

      // Star: match any sequence (including empty)
      if (c == '*') {
        while (pi < pi_end && PAT.data()[pi] == '*')
          ++pi;

        // Fast path: no remaining pattern after * — always matches.
        if (pi == pi_end) {
          if (cont != nullptr) {
            auto const next = cont;
            auto const remain_has_alternatives = wildcard_plan<PAT>::has_alternatives_from[pi];
            auto best_found = false;
            auto best_pos = 0uz;
            for (auto i = ti; i <= text.size(); ++i) {
              if (partial && best_found && i >= best_pos)
                break;
              auto const next_match_start = (partial && ti == match_start && i > ti) ? i : match_start;
              auto const child_memo = next_match_start == match_start ? memo : nullptr;
              auto r = wildcard_match_impl<PAT>(text, i, next->pi, next->pi_end, partial, child_memo, next_match_start, next->next);
              if (!r.matched)
                continue;
              if (partial && ti == match_start && i > ti && r.pos == i)
                continue;
              if (partial && ti == match_start && r.pos == match_start)
                continue;
              if (!partial || !remain_has_alternatives)
                return r;
              if (!best_found || r.pos < best_pos) {
                best_found = true;
                best_pos = r.pos;
              }
            }
            if (partial && best_found)
              return {true, best_pos};
            return {false, ti};
          }
          if (partial)
            return {true, ti};
          return {true, text.size()};
        }

        // Fast path: if the remaining pattern starts with a literal chunk,
        // use std::string_view::find() to skip non-matching text positions.
        // libstdc++'s find() is SIMD-optimized, making this much faster than
        // backtracking character by character through long strings.
        auto lit_start = pi;
        auto lit_end = pi;
        while (lit_end < pi_end && PAT.data()[lit_end] != '*' && PAT.data()[lit_end] != '?' && PAT.data()[lit_end] != '[' && PAT.data()[lit_end] != '(' && PAT.data()[lit_end] != '\\') {
          ++lit_end;
        }

        auto const remain_has_alternatives = wildcard_plan<PAT>::has_alternatives_from[pi];
        if (lit_start < lit_end) {
          auto lit_sv = std::string_view{PAT.data() + lit_start, lit_end - lit_start};
          auto best_found = false;
          auto best_pos = 0uz;
          for (auto found = text.find(lit_sv, ti); found != std::string_view::npos; found = text.find(lit_sv, found + 1)) {
            if (partial && best_found && found + lit_sv.size() >= best_pos)
              break;
            auto r = wildcard_match_impl<PAT>(text, found + lit_sv.size(), lit_end, pi_end, partial, memo, match_start, cont);
            if (!r.matched)
              continue;
            if (!partial || !remain_has_alternatives)
              return r;
            if (!best_found || r.pos < best_pos) {
              best_found = true;
              best_pos = r.pos;
            }
          }
          if (partial && best_found)
            return {true, best_pos};
          return {false, ti};
        }

        // Fallback: full backtracking for complex cases (? [ ( \ after *)
        auto best_found = false;
        auto best_pos = 0uz;
        for (auto i = ti; i <= text.size(); ++i) {
          if (partial && best_found && i >= best_pos)
            break;
          auto const next_match_start = (partial && ti == match_start && i > ti) ? i : match_start;
          auto const child_memo = next_match_start == match_start ? memo : nullptr;
          auto r = wildcard_match_impl<PAT>(text, i, pi, pi_end, partial, child_memo, next_match_start, cont);
          if (!r.matched)
            continue;
          if (partial && ti == match_start && i > ti && r.pos == i)
            continue;
          if (partial && ti == match_start && r.pos == match_start)
            continue;
          if (!partial || !remain_has_alternatives)
            return r;
          if (!best_found || r.pos < best_pos) {
            best_found = true;
            best_pos = r.pos;
          }
        }
        if (partial && best_found)
          return {true, best_pos};
        return {false, ti};
      }

      // Question: match any single character
      if (c == '?') {
        if (ti >= text.size())
          return {false, ti};
        ++ti;
        ++pi;
        continue;
      }

      // Set: [abc], [!abc], [a-z], [-abc], [abc-], [a\\-z]
      if (c == '[') {
        auto const close = wildcard_plan<PAT>::close_brackets[pi];
        if (close < pi_end) {
          if (ti >= text.size())
            return {false, ti};
          auto const tc = static_cast<unsigned char>(text[ti]);
          auto const in_set = wildcard_plan<PAT>::char_class_tables[pi][tc];
          if (!in_set)
            return {false, ti};

          ++ti;
          pi = close + 1;
          continue;
        }
        // Not a valid set; fall through to literal match for '['
      }

      // Alternative: (branch1|branch2|...)
      if (c == '(') {
        auto const close = wildcard_plan<PAT>::close_parens[pi];
        if (close < pi_end) {
          auto const after_alt = close + 1uz;
          auto const suffix = match_continuation{after_alt, pi_end, cont};
          auto const* const suffix_cont = after_alt < pi_end ? &suffix : cont;

          auto best_pos = ti;
          auto found = false;
          auto best_nonempty = false;
          auto const consider = [&](size_t pos) {
            auto const nonempty = pos > match_start;
            if (!found || (nonempty && !best_nonempty) || (nonempty == best_nonempty && pos < best_pos)) {
              best_pos = pos;
              found = true;
              best_nonempty = nonempty;
            }
          };
          for (auto branch = wildcard_plan<PAT>::first_branch[pi]; branch != wildcard_plan<PAT>::NO_BRANCH; branch = wildcard_plan<PAT>::next_branch[branch]) {
            auto const branch_end = wildcard_plan<PAT>::branch_end[branch];
            auto const br = wildcard_match_impl<PAT>(text, ti, branch, branch_end, partial, memo, match_start, suffix_cont);
            if (!br.matched)
              continue;
            if (!partial)
              return br;
            consider(br.pos);
          }
          if (partial && found)
            return {true, best_pos};
          return {false, ti};
        }
        // Not a valid alternative; fall through to literal match for '('
      }

      // Literal character
      if (ti >= text.size() || text[ti] != c)
        return {false, ti};
      ++ti;
      ++pi;
    }

    if (cont != nullptr) {
      auto const next = cont;
      if (memo != nullptr && next->next == nullptr) {
        return wildcard_match_impl<PAT>(text, ti, next->pi, next->pi_end, partial, memo, match_start, nullptr);
      }
      pi = next->pi;
      pi_end = next->pi_end;
      cont = next->next;
      continue;
    }
    break;
  }

  if (partial) return {true, ti};
  return {ti == text.size(), ti};
}

/**
 * @brief パターン範囲に対して再帰的ワイルドカードマッチングを実行する
 *
 * 対応構文:
 * - `*` : 任意の文字列（空文字列を含む）
 * - `?` : 任意の1文字
 * - `\\` : エスケープ（次の文字をリテラルとして扱う）
 * - `[abc]` : セット内の任意の1文字
 * - `[!abc]` : セット外の任意の1文字
 * - `(ab|cd)` : alternatives（このうちいずれかにマッチ）
 *
 * memo が渡された場合、計算済みの (ti, pi) の結果を記録して再計算を省略する。
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @param ti テキスト内の現在位置
 * @param pi パターン内の開始位置
 * @param pi_end パターン内の終了位置（この範囲をマッチングに使う）
 * @param partial 途中までFuelするモードか
 * @param memo 失敗状態のメモ（nullptr なら記録しない）
 * @return match_result1
 */
template <FrozenString PAT, typename Memo = wildcard_memo<PAT>>
[[nodiscard]] constexpr match_result wildcard_match_impl(std::string_view text, size_t ti, size_t pi, size_t pi_end, bool partial = false, Memo* memo = nullptr, size_t match_start = 0,
                                                         match_continuation const* cont = nullptr) noexcept {
  auto const use_memo = memo != nullptr && cont == nullptr;
  if (use_memo) {
    if (auto const cached = memo->get(ti, pi, pi_end)) {
      return *cached;
    }
  }
  auto const result = wildcard_match_uncached<PAT>(text, ti, pi, pi_end, partial, memo, match_start, cont);
  if (use_memo) {
    memo->store(ti, pi, pi_end, result);
  }
  return result;
}

/**
 * @brief トップレベルのマッチングを実行し、指数バックトラックの恐れがある場合のみメモを確保する
 */
template <FrozenString PAT, bool Partial = false>
[[nodiscard]] constexpr match_result wildcard_match_top(std::string_view text, size_t ti, size_t pi, size_t pi_end, size_t match_start) noexcept {
  if constexpr (wildcard_needs_memo_v<PAT>) {
    if constexpr (Partial) {
      auto memo = wildcard_memo<PAT>{};
      memo.target_pi_end = pi_end;
      return wildcard_match_impl<PAT>(text, ti, pi, pi_end, true, &memo, match_start);
    } else {
      auto memo = wildcard_fail_bitset<PAT>{};
      memo.target_pi_end = pi_end;
      return wildcard_match_impl<PAT>(text, ti, pi, pi_end, false, &memo, match_start);
    }
  } else {
    return wildcard_match_impl<PAT>(text, ti, pi, pi_end, Partial, static_cast<wildcard_fail_bitset<PAT>*>(nullptr), match_start);
  }
}

/**
 * @brief 単純 glob (`*`, `?`, リテラルのみ) を貪欲にマッチングする
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @return bool マッチした場合 true
 */
template <FrozenString PAT>
[[nodiscard]] constexpr bool wildcard_match_simple_glob(std::string_view text) noexcept {
  constexpr auto min_len = []() consteval {
    auto n = 0uz;
    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] != '*') {
        ++n;
      }
    }
    return n;
  }();
  constexpr auto has_star = min_len != PAT.size();

  if (text.size() < min_len) {
    return false;
  }

  if constexpr (!has_star) {
    if (text.size() != PAT.size()) {
      return false;
    }
    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] != '?' && PAT.data()[i] != text[i]) {
        return false;
      }
    }
    return true;
  }

  // 固定プレフィックス・サフィックスの O(1) 早期リジェクト
  constexpr auto pref_len = []() consteval {
    auto i = 0uz;
    while (i < PAT.size() && PAT.data()[i] != '*' && PAT.data()[i] != '?') {
      ++i;
    }
    return i;
  }();
  constexpr auto suff_start = []() consteval {
    auto i = PAT.size();
    while (i > pref_len && PAT.data()[i - 1] != '*' && PAT.data()[i - 1] != '?') {
      --i;
    }
    return i;
  }();
  constexpr auto suff_len = PAT.size() - suff_start;

  if constexpr (pref_len > 0) {
    if (!text.starts_with(std::string_view{PAT.data(), pref_len})) {
      return false;
    }
  }
  if constexpr (suff_len > 0) {
    if (!text.ends_with(std::string_view{PAT.data() + suff_start, suff_len})) {
      return false;
    }
  }

  constexpr auto middle_only_stars = []() consteval {
    for (auto i = pref_len; i < suff_start; ++i) {
      if (PAT.data()[i] != '*') {
        return false;
      }
    }
    return true;
  }();
  if constexpr (middle_only_stars) {
    return true;
  }

  auto const middle = text.substr(pref_len, text.size() - pref_len - suff_len);
  auto ti = 0uz;
  auto pi = pref_len;
  auto star_pi = std::string_view::npos;
  auto star_lit_end = 0uz;
  auto retry_ti = 0uz;

  while (ti < middle.size()) {
    if (pi < suff_start) {
      auto const c = PAT.data()[pi];
      if (c == '*') {
        while (pi < suff_start && PAT.data()[pi] == '*') {
          ++pi;
        }
        if (pi == suff_start) {
          return true;
        }
        auto lit_end = pi;
        while (lit_end < suff_start && PAT.data()[lit_end] != '*' && PAT.data()[lit_end] != '?') {
          ++lit_end;
        }
        star_pi = pi;
        star_lit_end = lit_end;
        if (lit_end > pi) {
          auto const lit = std::string_view{PAT.data() + pi, lit_end - pi};
          auto const found = middle.find(lit, ti);
          if (found == std::string_view::npos) {
            return false;
          }
          retry_ti = found;
          ti = found + lit.size();
          pi = lit_end;
          continue;
        }
        retry_ti = ti;
        continue;
      }
      if (c == '?' || c == middle[ti]) {
        ++ti;
        ++pi;
        continue;
      }
    }

    if (star_pi != std::string_view::npos) {
      if (star_lit_end > star_pi) {
        auto const lit = std::string_view{PAT.data() + star_pi, star_lit_end - star_pi};
        auto const found = middle.find(lit, retry_ti + 1);
        if (found == std::string_view::npos) {
          return false;
        }
        retry_ti = found;
        ti = found + lit.size();
        pi = star_lit_end;
        continue;
      }
      pi = star_pi;
      ti = ++retry_ti;
      continue;
    }

    return false;
  }

  while (pi < suff_start && PAT.data()[pi] == '*') {
    ++pi;
  }

  return pi == suff_start;
}

/**
 * @brief マッチした範囲（テキスト内の開始・終了位置）
 */
struct find_result {
  size_t start;  ///< マッチ開始位置
  size_t end;    ///< マッチ終了位置（start を含まない）
};

/**
 * @brief start 位置から始まる最短マッチを探索する
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @param start 探索開始位置
 * @return std::optional<find_result> マッチ範囲、未検出は nullopt
 */
template <FrozenString PAT>
[[nodiscard]] constexpr auto wildcard_find_shortest_match_from(std::string_view text, size_t start) noexcept
  -> std::optional<find_result> {
  auto const r = wildcard_match_top<PAT, true>(text, start, 0, PAT.size(), start);
  if (r.matched && r.pos > start) {
    return find_result{start, r.pos};
  }
  return std::nullopt;
}

/**
 * @brief 先頭の `*` に続くリテラル部分の範囲を返す（探索のアンカー計算用）
 */
template <FrozenString PAT>
[[nodiscard]] consteval auto wildcard_simple_glob_leading_literal_anchor() noexcept -> find_result {
  auto start = 0uz;
  while (start < PAT.size() && PAT.data()[start] == '*') {
    ++start;
  }

  auto end = start;
  while (end < PAT.size() && PAT.data()[end] != '*' && PAT.data()[end] != '?') {
    ++end;
  }

  return find_result{start, end};
}

/**
 * @brief 単純グロブ（`*` / `?` のみ）パターンの search_from 以降の最短マッチを探索する
 *
 * 固定接頭辞や先頭リテラルをアンカーに候補位置を絞り込む。
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @param search_from 探索開始位置
 * @return std::optional<find_result> マッチ範囲、未検出は nullopt
 */
template <FrozenString PAT>
[[nodiscard]] constexpr auto wildcard_find_simple_glob_from(std::string_view text, size_t search_from) noexcept
  -> std::optional<find_result> {
  if constexpr (PAT.size() == 0) {
    return std::nullopt;
  }

  constexpr auto prefix_length = wildcard_plan<PAT>::fixed_prefix_length;
  constexpr auto starts_with_star = PAT.size() > 0 && PAT.data()[0] == '*';

  if constexpr (prefix_length > 0) {
    constexpr auto prefix = std::string_view{PAT.data(), prefix_length};

    for (auto candidate = text.find(prefix, search_from);
         candidate != std::string_view::npos;
         candidate = text.find(prefix, candidate + 1)) {
      if (auto const result = wildcard_find_shortest_match_from<PAT>(text, candidate)) {
        return result;
      }
    }
    return std::nullopt;
  }

  if constexpr (starts_with_star) {
    constexpr auto anchor = wildcard_simple_glob_leading_literal_anchor<PAT>();
    if constexpr (anchor.end > anchor.start) {
      auto const literal = std::string_view{PAT.data() + anchor.start, anchor.end - anchor.start};
      if (text.find(literal, search_from) == std::string_view::npos) {
        return std::nullopt;
      }
    }
    return wildcard_find_shortest_match_from<PAT>(text, search_from);
  }

  for (auto candidate = search_from; candidate <= text.size(); ++candidate) {
    if (auto const result = wildcard_find_shortest_match_from<PAT>(text, candidate)) {
      return result;
    }
  }

  return std::nullopt;
}

/**
 * @brief 単純グロブ（`*` / `?` のみ）パターンでマッチした部分文字列を返す
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @return std::optional<std::string_view> マッチした部分文字列、未検出は nullopt
 */
template <FrozenString PAT>
[[nodiscard]] constexpr auto wildcard_find_simple_glob(std::string_view text) noexcept
  -> std::optional<std::string_view> {
  if (auto const result = wildcard_find_simple_glob_from<PAT>(text, 0)) {
    return text.substr(result->start, result->end - result->start);
  }
  return std::nullopt;
}

/**
 * @brief search_from 以降でパターンにマッチする最短範囲を探索する
 *
 * パターン構成（単純グロブか、文字クラス・分岐を含むか）に応じて最適な探索戦略を選択する。
 *
 * @tparam PAT パターン文字列（FrozenString NTTP）
 * @param text 対象テキスト
 * @param search_from 探索開始位置
 * @return std::optional<find_result> マッチ範囲、未検出は nullopt
 */
template <FrozenString PAT>
[[nodiscard]] constexpr auto wildcard_find_from(std::string_view text, size_t search_from) noexcept
  -> std::optional<find_result> {
  if constexpr (PAT.size() == 0) {
    return std::nullopt;
  }

  constexpr auto is_simple_glob = []() consteval {
    for (auto i = 0uz; i < PAT.size(); ++i) {
      auto const c = PAT.data()[i];
      if (c == '[' || c == '(' || c == '\\') {
        return false;
      }
    }
    return true;
  }();

  if constexpr (is_simple_glob) {
    return wildcard_find_simple_glob_from<PAT>(text, search_from);
  }

  constexpr auto prefix_length = wildcard_plan<PAT>::fixed_prefix_length;
  constexpr auto starts_with_star = PAT.size() > 0 && PAT.data()[0] == '*';

  if constexpr (starts_with_star) {
    return wildcard_find_shortest_match_from<PAT>(text, search_from);
  }

  if constexpr (prefix_length > 0) {
    constexpr auto prefix = std::string_view{PAT.data(), prefix_length};

    for (auto candidate = text.find(prefix, search_from);
         candidate != std::string_view::npos;
         candidate = text.find(prefix, candidate + 1)) {
      if (auto const result = wildcard_find_shortest_match_from<PAT>(text, candidate)) {
        return result;
      }
    }
    return std::nullopt;
  }

  for (auto candidate = search_from; candidate <= text.size(); ++candidate) {
    if (auto const result = wildcard_find_shortest_match_from<PAT>(text, candidate)) {
      return result;
    }
  }

  return std::nullopt;
}

} // namespace detail

/**
 * @brief ワイルドカードパターンでテキストがマッチするか判定する
 */
template <FrozenString PAT>
[[nodiscard]] constexpr bool wildcard_match(std::string_view text) noexcept {
  // frozen_regex 委譲: * と ? を含まないパターンは frozen_regex で二分探索
  if constexpr (detail::wildcard_to_regex_helper<PAT>::can_delegate) {
    constexpr auto regex_pat = detail::wildcard_to_regex_helper<PAT>::regex_pattern;
    return frozen_regex<regex_pat, detail::WILDCARD_REGEX_MAX_STRINGS>::contains(text);
  }

  constexpr auto is_simple_glob = []() consteval {
    for (auto i = 0uz; i < PAT.size(); ++i) {
      auto const c = PAT.data()[i];
      if (c == '[' || c == '(' || c == '\\') {
        return false;
      }
    }
    return true;
  }();

  if constexpr (is_simple_glob) {
    return detail::wildcard_match_simple_glob<PAT>(text);
  }

  // エスケープ文字の有無
  constexpr auto has_escape = []() consteval {
    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] == '\\') return true;
    }
    return false;
  }();

  // 早期リジェクト: エスケープ文字を含む場合はスキップ（正しい位置計算が複雑なため）
  if constexpr (!has_escape) {
    // プレフィックス早期リジェクト
    constexpr auto pref_len = []() consteval {
      for (auto i = 0uz; i < PAT.size(); ++i) {
        auto const c = PAT.data()[i];
        if (c == '*' || c == '?' || c == '[' || c == '(') return i;
      }
      return PAT.size();
    }();

    // サフィックス早期リジェクト
    constexpr auto suff_start = []() consteval {
      auto last = PAT.size();
      for (auto i = PAT.size(); i > 0; --i) {
        if (PAT.data()[i - 1] == '*') { last = i - 1; break; }
      }
      if (last == PAT.size()) return PAT.size();
      for (auto i = last + 1; i < PAT.size(); ++i) {
        auto const c = PAT.data()[i];
        // ')' '|' ']' が続く場合、最後の '*' はグループ / 文字集合の内側にあり、後続は純リテラルではない
        if (c == '*' || c == '?' || c == '[' || c == '(' || c == ')' || c == '|' || c == ']')
          return PAT.size();
      }
      return last + 1;
    }();

    if (pref_len > 0 && text.size() >= pref_len) {
      for (auto i = 0uz; i < pref_len; ++i) {
        if (text[i] != PAT.data()[i]) return false;
      }
    } else if (pref_len > 0) {
      return false;
    }

    // サフィックスは末尾で照合済みなので、中間部は残りのテキストだけに対して照合する
    // (同じ文字を中間部とサフィックスで二重に使ってしまうのを防ぐ)
    auto middle = text;
    if (suff_start < PAT.size()) {
      auto const suff_len = PAT.size() - suff_start;
      if (text.size() < pref_len + suff_len)
        return false;
      for (auto i = 0uz; i < suff_len; ++i) {
        if (text[text.size() - suff_len + i] != PAT.data()[suff_start + i]) return false;
      }
      middle = text.substr(0, text.size() - suff_len);
    }

    return detail::wildcard_match_top<PAT, false>(middle, pref_len, pref_len, suff_start, 0).matched;
  }

  return detail::wildcard_match_top<PAT, false>(text, 0, 0, PAT.size(), 0).matched;
}

/**
 * @brief ワイルドカードパターンでテキストがマッチするか判定する（文字列リテラルテキスト版）
 *
 * @tparam PAT ワイルドカードパターン（FrozenString NTTP）
 * @tparam M テキストの長さ（終端文字を含む）
 * @param text マッチング対象のテキスト（文字列リテラル）
 * @return auto マッチした場合 true
 */
template <FrozenString PAT, size_t M>
[[nodiscard]] constexpr bool wildcard_match(char const (&text)[M]) noexcept {
  return wildcard_match<PAT>(std::string_view{text, M - 1});
}

/**
 * @brief ワイルドカードパターンでテキストがマッチするか判定する（FrozenString テキスト版）
 *
 * @tparam PAT ワイルドカードパターン（FrozenString NTTP）
 * @tparam M テキストの長さ（終端文字を含む）
 * @param text マッチング対象のテキスト（FrozenString）
 * @return auto マッチした場合 true
 */
template <FrozenString PAT, size_t M>
[[nodiscard]] constexpr bool wildcard_match(FrozenString<M> const& text) noexcept {
  return wildcard_match<PAT>(text.sv());
}

/**
 * @brief ワイルドカードパターンでテキスト内の最初のマッチ部分を検索する
 *
 * @tparam PAT ワイルドカードパターン（FrozenString NTTP）
 * @param text 検索対象のテキスト
 * @return std::optional<std::string_view> マッチした部分文字列。非マッチなら std::nullopt
 */
template <FrozenString PAT>
[[nodiscard]] constexpr std::optional<std::string_view> wildcard_find(std::string_view text) noexcept {
  if (auto const result = detail::wildcard_find_from<PAT>(text, 0)) {
    return text.substr(result->start, result->end - result->start);
  }
  return std::nullopt;
}

/**
 * @brief ワイルドカードパターンでテキスト内のマッチ部分を全て検索する
 *
 * @tparam PAT ワイルドカードパターン（FrozenString NTTP）
 * @param text 検索対象のテキスト
 * @return マッチ部分を順次 std::string_view として返す range
 */
template <FrozenString PAT>
[[nodiscard]] constexpr auto wildcard_find_all(std::string_view text) noexcept {
  struct sentinel_type;

  /**
   * @brief 全マッチ検索の結果を返す入力イテレータ
   */
  struct iterator {
    using value_type [[maybe_unused]] = std::string_view;
    using difference_type [[maybe_unused]] = std::ptrdiff_t;
    using iterator_concept [[maybe_unused]] = std::input_iterator_tag;
    using iterator_category [[maybe_unused]] = std::input_iterator_tag;

    std::string_view text_;
    size_t start_ = 0;
    size_t end_ = 0;
    bool done_ = true;

    /**
     * @brief 現在のマッチ範囲を返す
     *
     * @return std::string_view マッチした部分文字列
     */
    constexpr std::string_view operator*() const noexcept { return text_.substr(start_, end_ - start_); }

    /**
     * @brief 次のマッチを検索してイテレータを進める
     *
     * @return iterator& このイテレータ
     */
    constexpr iterator& operator++() noexcept {
      auto search_from = end_;
      if (auto const result = detail::wildcard_find_from<PAT>(text_, search_from)) {
        start_ = result->start;
        end_ = result->end;
        done_ = false;
        return *this;
      }
      done_ = true;
      return *this;
    }

    /**
     * @brief 次のマッチへ進める（後置）
     *
     * @return iterator 進める前のイテレータ
     */
    constexpr iterator operator++(int) noexcept {
      auto copy = *this;
      ++*this;
      return copy;
    }

    /**
     * @brief 終端との等価比較
     *
     * @return bool 終端に達していれば true
     */
    constexpr bool operator==(sentinel_type const&) const noexcept { return done_; }
    /**
     * @brief 終端との非等価比較
     *
     * @return bool 終端に達していなければ true
     */
    constexpr bool operator!=(sentinel_type const&) const noexcept { return !done_; }
  };

  /**
   * @brief 全マッチ検索の終端を表すセンチネル
   */
  struct sentinel_type {
    /**
     * @brief イテレータが終端に達したか比較する
     *
     * @param it 比較するイテレータ
     * @return bool 終端なら true
     */
    constexpr bool operator==(iterator const& it) const noexcept { return it.done_; }
    /**
     * @brief イテレータが終端に達していないか比較する
     *
     * @param it 比較するイテレータ
     * @return bool 終端でなければ true
     */
    constexpr bool operator!=(iterator const& it) const noexcept { return !it.done_; }
  };

  /** @brief 範囲for で全マッチを走査するための range */
  struct range {
    std::string_view text_;

    /**
     * @brief 先頭のマッチイテレータを返す
     *
     * @return iterator 先頭イテレータ
     */
    constexpr iterator begin() const noexcept {
      auto it = iterator{};
      it.text_ = text_;
      ++it;
      return it;
    }

    /**
     * @brief 終端センチネルを返す
     *
     * @return sentinel_type 終端
     */
    constexpr sentinel_type end() const noexcept { return {}; }
  };

  return range{text};
}

namespace ops {

/**
 * @brief ワイルドカードマッチングのパイプ演算子アダプタ
 *
 * @tparam PAT ワイルドカードパターン（FrozenString NTTP）
 *
 * @details 以下の型をパイプ演算子で受け付ける:
 *   - `FrozenString<N>`   : コンパイル時文字列
 *   - `std::string_view`  : 実行時文字列（ビュー）
 *   - `std::string const&`: 実行時文字列
 *   - `char const (&)[N]` : 文字列リテラル（string_view に暗黙変換）
 */
template <FrozenString PAT>
struct wildcard_adaptor : pipe_adaptor_base {
  /**
   * @brief FrozenString テキストに対してワイルドカードマッチングを実行する
   *
   * @tparam N テキストの長さ（終端文字を含む）
   * @param text マッチング対象のテキスト
   * @return bool マッチした場合 true
   */
  template <size_t N>
  [[nodiscard]] constexpr bool operator()(FrozenString<N> const& text) const noexcept {
    return frozenchars::wildcard_match<PAT>(text.sv());
  }

  /**
   * @brief std::string_view テキストに対してワイルドカードマッチングを実行する
   *
   * @param text マッチング対象のテキスト
   * @return bool マッチした場合 true
   */
  [[nodiscard]] constexpr bool operator()(std::string_view text) const noexcept {
    return frozenchars::wildcard_match<PAT>(text);
  }

  /**
   * @brief std::string テキストに対してワイルドカードマッチングを実行する
   *
   * @param text マッチング対象のテキスト
   * @return bool マッチした場合 true
   */
  [[nodiscard]] constexpr bool operator()(std::string const& text) const noexcept {
    return frozenchars::wildcard_match<PAT>(std::string_view{text});
  }
};

} // namespace ops

} // namespace frozenchars
