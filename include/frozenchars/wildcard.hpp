#pragma once

#include "string.hpp"
#include "frozen_regex.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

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
    if (PAT.data()[i] == '\\') ++i;
    ++i;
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
 * @brief 文字集合用の 256 エントリ事前計算テーブル
 */
template <FrozenString PAT>
struct wildcard_char_class_table {
  std::array<bool, 256> entries{};

  [[nodiscard]] constexpr bool operator[](unsigned char ch) const noexcept {
    return entries[ch];
  }
};

/**
 * @brief wildcard 一般 matcher 用の事前計算メタデータ
 */
template <FrozenString PAT>
struct wildcard_plan {
private:
  struct metadata {
    std::array<size_t, PAT.size()> close_brackets{};
    std::array<size_t, PAT.size()> close_parens{};
    std::array<wildcard_char_class_table<PAT>, PAT.size()> char_class_tables{};
    std::array<size_t, PAT.size()> first_branch{};
    std::array<size_t, PAT.size()> branch_end{};
    std::array<size_t, PAT.size()> next_branch{};
    std::array<size_t, PAT.size()> branch_max_length{};
    std::array<bool, PAT.size()> branch_pure_star{};
    std::array<bool, PAT.size() + 1uz> has_alternatives_from{};
    size_t fixed_prefix_length = 0;
  };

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

    for (auto i = 0uz; i < PAT.size(); ++i) {
      if (PAT.data()[i] != '[') {
        continue;
      }

      auto const close = data.close_brackets[i];
      if (close >= PAT.size()) {
        continue;
      }

      auto negated = false;
      auto si = i + 1uz;
      if (si < close && PAT.data()[si] == '!') {
        negated = true;
        ++si;
      }

      auto& table = data.char_class_tables[i].entries;
      if (negated) {
        for (auto& entry : table) {
          entry = true;
        }
      }

      for (auto j = si; j < close; ) {
        auto const [lc, next_j] = read_char_class_token(j, close);
        auto const is_range_token = PAT.data()[j] != '\\' && lc == static_cast<unsigned char>('-') && j != si && next_j < close;

        if (next_j < close && PAT.data()[next_j] == '-' && !is_range_token) {
          auto const dash_i = next_j;
          if (dash_i + 1 < close) {
            auto const [rc, after_range] = read_char_class_token(dash_i + 1, close);
            if (lc <= rc) {
              for (auto ch = static_cast<size_t>(lc); ch <= static_cast<size_t>(rc); ++ch) {
                table[ch] = !negated;
                if (ch == static_cast<size_t>(rc)) {
                  break;
                }
              }
            }
            j = after_range;
            continue;
          }
        }

        table[lc] = !negated;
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
      auto has_star = false;

      auto const store_branch = [&](size_t start, size_t end) {
        data.branch_end[start] = end;
        // '*' を含まない分岐ではパターン 1 文字が高々テキスト 1 文字に対応する
        data.branch_max_length[start] = has_star ? NO_LIMIT : end - start;
        auto pure_star = true;
        for (auto j = start; j < end; ++j) {
          auto const c = PAT.data()[j];
          if (c != '*' && c != '(' && c != ')' && c != '|') {
            pure_star = false;
            break;
          }
        }
        data.branch_pure_star[start] = pure_star;
      };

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
        if (bc == '*') {
          has_star = true;
          continue;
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
          store_branch(branch_start, j);
          data.next_branch[branch_start] = j + 1;
          branch_start = j + 1;
          has_star = false;
        }
      }

      store_branch(branch_start, close);
      data.next_branch[branch_start] = PAT.size();
    }

    while (data.fixed_prefix_length < PAT.size()) {
      auto const c = PAT.data()[data.fixed_prefix_length];
      if (c == '*' || c == '?' || c == '[' || c == '(' || c == '\\') {
        break;
      }
      ++data.fixed_prefix_length;
    }

    return data;
  }

  /// @brief 分岐の最大マッチ長に上限がない（'*' を含む）ことを示す値
  static constexpr auto NO_LIMIT = static_cast<size_t>(-1);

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
  static constexpr auto branch_max_length = data.branch_max_length;
  static constexpr auto branch_pure_star = data.branch_pure_star;
  static constexpr auto has_alternatives_from = data.has_alternatives_from;
  static constexpr auto fixed_prefix_length = data.fixed_prefix_length;
};

