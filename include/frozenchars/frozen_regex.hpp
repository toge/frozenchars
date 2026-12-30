/**
 * @file frozen_regex.hpp
 * @brief 正規表現パターンからマッチしうる全文字列をコンパイル時に列挙するライブラリ
 * @details
 *   サポート構文: リテラル / 選択(|) / 文字クラス([a-z][^a]) / グループ(()) / ドット(.) / エスケープ(\\ \. \[ \] \( \) \| \- \^ \+ \* \? \{ \})
 *   非対応: 量指定子(+ * ? {n,m}) / 先読み・後読み / キャプチャグループ
 *   一意な列挙数上限 MaxStrings (デフォルト 4096、重複除去後の件数) を超えると consteval throw でコンパイルエラー。
 */
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "frozenchars/string.hpp"
#include "frozenchars/map.hpp"
#include "frozenchars/set.hpp"
#include "frozenchars/trie_map.hpp"
#include "frozenchars/trie_set.hpp"

namespace frozenchars {
namespace detail::fregex {

/// @brief AST ノードの種別
enum class node_kind : std::uint8_t {
  literal,      ///< 単一文字
  dot,          ///< ドット（DotChars 文字集合に展開）
  char_class,   ///< 文字クラス [abc] [a-z] [^abc]
  concat,       ///< 直列結合（子ノードの直積）
  alt,          ///< 選択（子ノードの和集合）
  group,        ///< グループ化（子と同じ）
};

/// @brief AST ノード（フラット表現、子はインデックス参照）
struct node {
  node_kind kind{node_kind::literal};
  char literal_char{'\0'};                       ///< kind == literal のみ使用
  std::vector<char> char_set;                    ///< char_class: 正クラスの場合のみ設定（否定は enumerator で解決）
  bool negate_class{false};                      ///< char_class の否定フラグ
  std::vector<std::size_t> child_indices;        ///< kind == concat / alt / group のみ使用
};

/// @brief AST 全体（フラットなノード配列 + ルートインデックス）
struct ast {
  std::vector<node> nodes;
  std::size_t root_index{0};
};

/// @brief 再帰下降パーサー（consteval）
struct parser {
  std::string_view src;   ///< 未消費のパターン
  ast tree;               ///< 構築中の AST