/**
 * @brief wildcard パターンを frozen_regex に委譲するためのヘルパ
 *
 * パターンに * や ? が含まれず、かつ frozen_regex で扱える構文のみで構成されている場合に
 * can_delegate == true となる。その場合 regex_pattern は frozen_regex にそのまま渡せる
 * 文字列（[! → [^ に変換済み）を保持する。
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
    return paren_depth == 0;
  }();

  /** @brief frozen_regex に渡すパターン（[! → [^ 変換済み） */
  static constexpr FrozenString<PAT.size() + 1> regex_pattern = []() consteval {
    FrozenString<PAT.size() + 1> fs;
    fs.length = PAT.size();
    for (auto i = 0uz; i < PAT.size(); ++i) {
      auto c = PAT.data()[i];
      if (c == '\\') {
        fs.buffer[i] = c;
        if (i + 1 < PAT.size()) {
          fs.buffer[i + 1] = PAT.data()[i + 1];
          ++i;
        }
        continue;
      }
      // [! → [^ に変換（[ が \\ エスケープされていない場合のみ）
      if (c == '!' && i > 0 && PAT.data()[i - 1] == '[') {
        bool bracket_escaped = false;
        if (i >= 2 && PAT.data()[i - 2] == '\\') {
          auto count = 0uz;
          auto j = i - 2;
          while (PAT.data()[j] == '\\') {
            ++count;
            if (j == 0) break;
            --j;
          }
          bracket_escaped = (count % 2 == 1);
        }
        fs.buffer[i] = bracket_escaped ? '!' : '^';
        continue;
      }
      fs.buffer[i] = c;
    }
    fs.buffer[PAT.size()] = '\0';
    return fs;
  }();
};