  /// @brief エントリポイント: パターン全体をパースして AST を返す
  static consteval auto parse(std::string_view pattern) -> ast {
    if (pattern.empty()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: empty pattern");
    parser p{pattern, {}};
    auto const root = p.parse_alt();
    if (!p.eof()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unbalanced bracket");
    p.tree.root_index = root;
    return p.tree;
  }

  /// @brief 末端に達したか
  [[nodiscard]] consteval auto eof() const noexcept -> bool {
    return src.empty();
  }

  /// @brief 現在の先頭文字を覗く（消費しない）
  [[nodiscard]] consteval auto peek() const -> char {
    if (eof()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unexpected end of pattern");
    return src.front();
  }

  /// @brief 先頭1文字を消費して返す
  consteval auto consume() -> char {
    auto const c = peek();
    src.remove_prefix(1);
    return c;
  }

  /// @brief 文法エラー（consteval throw でコンパイルエラー）
  [[noreturn]] consteval auto error([[maybe_unused]] char const* msg) -> void {
    FROZENCHARS_CONSTEVAL_FAIL(msg);
  }

  /// @brief ノードを追加してインデックスを返す
  consteval auto add_node(node n) -> std::size_t {
    auto const idx = tree.nodes.size();
    tree.nodes.push_back(std::move(n));
    return idx;
  }

  /// @brief alt = concat ('|' concat)*
  consteval auto parse_alt() -> std::size_t {
    auto const first = parse_concat();
    if (eof() || peek() != '|') return first;
    // 選択ノードを構築
    node alt_node{node_kind::alt, '\0', {}, false, {first}};
    while (!eof() && peek() == '|') {
      consume();  ///< '|' を消費
      alt_node.child_indices.push_back(parse_concat());
    }
    return add_node(std::move(alt_node));
  }

  /// @brief concat = atom+（'(' '|' ')' が来るまで原子を並べる）
  consteval auto parse_concat() -> std::size_t {
    std::vector<std::size_t> children;
    while (!eof() && peek() != '|' && peek() != ')') {
      children.push_back(parse_atom());
    }
    if (children.empty()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: empty alternative");
    if (children.size() == 1) return children[0];
    node concat_node{node_kind::concat, '\0', {}, false, std::move(children)};
    return add_node(std::move(concat_node));
  }

  /// @brief atom = literal | dot | char_class | group
  consteval auto parse_atom() -> std::size_t {
    auto const c = peek();
    if (c == '(') return parse_group();
    if (c == '[') return parse_char_class();
    if (c == '.') return parse_dot();
    if (c == '\\') return parse_escape_atom();
    // 量指定子は非対応
    if (c == '+' || c == '*' || c == '?') {
      FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: quantifiers not supported");
    }
    if (c == '{') {
      FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: quantifiers not supported");
    }
    // 先読み・後読きは非対応（peek で (?= 等を検出）
    if (c == ')') FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unbalanced parenthesis");
    // 通常リテラル
    consume();
    return add_node(node{node_kind::literal, c, {}, false, {}});
  }

  /// @brief '(' alt ')' をパース
  consteval auto parse_group() -> std::size_t {
    consume();  ///< '(' を消費
    // (?= 等の先読み・後読みを検出
    if (!eof() && peek() == '?') {
      FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: lookahead/lookbehind not supported");
    }
    auto const inner = parse_alt();
    if (eof() || peek() != ')') FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unbalanced parenthesis");
    consume();  ///< ')' を消費
    return add_node(node{node_kind::group, '\0', {}, false, {inner}});
  }

  /// @brief '[' ['^'] (item)+ ']'
  /// @details item = escape | range | single_char
  ///          range = char '-' char
  ///          末尾の '-' は文法エラー（リテラルとして使うには \- とエスケープ）。先頭の '-' は通常文字として扱う（POSIX/PCRE 互換）
  consteval auto parse_char_class() -> std::size_t {
    consume();  ///< '[' を消費
    bool const negate = (!eof() && peek() == '^');
    if (negate) consume();
    std::vector<char> chars;
    while (!eof() && peek() != ']') {
      auto const c1 = parse_class_char();
      if (!eof() && peek() == '-') {
        consume();
        if (eof() || peek() == ']') FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: dangling '-' in character class");
        auto const c2 = parse_class_char();
        auto const u1 = static_cast<unsigned char>(c1);
        auto const u2 = static_cast<unsigned char>(c2);
        if (u1 > u2)
          FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: invalid character range");
        for (auto ch = static_cast<unsigned int>(u1); ch <= static_cast<unsigned int>(u2); ++ch)
          chars.push_back(static_cast<char>(ch));
      } else {
        chars.push_back(c1);
      }
    }
    if (eof()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unbalanced bracket");
    consume();  ///< ']' を消費
    if (chars.empty()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: empty character class");
    std::ranges::sort(chars);
    chars.erase(std::unique(chars.begin(), chars.end()), chars.end());
    node n{node_kind::char_class, '\0', std::move(chars), negate, {}};
    return add_node(std::move(n));
  }

  /// @brief 文字クラス内の1文字（エスケープ対応）
  consteval auto parse_class_char() -> char {
    auto const c = peek();
    if (c == '\\') return parse_escape();
    if (c == ']') FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unbalanced bracket");
    consume();
    return c;
  }

  /// @brief ドット '.' をパース（char_set は enumerator 側で DotChars から展開）
  consteval auto parse_dot() -> std::size_t {
    consume();  ///< '.' を消費
    return add_node(node{node_kind::dot, '\0', {}, false, {}});
  }

  /// @brief エスケープ付き atom: \\ \. \[ \] \( \) \| \- \^ \+ \* \? \{ \}
  consteval auto parse_escape_atom() -> std::size_t {
    auto const c = parse_escape();
    return add_node(node{node_kind::literal, c, {}, false, {}});
  }

  /// @brief エスケープ1文字を消費して返す
  consteval auto parse_escape() -> char {
    consume();  ///< '\\' を消費
    if (eof()) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: dangling backslash");
    auto const c = consume();
    switch (c) {
      case '\\': case '.': case '[': case ']':
      case '(': case ')': case '|': case '-': case '^':
      case '+':
      case '*':
      case '?':
      case '{':
      case '}':
        return c;
      default:
        FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unsupported escape sequence");
    }
  }

  };

/// @brief 列挙結果（中間表現、動的サイズ）
struct enumerate_result {
  std::vector<std::string> strings;
  std::size_t max_length{0};
};

/// @brief AST を辿って全文字列を列挙
/// @tparam MaxStrings 一意な列挙数上限（重複除去後の件数、超過で consteval throw）
template <std::size_t MaxStrings>
struct enumerator {
  ast const& tree;
  std::string_view dot_chars;  ///< ドットがマッチする文字集合

  /// @brief エントリポイント
  static consteval auto run(ast const& t, std::string_view dot) -> enumerate_result {
    enumerator e{t, dot};
    auto strs = e.enumerate_node(t.root_index);
    return finalize(std::move(strs));
  }

  /// @brief 指定ノードの列挙結果を返す
  consteval auto enumerate_node(std::size_t idx) -> std::vector<std::string> {
    auto const& n = tree.nodes[idx];
    switch (n.kind) {
    case node_kind::literal:
      return {std::string{static_cast<char>(n.literal_char)}};
    case node_kind::dot: {
      std::vector<std::string> res;
      res.reserve(dot_chars.size());
      for (auto c : dot_chars) res.push_back(std::string{c});
      return dedup(std::move(res));
    }
    case node_kind::char_class: {
      std::vector<char> chars = n.char_set;
      if (n.negate_class)
        chars = complement(chars);
      std::vector<std::string> res;
      res.reserve(chars.size());
      for (auto c : chars)
        res.push_back(std::string{c});
      return dedup(std::move(res));
    }
    case node_kind::group: {
      return enumerate_node(n.child_indices[0]);
    }
    case node_kind::concat: {
      if (n.child_indices.empty())
        return {};
      auto acc = enumerate_node(n.child_indices[0]);
      if (acc.empty())
        return {};
      check_overflow(acc.size());
      for (auto child_i = 1uz; child_i < n.child_indices.size(); ++child_i) {
        auto child = enumerate_node(n.child_indices[child_i]);
        acc = conjoin(std::move(acc), child);
        if (acc.empty())
          return {};
      }
      return acc;
    }
    case node_kind::alt: {
      std::vector<std::string> res;
      for (auto ci : n.child_indices) {
        auto child = enumerate_node(ci);
        for (auto& s : child) {
          res.push_back(std::move(s));
          if (res.size() > dedup_threshold_) {
            res = dedup_and_check(std::move(res));
          }
        }
      }
      return dedup_and_check(std::move(res));
    }
    }
    FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: unreachable");
  }

  /// @brief sort + unique による重複除去
  static consteval auto dedup(std::vector<std::string> strs) -> std::vector<std::string> {
    std::ranges::sort(strs);
    strs.erase(std::unique(strs.begin(), strs.end()), strs.end());
    return strs;
  }

  /// @brief 候補バッファを途中で重複除去するまでの余裕（MaxStrings が大きい場合も再ソート回数を抑える）
  static constexpr std::size_t dedup_slack_ = std::max<std::size_t>(128, MaxStrings);

  /// @brief 候補バッファを途中で重複除去するしきい値（意味上の上限ではなく、重複の多いパターンでのバッファ肥大を防ぐ）
  static constexpr std::size_t dedup_threshold_ = MaxStrings <= std::numeric_limits<std::size_t>::max() - dedup_slack_ ? MaxStrings + dedup_slack_ : std::numeric_limits<std::size_t>::max();

  /// @brief 重複除去し、一意化後の件数が MaxStrings を超えたら失敗する
  consteval auto dedup_and_check(std::vector<std::string> strs) const -> std::vector<std::string> {
    strs = dedup(std::move(strs));
    check_overflow(strs.size());
    return strs;
  }

  /// @brief CONCAT の 1 段: acc と child の直積を生成し、一意化後の件数で上限判定
  consteval auto conjoin(std::vector<std::string> acc, std::vector<std::string> const& child) const -> std::vector<std::string> {
    if (acc.empty() || child.empty())
      return {};
    std::vector<std::string> next;
    if (acc.size() <= dedup_threshold_ / child.size()) {
      next.reserve(acc.size() * child.size());
    }
    for (auto const& prefix : acc) {
      for (auto const& suffix : child) {
        next.push_back(prefix + suffix);
        if (next.size() > dedup_threshold_) {
          next = dedup_and_check(std::move(next));
        }
      }
    }
    return dedup_and_check(std::move(next));
  }

  /// @brief 列挙数が MaxStrings を超えたら失敗する
  consteval auto check_overflow(std::size_t current) const -> void {
    if (current > MaxStrings) {
      FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: enumeration exceeds MaxStrings");
    }
  }

  /// @brief 否定クラスの差集合: dot_chars から exclude を引く
  [[nodiscard]] consteval auto complement(std::vector<char> const& exclude) const -> std::vector<char> {
    std::vector<char> res;
    for (auto c : dot_chars) {
      if (std::find(exclude.begin(), exclude.end(), c) == exclude.end()) {
        res.push_back(c);
      }
    }
    return res;
  }

  /// @brief max_length 計算と上限判定（各ノードの列挙結果は sort + dedup 済み）
  static consteval auto finalize(std::vector<std::string> strs) -> enumerate_result {
    if (strs.size() > MaxStrings) FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: enumeration exceeds MaxStrings");
    std::size_t maxlen = 0;
    for (auto const& s : strs) maxlen = std::max(maxlen, s.size());
    return enumerate_result{std::move(strs), maxlen};
  }
};

/// @brief パース＋列挙＋finalize してメタデータだけ返す（static constexpr に格納可能）
struct regex_metadata {
  std::size_t max_length;
  std::size_t count;
};

/// @brief 正規表現をパースして列挙し、メタデータのみを返す
template <std::size_t MaxStrings>
[[nodiscard]] consteval auto compute_metadata(std::string_view pattern, std::string_view dot_chars) -> regex_metadata {
  auto const tree = parser::parse(pattern);
  auto result = enumerator<MaxStrings>::run(tree, dot_chars);
  return {result.max_length, result.strings.size()};
}

/// @brief 正規表現をパースして列挙し、FrozenString 配列を返す（vector フリー）
template <std::size_t MaxStrings, std::size_t N, std::size_t Count>
[[nodiscard]] consteval auto compute_keys(std::string_view pattern, std::string_view dot_chars) -> std::array<FrozenString<N>, Count> {
  auto const tree = parser::parse(pattern);
  auto result = enumerator<MaxStrings>::run(tree, dot_chars);
  std::array<FrozenString<N>, Count> arr{};
  for (auto i = 0uz; i < Count; ++i) {
    auto const& s = result.strings[i];
    for (auto j = 0uz; j < s.size(); ++j) arr[i].buffer[j] = s[j];
    arr[i].buffer[s.size()] = '\0';
    arr[i].length = s.size();
  }
  return arr;
}

/// @brief 文字列ビュー配列から完全衝突ゼロの 1 段ハッシュテーブルを構築する
template <std::size_t TableSize, std::size_t Count>
[[nodiscard]] consteval auto find_lookup_seed_from_views(std::array<std::string_view, Count> const& key_views) noexcept -> detail::lookup_seed_result<TableSize, Count> {
  using result_t = detail::lookup_seed_result<TableSize, Count>;
  using index_t = typename result_t::index_t;
  constexpr auto mask = TableSize - 1;
  constexpr auto kSeedLimit = 1'000'000u;
  constexpr auto kWordCount = (TableSize + 63uz) / 64uz;
  for (auto seed = 0u; seed < kSeedLimit; ++seed) {
    std::array<std::uint64_t, kWordCount> used{};
    std::array<std::uint32_t, Count> slots{};
    auto collision = false;
    for (auto i = 0uz; i < Count; ++i) {
      auto const slot = static_cast<std::size_t>(detail::hash_impl(key_views[i], seed) & mask);
      auto const word_bit = 1ull << (slot & 63uz);
      auto& word = used[slot / 64uz];
      if ((word & word_bit) != 0) {
        collision = true;
        break;
      }
      word |= word_bit;
      slots[i] = static_cast<std::uint32_t>(slot);
    }
    if (!collision) {
      std::array<index_t, TableSize> table{};
      table.fill(static_cast<index_t>(-1));
      for (auto i = 0uz; i < Count; ++i) {
        table[slots[i]] = static_cast<index_t>(i);
      }
      return result_t{seed, table};
    }
  }
  FROZENCHARS_CONSTEVAL_FAIL("frozen_regex: failed to find collision-free hash seed");
}

} // namespace detail::fregex

/// @brief デフォルトのドット文字集合（`.` がマッチする文字）
inline constexpr char default_dot_chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz";

/// @brief 正規表現パターンからマッチしうる全文字列をコンパイル時に列挙する
/// @tparam Pattern 正規表現パターン（FrozenString）
/// @tparam MaxStrings 一意な列挙数上限（重複除去後の件数、デフォルト 4096）
/// @tparam DotChars ドットがマッチする文字集合
template <FrozenString Pattern, std::size_t MaxStrings = 4096,
          FrozenString DotChars = FrozenString<sizeof(default_dot_chars)>{default_dot_chars}>
struct frozen_regex {
  static constexpr auto meta_ =
    detail::fregex::compute_metadata<MaxStrings>(Pattern.sv(), DotChars.sv());
  static constexpr std::size_t max_length_v = meta_.max_length;
  static constexpr std::size_t count_v = meta_.count;

  static constexpr auto enumerated_keys_ =
    detail::fregex::compute_keys<MaxStrings, max_length_v + 1, count_v>(
      Pattern.sv(), DotChars.sv());

  /// @brief ソート済み string_view 配列（contains / keys 用）
  static constexpr auto key_views_ = [] {
    std::array<std::string_view, count_v> arr{};
    for (auto i = 0uz; i < count_v; ++i) arr[i] = enumerated_keys_[i].sv();
    return arr;
  }();

  using index_t = detail::index_type_t<count_v>;

  /// @brief 列挙されたキーの最小長
  static constexpr std::size_t min_length_v = [] {
    auto min_len = max_length_v;
    for (auto const& k : key_views_) {
      if (k.size() < min_len) {
        min_len = k.size();
      }
    }
    return min_len;
  }();

  /// @brief 全キーが同一長か
  static constexpr bool all_same_length_v = (min_length_v == max_length_v);

  /// @brief 全キー長が一意か
  static constexpr bool all_lengths_unique_v = [] {
    std::array<std::size_t, count_v> lens{};
    for (auto i = 0uz; i < count_v; ++i) {
      lens[i] = key_views_[i].size();
    }
    std::ranges::sort(lens);
    return std::ranges::adjacent_find(lens) == lens.end();
  }();

  static constexpr std::size_t k_length_table_limit_ = 64uz;
  static constexpr std::size_t k_lookup_threshold_ = 64uz;

  static constexpr bool use_single_literal_ = (count_v == 1);
  static constexpr bool use_single_char_lut_ = !use_single_literal_ && (min_length_v == 1 && max_length_v == 1);
  static constexpr bool use_length_to_index_ = !use_single_literal_ && !use_single_char_lut_ && all_lengths_unique_v && (max_length_v < k_length_table_limit_);
  static constexpr bool use_lookup_table_ = !use_single_literal_ && !use_single_char_lut_ && !use_length_to_index_ && (count_v <= k_lookup_threshold_);
  static constexpr bool use_chd_ = !use_single_literal_ && !use_single_char_lut_ && !use_length_to_index_ && !use_lookup_table_;

  static constexpr bool use_length_mask_ = (use_lookup_table_ || use_chd_) && !all_same_length_v && (max_length_v < k_length_table_limit_);
  static constexpr bool use_length_array_ = (use_lookup_table_ || use_chd_) && !all_same_length_v && (max_length_v >= k_length_table_limit_);

  /// @brief 1 文字クラス用 256 エントリ LUT（max_length_v == 1 のみ実体化）
  static constexpr auto single_char_lut_ = [] {
    if constexpr (use_single_char_lut_) {
      std::array<bool, 256> lut{};
      for (auto const& k : key_views_) {
        lut[static_cast<unsigned char>(k[0])] = true;
      }
      return lut;
    } else {
      return std::array<bool, 1>{};
    }
  }();

  /// @brief 長さ一意時の長さ→インデックス配列
  static constexpr auto length_to_index_ = [] {
    if constexpr (use_length_to_index_) {
      std::array<index_t, max_length_v + 1> table{};
      table.fill(static_cast<index_t>(-1));
      for (auto i = 0uz; i < count_v; ++i) {
        table[key_views_[i].size()] = static_cast<index_t>(i);
      }
      return table;
    } else {
      return std::array<index_t, 1>{};
    }
  }();

  /// @brief 存在するキー長の 64bit ビットマスク（max_length_v < 64 用）
  static constexpr std::uint64_t valid_lengths_mask_ = []() noexcept -> std::uint64_t {
    if constexpr (use_length_mask_) {
      std::uint64_t mask = 0;
      for (auto const& k : key_views_) {
        mask |= std::uint64_t{1} << k.size();
      }
      return mask;
    } else {
      return 0;
    }
  }();

  /// @brief 存在するキー長の bool 配列（max_length_v >= 64 用）
  static constexpr auto valid_lengths_ = [] {
    if constexpr (use_length_array_) {
      std::array<bool, max_length_v + 1> table{};
      for (auto const& k : key_views_) {
        table[k.size()] = true;
      }
      return table;
    } else {
      return std::array<bool, 1>{};
    }
  }();

  /// @brief 小規模（count_v <= 64）用 1 段完全ハッシュテーブル
  static constexpr std::size_t lookup_table_size_ = use_lookup_table_ ? detail::next_pow2(count_v * 16) : 1uz;
  static constexpr std::size_t lookup_mask_ = lookup_table_size_ - 1;
  static constexpr auto lookup_meta_ = [] {
    if constexpr (use_lookup_table_) {
      return detail::fregex::find_lookup_seed_from_views<lookup_table_size_>(key_views_);
    } else {
      return detail::lookup_seed_result<1, count_v>{0, {static_cast<index_t>(-1)}};
    }
  }();

  /// @brief 大規模（count_v > 64）用 CHD 2 段ハッシュテーブル
  static constexpr std::size_t chd_bucket_count_ = use_chd_ ? detail::next_pow2(count_v) : 1uz;
  static constexpr std::size_t chd_table_size_ = use_chd_ ? detail::next_pow2(count_v * 2) : 1uz;
  static constexpr auto chd_ = [] {
    if constexpr (use_chd_) {
      return detail::build_chd<chd_bucket_count_, chd_table_size_>(key_views_);
    } else {
      return detail::chd_result<1, 1, count_v>{};
    }
  }();

  /// @brief キー長が候補に存在し得るかを O(1) で判定する
  [[nodiscard]] static constexpr auto length_is_valid_(std::size_t len) noexcept -> bool {
    if constexpr (all_same_length_v) {
      return len == max_length_v;
    } else if constexpr (use_length_mask_) {
      return len <= max_length_v && (valid_lengths_mask_ & (std::uint64_t{1} << len)) != 0;
    } else {
      return len >= min_length_v && len <= max_length_v && valid_lengths_[len];
    }
  }

  /// @brief 指定文字列がパターンにマッチするかを判定（規模・構造に応じた O(1) 高速パス）
  [[nodiscard]] static constexpr auto contains(std::string_view s) noexcept -> bool {
    if constexpr (use_single_literal_) {
      return s == key_views_[0];
    } else if constexpr (use_single_char_lut_) {
      return s.size() == 1 && single_char_lut_[static_cast<unsigned char>(s[0])];
    } else if constexpr (use_length_to_index_) {
      if (s.size() < min_length_v || s.size() > max_length_v) {
        return false;
      }
      auto const index = length_to_index_[s.size()];
      return index >= 0 && key_views_[static_cast<std::size_t>(index)] == s;
    } else if constexpr (use_lookup_table_) {
      if (!length_is_valid_(s.size())) {
        return false;
      }
      auto const slot = static_cast<std::size_t>(detail::hash_impl(s, lookup_meta_.seed) & lookup_mask_);
      auto const index = lookup_meta_.table[slot];
      return index >= 0 && key_views_[static_cast<std::size_t>(index)] == s;
    } else {
      if (!length_is_valid_(s.size())) {
        return false;
      }
      auto const index = detail::chd_find(chd_, s);
      return index >= 0 && key_views_[static_cast<std::size_t>(index)] == s;
    }
  }

  /// @brief 列挙された全文字列を FrozenString 配列として取得
  [[nodiscard]] static constexpr auto enumerate() noexcept
    -> std::span<FrozenString<max_length_v + 1> const, count_v> {
    return enumerated_keys_;
  }

  /// @brief ソート済み文字列ビューの配列を取得
  [[nodiscard]] static constexpr auto keys() noexcept
    -> std::span<std::string_view const, count_v> {
    return key_views_;
  }

  /// @brief 列挙キーをキーとする frozen_map を生成
  template <typename V, V... Values>
  static consteval auto to_frozen_map() {
    static_assert(sizeof...(Values) == count_v,
                  "to_frozen_map requires exactly count_v values matching sorted key order");
    return to_frozen_map_impl<V, Values...>(std::make_index_sequence<count_v>{});
  }

  /// @brief 列挙キーをキーとする frozen_set を生成
  [[nodiscard]] static consteval auto to_frozen_set() {
    return to_frozen_set_impl(std::make_index_sequence<count_v>{});
  }

  /// @brief 列挙キーをキー、ラムダの戻り値を値とする frozen_map を生成
  /// @tparam MapFn 各キー string_view から値を計算する constexpr ラムダ（キャプチャ不可）
  template <auto MapFn>
  [[nodiscard]] static consteval auto regex_map() {
    static_assert(count_v > 0, "regex_map requires at least one enumerated key");
    return regex_map_impl<MapFn>(std::make_index_sequence<count_v>{});
  }

  /// @brief 列挙キーをキーとする frozen_trie_map を生成
  template <typename V, V... Values>
  static consteval auto to_frozen_trie_map() {
    static_assert(sizeof...(Values) == count_v,
                  "to_frozen_trie_map requires exactly count_v values matching sorted key order");
    return to_frozen_trie_map_impl<V, Values...>(std::make_index_sequence<count_v>{});
  }

  /// @brief 列挙キーをキーとする frozen_trie_set を生成
  [[nodiscard]] static consteval auto to_frozen_trie_set() {
    return to_frozen_trie_set_impl(std::make_index_sequence<count_v>{});
  }

  /// @brief 列挙キーをキー、ラムダの戻り値を値とする frozen_trie_map を生成
  /// @tparam MapFn 各キー string_view から値を計算する constexpr ラムダ（キャプチャ不可）
  template <auto MapFn>
  [[nodiscard]] static consteval auto regex_trie_map() {
    static_assert(count_v > 0, "regex_trie_map requires at least one enumerated key");
    return regex_trie_map_impl<MapFn>(std::make_index_sequence<count_v>{});
  }

private:
  /**
   * @brief インデックス列から frozen_map を生成する
   *
   * @tparam V 値の型
   * @tparam Values 列挙キーに対応する値
   * @tparam Is インデックス列
   * @return frozen_map<V, enumerated_keys_[Is]...> 生成したマップ
   */
  template <typename V, V... Values, std::size_t... Is>
  static consteval auto to_frozen_map_impl(std::index_sequence<Is...>)
    -> frozen_map<V, enumerated_keys_[Is]...> {
    return frozen_map<V, enumerated_keys_[Is]...>{
      std::array<V, count_v>{ Values... }
    };
  }

  /**
   * @brief インデックス列から frozen_set を生成する
   *
   * @tparam Is インデックス列
   * @return frozen_set<enumerated_keys_[Is]...> 生成したセット
   */
  template <std::size_t... Is>
  static consteval auto to_frozen_set_impl(std::index_sequence<Is...>)
    -> frozen_set<enumerated_keys_[Is]...> {
    return {};
  }

  /**
   * @brief インデックス列からラムダ評価済みの frozen_map を生成する
   *
   * @tparam MapFn キーから値を計算するラムダ
   * @tparam Is インデックス列
   * @return std::remove_cvref_t<decltype(MapFn(std::string_view{}))> を値型とする frozen_map
   */
  template <auto MapFn, std::size_t... Is>
  static consteval auto regex_map_impl(std::index_sequence<Is...>) -> frozen_map<std::remove_cvref_t<decltype(MapFn(std::string_view{}))>, enumerated_keys_[Is]...> {
    using V = std::remove_cvref_t<decltype(MapFn(std::string_view{}))>;
    return frozen_map<V, enumerated_keys_[Is]...>{
      std::array<V, count_v>{ MapFn(enumerated_keys_[Is].sv())... }
    };
  }

  /**
   * @brief インデックス列から frozen_trie_map を生成する
   *
   * @tparam V 値の型
   * @tparam Values 列挙キーに対応する値
   * @tparam Is インデックス列
   * @return frozen_trie_map<V, enumerated_keys_[Is]...> 生成したトライマップ
   */
  template <typename V, V... Values, std::size_t... Is>
  static consteval auto to_frozen_trie_map_impl(std::index_sequence<Is...>)
    -> frozen_trie_map<V, enumerated_keys_[Is]...> {
    return frozen_trie_map<V, enumerated_keys_[Is]...>{
      std::array<V, count_v>{ Values... }
    };
  }

  /**
   * @brief インデックス列から frozen_trie_set を生成する
   *
   * @tparam Is インデックス列
   * @return frozen_trie_set<enumerated_keys_[Is]...> 生成したトライセット
   */
  template <std::size_t... Is>
  static consteval auto to_frozen_trie_set_impl(std::index_sequence<Is...>)
    -> frozen_trie_set<enumerated_keys_[Is]...> {
    return {};
  }

  /**
   * @brief インデックス列からラムダ評価済みの frozen_trie_map を生成する
   *
   * @tparam MapFn キーから値を計算するラムダ
   * @tparam Is インデックス列
   * @return std::remove_cvref_t<decltype(MapFn(std::string_view{}))> を値型とする frozen_trie_map
   */
  template <auto MapFn, std::size_t... Is>
  static consteval auto regex_trie_map_impl(std::index_sequence<Is...>) -> frozen_trie_map<std::remove_cvref_t<decltype(MapFn(std::string_view{}))>, enumerated_keys_[Is]...> {
    using V = std::remove_cvref_t<decltype(MapFn(std::string_view{}))>;
    return frozen_trie_map<V, enumerated_keys_[Is]...>{
      std::array<V, count_v>{ MapFn(enumerated_keys_[Is].sv())... }
    };
  }
};

} // namespace frozenchars