/**
 * @brief バックトレッキングの成功・失敗状態を記録するメモ
 *
 * `*` の後ろに `?` / `[` / `(` / `\` が続くパターンでは、素朴なバックトレッキングは
 * `*` の個数に対して指数的に増える。このメモは (テキスト位置, パターン位置, partial) の
 * 結果を記録し、同じ状態の再計算を省略する（メモ化により O(text × pattern) に収まる）。
 *
 * 記録対象はパターン全体（pi_end == PAT.size()）に限定し、テキスト長も上限を設ける。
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
  static constexpr size_t k_unknown = 0uz;
  static constexpr size_t k_failed = 1uz;
  static constexpr size_t k_success_bias = 2uz;
  /// 0 = 未計算, 1 = 失敗, 2 以上 = 成功時の終了位置 + 2
  std::array<size_t, k_stride * k_text_cap * 2uz> states{};

  [[nodiscard]] constexpr auto index(size_t ti, size_t pi, bool partial) const noexcept -> size_t { return ((partial ? k_text_cap : 0uz) + ti) * k_stride + pi; }

  /**
   * @brief 状態に対応する記録済みの結果を取得する
   * @param ti テキスト位置
   * @param pi パターン位置
   * @param pi_end パターン範囲の終端（パターン全体以外では記録しない）
   * @param partial 途中までFuelするモードか
   * @return 記録済みなら結果。未計算または記録対象外なら nullopt
   */
  [[nodiscard]] constexpr auto get(size_t ti, size_t pi, size_t pi_end, bool partial) const noexcept -> std::optional<match_result> {
    if (pi_end != PAT.size() || ti >= k_text_cap) {
      return std::nullopt;
    }
    auto const value = states[index(ti, pi, partial)];
    if (value == k_unknown) {
      return std::nullopt;
    }
    if (value == k_failed) {
      return match_result{false, ti};
    }
    return match_result{true, value - k_success_bias};
  }

  /**
   * @brief 状態に対応する結果を記録する
   */
  constexpr void store(size_t ti, size_t pi, size_t pi_end, bool partial, match_result result) noexcept {
    if (pi_end != PAT.size() || ti >= k_text_cap) {
      return;
    }
    states[index(ti, pi, partial)] = result.matched ? result.pos + k_success_bias : k_failed;
  }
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
template <FrozenString PAT>
[[nodiscard]] constexpr match_result wildcard_match_uncached(std::string_view text, size_t ti, size_t pi, size_t pi_end, bool partial, wildcard_memo<PAT>* memo, size_t match_start = 0) noexcept {
  while (pi < pi_end) {
    auto c = PAT.data()[pi];

    // Escape: match next char literally
    if (c == '\\') {
      if (pi + 1 >= pi_end) return {false, ti};
      ++pi;
      if (ti >= text.size() || text[ti] != PAT.data()[pi]) return {false, ti};
      ++ti;
      ++pi;
      continue;
    }

    // Star: match any sequence (including empty)
    if (c == '*') {
      while (pi < pi_end && PAT.data()[pi] == '*') ++pi;

      // Fast path: no remaining pattern after * — always matches.
      if (pi == pi_end) {
        if (partial) return {true, ti};
        return {true, text.size()};
      }

      // Fast path: if the remaining pattern starts with a literal chunk,
      // use std::string_view::find() to skip non-matching text positions.
      // libstdc++'s find() is SIMD-optimized, making this much faster than
      // backtracking character by character through long strings.
      auto lit_start = pi;
      auto lit_end = pi;
      while (lit_end < pi_end && PAT.data()[lit_end] != '*' && PAT.data()[lit_end] != '?' &&
              PAT.data()[lit_end] != '[' && PAT.data()[lit_end] != '(' &&
              PAT.data()[lit_end] != '\\') {
        ++lit_end;
      }

      auto const remain_has_alternatives = wildcard_plan<PAT>::has_alternatives_from[pi];
      if (lit_start < lit_end) {
        auto lit_sv = std::string_view{PAT.data() + lit_start, lit_end - lit_start};
        auto best_found = false;
        auto best_pos = 0uz;
        for (auto found = text.find(lit_sv, ti);
              found != std::string_view::npos;
              found = text.find(lit_sv, found + 1)) {
          if (partial && best_found && found + lit_sv.size() >= best_pos)
            break;
          auto r = wildcard_match_impl<PAT>(text, found + lit_sv.size(), lit_end, pi_end, partial, memo, match_start);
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
        auto r = wildcard_match_impl<PAT>(text, i, pi, pi_end, partial, memo, match_start);
        if (!r.matched)
          continue;
        if (!partial || !remain_has_alternatives)
          return r;
        if (r.pos == match_start)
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
      if (ti >= text.size()) return {false, ti};
      ++ti;
      ++pi;
      continue;
    }

    // Set: [abc], [!abc], [a-z], [-abc], [abc-], [a\\-z]
    if (c == '[') {
      auto const close = wildcard_plan<PAT>::close_brackets[pi];
      if (close < pi_end) {
        if (ti >= text.size()) return {false, ti};
        auto const tc = static_cast<unsigned char>(text[ti]);
        auto const in_set = wildcard_plan<PAT>::char_class_tables[pi][tc];
        if (!in_set) return {false, ti};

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
        auto after_alt = close + 1uz;

        // 分岐内の '*' や入れ子の分岐は複数の終了位置を取り得るため、
        // 分岐が text[ti, e) に完全一致する e をすべて試してから後続を照合する。
        // ponytail: '*' を含む分岐は終了位置ごとに分岐を照合し直すため O(n^2)。遅い場合は分岐ごとのメモ化を追加する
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
        for (auto branch = wildcard_plan<PAT>::first_branch[pi];
             branch != wildcard_plan<PAT>::NO_BRANCH;
             branch = wildcard_plan<PAT>::next_branch[branch]) {
          auto const branch_end = wildcard_plan<PAT>::branch_end[branch];
          if (partial && after_alt >= pi_end) {
            auto const br = wildcard_match_impl<PAT>(text, ti, branch, branch_end, true, memo, match_start);
            if (br.matched) {
              consider(br.pos);
            }
            continue;
          }
          auto const max_len = wildcard_plan<PAT>::branch_max_length[branch];
          auto const last = (max_len >= text.size() - ti) ? text.size() : ti + max_len;
          for (auto e = ti; e <= last; ++e) {
            // 分岐の照合範囲は pi_end != PAT.size() のためメモには記録されず、切り詰めたテキストでも安全
            auto const br = wildcard_match_impl<PAT>(text.substr(0, e), ti, branch, branch_end, false, memo, match_start);
            if (!br.matched)
              continue;
            if (after_alt >= pi_end) {
              if (e == text.size()) {
                return {true, e};
              }
            } else {
              auto const rr = wildcard_match_impl<PAT>(text, e, after_alt, pi_end, partial, memo, match_start);
              if (rr.matched) {
                if (partial) {
                  consider(rr.pos);
                  if (rr.pos == match_start && wildcard_plan<PAT>::branch_pure_star[branch]) {
                    break;
                  }
                } else {
                  return rr;
                }
              }
            }
          }
        }
        if (partial && found)
          return {true, best_pos};
        return {false, ti};
      }
      // Not a valid alternative; fall through to literal match for '('
    }

    // Literal character
    if (ti >= text.size() || text[ti] != c) return {false, ti};
    ++ti;
    ++pi;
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
template <FrozenString PAT>
[[nodiscard]] constexpr match_result wildcard_match_impl(std::string_view text, size_t ti, size_t pi, size_t pi_end, bool partial = false, wildcard_memo<PAT>* memo = nullptr,
                                                         size_t match_start = 0) noexcept {
  if (memo != nullptr) {
    if (auto const cached = memo->get(ti, pi, pi_end, partial)) {
      return *cached;
    }
  }
  auto const result = wildcard_match_uncached<PAT>(text, ti, pi, pi_end, partial, memo, match_start);
  if (memo != nullptr) {
    memo->store(ti, pi, pi_end, partial, result);
  }
  return result;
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
  auto ti = 0uz;
  auto pi = 0uz;
  auto star_pi = std::string_view::npos;
  auto retry_ti = 0uz;

  while (ti < text.size()) {
    if (pi < PAT.size()) {
      auto const c = PAT.data()[pi];
      if (c == '*') {
        while (pi < PAT.size() && PAT.data()[pi] == '*') {
          ++pi;
        }
        star_pi = pi;
        retry_ti = ti;
        if (pi == PAT.size()) {
          return true;
        }
        continue;
      }
      if (c == '?' || c == text[ti]) {
        ++ti;
        ++pi;
        continue;
      }
    }

    if (star_pi != std::string_view::npos) {
      pi = star_pi;
      ti = ++retry_ti;
      continue;
    }

    return false;
  }

  while (pi < PAT.size() && PAT.data()[pi] == '*') {
    ++pi;
  }

  return pi == PAT.size();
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
  auto memo = wildcard_memo<PAT>{};
  auto const r = wildcard_match_impl<PAT>(text, start, 0, PAT.size(), true, &memo, start);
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
    if (auto const result = wildcard_find_shortest_match_from<PAT>(text, search_from)) {
      return result;
    }

    if (search_from < text.size()) {
      for (auto candidate = search_from + 1; candidate <= text.size(); ++candidate) {
        if (auto const result = wildcard_find_shortest_match_from<PAT>(text, candidate)) {
          return result;
        }
      }
    }

    return std::nullopt;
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
    return frozen_regex<regex_pat>::contains(text);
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
      if (text.size() < suff_len) return false;
      for (auto i = 0uz; i < suff_len; ++i) {
        if (text[text.size() - suff_len + i] != PAT.data()[suff_start + i]) return false;
      }
      middle = text.substr(0, text.size() - suff_len);
    }

    auto memo = detail::wildcard_memo<PAT>{};
    return detail::wildcard_match_impl<PAT>(middle, pref_len, pref_len, suff_start, false, &memo).matched;
  }

  auto memo = detail::wildcard_memo<PAT>{};
  return detail::wildcard_match_impl<PAT>(text, 0, 0, PAT.size(), false, &memo).matched;
}

/**
 * @brief ワイルドカードパターンでテキストがマッチするか判定する（文字列リテラル版）
 *
 * @param pattern ワイルドカードパターン文字列リテラル
 * @param text マッチング対象のテキスト
 * @return auto マッチした場合 true
 */
template <size_t N>
[[nodiscard]] constexpr bool wildcard_match(char const (&pattern)[N], std::string_view text) noexcept {
  return wildcard_match<FrozenString<N>{pattern}>(text);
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
  struct sentinel_type {};

  struct iterator {
    std::string_view text_;
    size_t start_ = 0;
    size_t end_ = 0;
    bool done_ = true;

    std::string_view operator*() const noexcept {
      return text_.substr(start_, end_ - start_);
    }

    iterator& operator++() noexcept {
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

    bool operator!=(sentinel_type) const noexcept { return !done_; }
  };

  /** @brief 範囲for で全マッチを走査するための range */
  struct range {
    std::string_view text_;

    iterator begin() const noexcept {
      auto it = iterator{};
      it.text_ = text_;
      ++it;
      return it;
    }

    sentinel_type end() const noexcept { return {}; }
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
  [[nodiscard]] consteval bool operator()(FrozenString<N> const& text) const noexcept {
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
