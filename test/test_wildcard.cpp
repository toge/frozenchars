#include "catch2/catch_all.hpp"

#include <type_traits>

#include "frozenchars/string.hpp"
#include "frozenchars/literals.hpp"
#include "frozenchars/wildcard.hpp"

#include <ranges>

using namespace frozenchars;
using namespace frozenchars::literals;

/** @brief ワイルドカードパターンマッチングのテスト。
    @details `*`, `?`, 文字集合, 代替パターン (alternatives) の各機能を検証する。
    @see frozenchars/wildcard.hpp */

TEST_CASE("wildcard: basic * matching") {
  REQUIRE(wildcard_match<"a*c">("abc"));
  REQUIRE(wildcard_match<"a*c">("axc"));
  REQUIRE(wildcard_match<"a*c">("ac"));
  REQUIRE(wildcard_match<"a*c">("abxc"));
  REQUIRE(wildcard_match<"a*c">("aabbbbbc"));
}

TEST_CASE("wildcard: simple glob greedy matcher") {
  REQUIRE(detail::wildcard_match_simple_glob<"a*b?c">("axbyc"));
  REQUIRE(detail::wildcard_match_simple_glob<"*suffix">("prefix_suffix"));
  REQUIRE(detail::wildcard_match_simple_glob<"file-??.txt">("file-ab.txt"));
  REQUIRE_FALSE(detail::wildcard_match_simple_glob<"a*b?c">("axbc"));
  REQUIRE_FALSE(detail::wildcard_match_simple_glob<"file-??.txt">("file-a.txt"));
}

TEST_CASE("wildcard: precomputed bracket metadata") {
  using plan = detail::wildcard_plan<"[!a-c\\-x]">;

  STATIC_REQUIRE(plan::close_brackets[0] == 8);
  STATIC_REQUIRE(plan::close_parens[0] == 9);
  STATIC_REQUIRE_FALSE(plan::char_class_tables[0][static_cast<unsigned char>('a')]);
  STATIC_REQUIRE_FALSE(plan::char_class_tables[0][static_cast<unsigned char>('b')]);
  STATIC_REQUIRE_FALSE(plan::char_class_tables[0][static_cast<unsigned char>('-')]);
  STATIC_REQUIRE_FALSE(plan::char_class_tables[0][static_cast<unsigned char>('x')]);
  STATIC_REQUIRE(plan::char_class_tables[0][static_cast<unsigned char>('z')]);
}

TEST_CASE("wildcard: precomputed alternative metadata") {
  using plan = detail::wildcard_plan<"(ab|cd|e(f|g))">;

  STATIC_REQUIRE(plan::close_parens[0] == 13);
  STATIC_REQUIRE(plan::close_parens[8] == 12);
  STATIC_REQUIRE(plan::first_branch[0] == 1);
  STATIC_REQUIRE(plan::next_branch[1] == 4);
  STATIC_REQUIRE(plan::next_branch[4] == 7);
  STATIC_REQUIRE(plan::next_branch[7] == plan::NO_BRANCH);
  STATIC_REQUIRE(plan::branch_end[1] == 3);
  STATIC_REQUIRE(plan::branch_end[4] == 6);
  STATIC_REQUIRE(plan::branch_end[7] == 13);
}

TEST_CASE("wildcard: nested alternative metadata keeps branch ends separate from iteration sentinel") {
  using plan = detail::wildcard_plan<"*(a|(bc|de))*">;

  STATIC_REQUIRE(plan::close_parens[1] == 11);
  STATIC_REQUIRE(plan::first_branch[1] == 2);
  STATIC_REQUIRE(plan::branch_end[2] == 3);
  STATIC_REQUIRE(plan::next_branch[2] == 4);
  STATIC_REQUIRE(plan::branch_end[4] == 11);
  STATIC_REQUIRE(plan::next_branch[4] == plan::NO_BRANCH);

  STATIC_REQUIRE(plan::close_parens[4] == 10);
  STATIC_REQUIRE(plan::first_branch[4] == 5);
  STATIC_REQUIRE(plan::branch_end[5] == 7);
  STATIC_REQUIRE(plan::next_branch[5] == 8);
  STATIC_REQUIRE(plan::branch_end[8] == 10);
  STATIC_REQUIRE(plan::next_branch[8] == plan::NO_BRANCH);
}

TEST_CASE("wildcard: precomputed fixed prefix metadata") {
  using literal_plan = detail::wildcard_plan<"abc*de">;
  using star_plan = detail::wildcard_plan<"*abc">;
  using set_plan = detail::wildcard_plan<"ab[cd]e">;

  STATIC_REQUIRE(literal_plan::fixed_prefix_length == 3);
  STATIC_REQUIRE(star_plan::fixed_prefix_length == 0);
  STATIC_REQUIRE(set_plan::fixed_prefix_length == 2);
}

TEST_CASE("wildcard: * non-matching") {
  REQUIRE_FALSE(wildcard_match<"a*c">("ab"));
  REQUIRE_FALSE(wildcard_match<"a*c">("abxd"));
  REQUIRE_FALSE(wildcard_match<"a*c">("xab"));
}

TEST_CASE("wildcard: basic ? matching") {
  REQUIRE(wildcard_match<"a?c">("abc"));
  REQUIRE(wildcard_match<"a?c">("axc"));
}

TEST_CASE("wildcard: ? non-matching") {
  REQUIRE_FALSE(wildcard_match<"a?c">("ac"));
  REQUIRE_FALSE(wildcard_match<"a?c">("abxc"));
}

TEST_CASE("wildcard: edge cases") {
  REQUIRE(wildcard_match<"*">("anything"));
  REQUIRE(wildcard_match<"*">(""));

  REQUIRE(wildcard_match<"">(""));
  REQUIRE_FALSE(wildcard_match<"">("a"));

  REQUIRE(wildcard_match<"a">("a"));
  REQUIRE_FALSE(wildcard_match<"a">("b"));
}

TEST_CASE("wildcard: combined * and ?") {
  REQUIRE(wildcard_match<"a*b?c">("axbyc"));
  REQUIRE_FALSE(wildcard_match<"a*b?c">("axbc"));
  REQUIRE_FALSE(wildcard_match<"a*b?c">("axby"));
}

TEST_CASE("wildcard: multiple *") {
  REQUIRE(wildcard_match<"**a">("ba"));
  REQUIRE(wildcard_match<"*a*">("xyzaxyz"));
  REQUIRE_FALSE(wildcard_match<"*a*">("xyzbyxyz"));
}

TEST_CASE("wildcard: runtime text") {
  auto text = std::string("hello world");

  REQUIRE(wildcard_match<"hello*">(text));
  REQUIRE(wildcard_match<"*world">(text));
  REQUIRE(wildcard_match<"hello*world">(text));
  REQUIRE_FALSE(wildcard_match<"goodbye*">(text));
  REQUIRE_FALSE(wildcard_match<"hello*earth">(text));
}

TEST_CASE("wildcard: runtime text with ?") {
  auto text = std::string("hello");

  REQUIRE(wildcard_match<"hell?">(text));
  REQUIRE_FALSE(wildcard_match<"hell?o">(text));
  REQUIRE_FALSE(wildcard_match<"hell">(text));
}

TEST_CASE("wildcard: longer patterns") {
  REQUIRE(wildcard_match<"*.txt">("file.txt"));
  REQUIRE_FALSE(wildcard_match<"*.txt">("file.pdf"));
  REQUIRE(wildcard_match<"file.*">("file.txt"));
  REQUIRE(wildcard_match<"f*.*">("file.txt"));
}

TEST_CASE("wildcard: escape sequences") {
  REQUIRE(wildcard_match<"a\\*b">("a*b"));
  REQUIRE_FALSE(wildcard_match<"a\\*b">("axb"));
  REQUIRE(wildcard_match<"a\\?b">("a?b"));
  REQUIRE_FALSE(wildcard_match<"a\\?b">("aab"));
  REQUIRE(wildcard_match<"\\\\">("\\"));
  REQUIRE(wildcard_match<"a\\[b">("a[b"));
}

TEST_CASE("wildcard: escaped bracket is not a negation marker") {
  using helper = detail::wildcard_to_regex_helper<"\\[!">;

  STATIC_REQUIRE(helper::can_delegate);
  STATIC_REQUIRE(helper::regex_pattern.sv() == "\\[!");
  REQUIRE(wildcard_match<"\\[!">("[!"));
  REQUIRE_FALSE(wildcard_match<"\\[!">("!"));
}


TEST_CASE("wildcard: character sets") {
  REQUIRE(wildcard_match<"[abc]">("a"));
  REQUIRE(wildcard_match<"[abc]">("b"));
  REQUIRE(wildcard_match<"[abc]">("c"));
  REQUIRE_FALSE(wildcard_match<"[abc]">("d"));
  REQUIRE_FALSE(wildcard_match<"[abc]">("ab"));
  REQUIRE_FALSE(wildcard_match<"[abc]">(""));
}

TEST_CASE("wildcard: negated character sets") {
  REQUIRE(wildcard_match<"[!abc]">("d"));
  REQUIRE(wildcard_match<"[!abc]">("x"));
  REQUIRE_FALSE(wildcard_match<"[!abc]">("a"));
  REQUIRE_FALSE(wildcard_match<"[!abc]">("b"));
  REQUIRE_FALSE(wildcard_match<"[!abc]">("c"));
}

TEST_CASE("wildcard: sets with * and ?") {
  REQUIRE(wildcard_match<"file[0-9].txt">("file0.txt"));
  REQUIRE(wildcard_match<"file[0-9].txt">("file9.txt"));
  REQUIRE(wildcard_match<"a[xyz]c">("axc"));
  REQUIRE(wildcard_match<"a[xyz]c">("azc"));
  REQUIRE_FALSE(wildcard_match<"a[xyz]c">("abc"));
  REQUIRE(wildcard_match<"*[xyz]*">("prefix_z_suffix"));
  REQUIRE_FALSE(wildcard_match<"*[xyz]*">("abc_def_ghi"));
}

TEST_CASE("wildcard: alternatives") {
  REQUIRE(wildcard_match<"(ab|cd)">("ab"));
  REQUIRE(wildcard_match<"(ab|cd)">("cd"));
  REQUIRE_FALSE(wildcard_match<"(ab|cd)">("ac"));
  REQUIRE_FALSE(wildcard_match<"(ab|cd)">("abc"));
}

TEST_CASE("wildcard: alternatives with more branches") {
  REQUIRE(wildcard_match<"(a|b|c)">("a"));
  REQUIRE(wildcard_match<"(a|b|c)">("b"));
  REQUIRE(wildcard_match<"(a|b|c)">("c"));
  REQUIRE_FALSE(wildcard_match<"(a|b|c)">("d"));
}

TEST_CASE("wildcard: alternatives with surrounding pattern") {
  REQUIRE(wildcard_match<"prefix_(ab|cd)_suffix">("prefix_ab_suffix"));
  REQUIRE(wildcard_match<"prefix_(ab|cd)_suffix">("prefix_cd_suffix"));
  REQUIRE_FALSE(wildcard_match<"prefix_(ab|cd)_suffix">("prefix_xy_suffix"));
  REQUIRE(wildcard_match<"*(ab|cd)*">("xyz_ab_xyz"));
  REQUIRE(wildcard_match<"*(ab|cd)*">("cd"));
  REQUIRE_FALSE(wildcard_match<"*(ab|cd)*">("xy"));
}

TEST_CASE("wildcard: alternatives with * and ?") {
  REQUIRE(wildcard_match<"(ab|cd)e?">("abex"));
  REQUIRE(wildcard_match<"(ab|cd)e?">("cdey"));
  REQUIRE_FALSE(wildcard_match<"(ab|cd)e?">("abe"));
  REQUIRE_FALSE(wildcard_match<"(ab|cd)e?">("cdexy"));
}

TEST_CASE("wildcard: alternatives with sets") {
  REQUIRE(wildcard_match<"([abc]|xyz)">("a"));
  REQUIRE(wildcard_match<"([abc]|xyz)">("xyz"));
  REQUIRE_FALSE(wildcard_match<"([abc]|xyz)">("d"));
}

TEST_CASE("wildcard: alternatives with nested alternatives") {
  REQUIRE(wildcard_match<"(a|(bc|de))">("a"));
  REQUIRE(wildcard_match<"(a|(bc|de))">("bc"));
  REQUIRE(wildcard_match<"(a|(bc|de))">("de"));
  REQUIRE_FALSE(wildcard_match<"(a|(bc|de))">("bd"));
}

TEST_CASE("wildcard: runtime nested alternatives after star use metadata matcher") {
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"*(a|(bc|de))*">::can_delegate);

  auto const positive = std::string{"zzdezz"};
  auto const negative = std::string{"zzbdzz"};

  REQUIRE(wildcard_match<"*(a|(bc|de))*">(positive));
  REQUIRE_FALSE(wildcard_match<"*(a|(bc|de))*">(negative));
}

TEST_CASE("wildcard: empty alternatives and empty sets are not delegated") {
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"()">::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"(|a)">::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"(a|)">::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"(a||b)">::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"[]">::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"[-a]">::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<"[a-]">::can_delegate);

  // 通常の文字集合と代替は委譲できる
  STATIC_REQUIRE(detail::wildcard_to_regex_helper<"[abc]">::can_delegate);
  STATIC_REQUIRE(detail::wildcard_to_regex_helper<"(a|b)">::can_delegate);
}

TEST_CASE("wildcard: unbalanced alternatives") {
  // 対応の取れていない '(' はリテラルとして扱われる
  REQUIRE(wildcard_match<"(ab">("(ab"));
  REQUIRE_FALSE(wildcard_match<"(ab">("ab"));

  // 入れ子の対応の取れていない '('
  REQUIRE(wildcard_match<"((ab">("((ab"));
  REQUIRE_FALSE(wildcard_match<"((ab">("(ab"));
}

TEST_CASE("wildcard: unbalanced bracket stays literal") {
  REQUIRE(wildcard_match<"[ab">("[ab"));
  REQUIRE_FALSE(wildcard_match<"[ab">("a"));
}

TEST_CASE("wildcard: character class characters are not group syntax") {
  static_assert(wildcard_match<"*([a|b])">("xa"));
  static_assert(wildcard_match<"*([a|b])">("x|"));
  static_assert(!wildcard_match<"*([a|b])">("xc"));
  static_assert(!wildcard_match<"*([a|b])">("xb]"));
  static_assert(wildcard_match<"*([)])">("x)"));
  static_assert(wildcard_match<"*([(])">("x("));
  static_assert(wildcard_match<"*([(]|a)">("xa"));
  static_assert(wildcard_match<"*([(]|a)">("x("));
  static_assert(!wildcard_match<"*([(]|a)">("xb"));
  static_assert(wildcard_match<"*([)]|a)">("xa"));
  static_assert(wildcard_match<"*([)]|a)">("x)"));
  static_assert(!wildcard_match<"*([)]|a)">("xb"));
  auto const r = wildcard_find<"([a|b])">("a");
  REQUIRE(r.has_value());
  REQUIRE(*r == "a");
}

TEST_CASE("wildcard_find: basic * matching") {
  auto r = wildcard_find<"a*c">("xxabcxx");
  REQUIRE(r.has_value());
  REQUIRE(*r == "abc");
}

TEST_CASE("wildcard_find: simple glob keeps shortest non-empty match") {
  auto const r = wildcard_find<"*world">("hello world");
  REQUIRE(r.has_value());
  REQUIRE(*r == "hello world");
}

TEST_CASE("wildcard_find: simple glob helper keeps shortest non-empty match") {
  auto const r = detail::wildcard_find_simple_glob<"a*">("baaa");
  REQUIRE(r.has_value());
  REQUIRE(*r == "a");
}

TEST_CASE("wildcard_find: first start wins even for greedy-capable patterns") {
  auto const text = std::string_view{"baaa"};
  auto const r = wildcard_find<"a*">(text);
  REQUIRE(r.has_value());
  REQUIRE(*r == "a");
  REQUIRE(r->data() == text.data() + 1);
}

TEST_CASE("wildcard_find: first match position") {
  auto r = wildcard_find<"abc">("abcabcabc");
  REQUIRE(r.has_value());
  REQUIRE(*r == "abc");
  REQUIRE(r->data() == std::string_view{"abcabcabc"}.data());
}

TEST_CASE("wildcard_find: no match") {
  REQUIRE_FALSE(wildcard_find<"abc">("xxxxx").has_value());
  REQUIRE_FALSE(wildcard_find<"a?c">("ac").has_value());
  REQUIRE_FALSE(wildcard_find<"*">("hello").has_value());
}

TEST_CASE("wildcard_find: edge cases") {
  REQUIRE_FALSE(wildcard_find<"">("").has_value());
  REQUIRE_FALSE(wildcard_find<"">("a").has_value());
  REQUIRE_FALSE(wildcard_find<"a">("").has_value());
  REQUIRE(wildcard_find<"a">("a")->size() == 1);
}

TEST_CASE("wildcard_find: ? matching") {
  auto r = wildcard_find<"a?c">("xabcyaac");
  REQUIRE(r.has_value());
  REQUIRE(*r == "abc");
}

TEST_CASE("wildcard_find: runtime text") {
  auto text = std::string("hello world");
  auto r = wildcard_find<"hello">(text);
  REQUIRE(r.has_value());
  REQUIRE(*r == "hello");
  auto r2 = wildcard_find<"*world">(text);
  REQUIRE(r2.has_value());
  REQUIRE(*r2 == "hello world");
}

TEST_CASE("wildcard_find: character sets") {
  auto r = wildcard_find<"[abc]">("xyzcba");
  REQUIRE(r.has_value());
  REQUIRE(*r == "c");
}

TEST_CASE("wildcard_find: negated character sets") {
  auto r = wildcard_find<"[!abc]">("aaxby");
  REQUIRE(r.has_value());
  REQUIRE(*r == "x");
}

TEST_CASE("wildcard_find: alternatives") {
  auto r = wildcard_find<"(ab|cd)">("xyzcdab");
  REQUIRE(r.has_value());
  REQUIRE(*r == "cd");
}

TEST_CASE("wildcard_find_all: multiple matches") {
  auto count = 0;
  for (auto sv : wildcard_find_all<"abc">("abcabcabc")) {
    ++count;
    REQUIRE(sv == "abc");
  }
  REQUIRE(count == 3);
}

TEST_CASE("wildcard_find_all: multiple matches with ?") {
  auto expected = std::array{"abc", "aac", "azc"};
  auto i = 0;
  for (auto sv : wildcard_find_all<"a?c">("xabcyaaczazc")) {
    REQUIRE(sv == expected[i++]);
  }
  REQUIRE(i == 3);
}

TEST_CASE("wildcard_find_all: constexpr iteration") {
  constexpr auto result = []() consteval {
    auto matches = std::array<std::string_view, 3>{};
    auto count = size_t{0};
    for (auto sv : wildcard_find_all<"a?c">("xabcyaaczazc")) {
      matches[count++] = sv;
    }
    return std::pair{matches, count};
  }();
  STATIC_REQUIRE(result.second == 3);
  STATIC_REQUIRE(result.first[0] == "abc");
  STATIC_REQUIRE(result.first[1] == "aac");
  STATIC_REQUIRE(result.first[2] == "azc");
}

TEST_CASE("wildcard_find_all: no matches") {
  auto count = 0;
  for ([[maybe_unused]] auto _ : wildcard_find_all<"abc">("xxxxx")) ++count;
  REQUIRE(count == 0);
}

TEST_CASE("wildcard_find_all: non-overlapping") {
  // "aaaa" 内の "aa" は重複なしで2つ見つかる
  auto count = 0;
  for ([[maybe_unused]] auto _ : wildcard_find_all<"aa">("aaaa")) ++count;
  REQUIRE(count == 2);
}

TEST_CASE("wildcard_find_all: simple glob keeps non-overlapping shortest matches") {
  auto const expected = std::array{"aa", "aa"};
  auto i = 0;
  for (auto sv : wildcard_find_all<"aa*">("aaaa")) {
    REQUIRE(sv == expected[i++]);
  }
  REQUIRE(i == 2);
}

TEST_CASE("wildcard_find_all: edge cases") {
  auto count = 0;
  for ([[maybe_unused]] auto _ : wildcard_find_all<"">("")) ++count;
  REQUIRE(count == 0);

  count = 0;
  for ([[maybe_unused]] auto _ : wildcard_find_all<"">("abc")) ++count;
  REQUIRE(count == 0);

  count = 0;
  for ([[maybe_unused]] auto _ : wildcard_find_all<"a">("")) ++count;
  REQUIRE(count == 0);
}

TEST_CASE("wildcard_find_all: runtime text") {
  auto text = std::string("ab_ab_ab");
  auto count = 0;
  for (auto sv : wildcard_find_all<"ab">(text)) {
    ++count;
    REQUIRE(sv == "ab");
  }
  REQUIRE(count == 3);
}

TEST_CASE("wildcard_find_all: character sets") {
  auto expected = std::array{"c", "b", "a"};
  auto i = 0;
  for (auto sv : wildcard_find_all<"[abc]">("dcbad")) {
    REQUIRE(sv == expected[i++]);
  }
  REQUIRE(i == 3);
}

TEST_CASE("wildcard_find: shortest non-empty match with empty/ordered alternatives") {
  auto const empty_first = wildcard_find<"(|a)">("a");
  REQUIRE(empty_first.has_value());
  REQUIRE(*empty_first == "a");

  auto const star_empty = wildcard_find<"*(|a)">("a");
  REQUIRE(star_empty.has_value());
  REQUIRE(*star_empty == "a");

  auto const longer_first = wildcard_find<"(ab|a)">("ab");
  REQUIRE(longer_first.has_value());
  REQUIRE(*longer_first == "a");
}

TEST_CASE("wildcard_find: alternatives after consumed prefix keep shortest match") {
  constexpr auto a = wildcard_find<"a(|b)">("ab");
  static_assert(a.has_value() && *a == "a");
  REQUIRE(a.has_value());
  REQUIRE(*a == "a");
  constexpr auto b = wildcard_find<"a(b|)">("ab");
  static_assert(b.has_value() && *b == "a");
  REQUIRE(b.has_value());
  REQUIRE(*b == "a");
  constexpr auto c = wildcard_find<"(a|b)(|c)">("ac");
  static_assert(c.has_value() && *c == "a");
  REQUIRE(c.has_value());
  REQUIRE(*c == "a");
  constexpr auto d = wildcard_find<"(|a)(|b)">("ab");
  static_assert(d.has_value() && *d == "a");
  REQUIRE(d.has_value());
  REQUIRE(*d == "a");
  auto const all = std::array<std::string_view, 2>{"a", "a"};
  auto i = 0uz;
  for (auto sv : wildcard_find_all<"a(|a)">("aa")) {
    REQUIRE(sv == all[i++]);
  }
  REQUIRE(i == all.size());
}

TEST_CASE("wildcard_find: star alternatives choose shortest overall end") {
  constexpr auto a = wildcard_find<"*(abc|b)">("abc");
  static_assert(a.has_value() && *a == "ab");
  REQUIRE(a.has_value());
  REQUIRE(*a == "ab");
  constexpr auto b = wildcard_find<"*a(abcd|b)">("aabcd");
  static_assert(b.has_value() && *b == "aab");
  REQUIRE(b.has_value());
  REQUIRE(*b == "aab");
  constexpr auto leading_miss = wildcard_find<"*(|a)">("ba");
  static_assert(leading_miss.has_value() && *leading_miss == "ba");
  REQUIRE(leading_miss.has_value());
  REQUIRE(*leading_miss == "ba");
  REQUIRE_FALSE(wildcard_find<"*(|a)">("b").has_value());
  constexpr auto grouped_star = wildcard_find<"(*)">("hello");
  static_assert(!grouped_star.has_value());
  REQUIRE_FALSE(grouped_star.has_value());
  constexpr auto many_stars = wildcard_find<"*a*a*a*a*a*a*a*a*a*ab">("aaaaaaaaaaaaaaaaaaaaaaaaaaaaab");
  static_assert(many_stars.has_value() && many_stars->size() == 30);
  REQUIRE(many_stars.has_value());
  REQUIRE(many_stars->size() == 30);
  constexpr auto nested_empty = wildcard_find<"((|a))">("a");
  static_assert(nested_empty.has_value() && *nested_empty == "a");
  REQUIRE(nested_empty.has_value());
  REQUIRE(*nested_empty == "a");
  constexpr auto nested_empty_tail = wildcard_find<"((a|))">("a");
  static_assert(nested_empty_tail.has_value() && *nested_empty_tail == "a");
  REQUIRE(nested_empty_tail.has_value());
  REQUIRE(*nested_empty_tail == "a");
  constexpr auto nested_branch = wildcard_find<"((|a)|ab)">("ab");
  static_assert(nested_branch.has_value() && *nested_branch == "a");
  REQUIRE(nested_branch.has_value());
  REQUIRE(*nested_branch == "a");
  constexpr auto nested_seq = wildcard_find<"((|a)(|b))">("ab");
  static_assert(nested_seq.has_value() && *nested_seq == "a");
  REQUIRE(nested_seq.has_value());
  REQUIRE(*nested_seq == "a");
  constexpr auto grouped_star_suffix = wildcard_find<"(*)*">("hello");
  static_assert(!grouped_star_suffix.has_value());
  REQUIRE_FALSE(grouped_star_suffix.has_value());
  constexpr auto grouped_two_stars = wildcard_find<"(*)(*)">("hello");
  static_assert(!grouped_two_stars.has_value());
  REQUIRE_FALSE(grouped_two_stars.has_value());
  constexpr auto grouped_star_empty_suffix = wildcard_find<"(*)(|a)">("b");
  static_assert(!grouped_star_empty_suffix.has_value());
  REQUIRE_FALSE(grouped_star_empty_suffix.has_value());
  constexpr auto grouped_star_alt = wildcard_find<"(*)(|a)">("ba");
  static_assert(grouped_star_alt.has_value() && *grouped_star_alt == "ba");
  REQUIRE(grouped_star_alt.has_value());
  REQUIRE(*grouped_star_alt == "ba");
  auto const nested_suffix = wildcard_find<"((|a))(|c)">("a");
  REQUIRE(nested_suffix.has_value());
  REQUIRE(*nested_suffix == "a");
  auto const nested_suffix_b = wildcard_find<"((|a))(|b)">("ab");
  REQUIRE(nested_suffix_b.has_value());
  REQUIRE(*nested_suffix_b == "a");
  auto const nested_star_suffix = wildcard_find<"((|a))*">("a");
  REQUIRE(nested_star_suffix.has_value());
  REQUIRE(*nested_star_suffix == "a");
  auto const nested_seq_suffix = wildcard_find<"((|a)(|b))(|c)">("ab");
  REQUIRE(nested_seq_suffix.has_value());
  REQUIRE(*nested_seq_suffix == "a");
  auto const nested_star_alt_suffix = wildcard_find<"((*|a))(|b)">("ab");
  REQUIRE(nested_star_alt_suffix.has_value());
  REQUIRE(*nested_star_alt_suffix == "a");
  auto const nested_star_alt_miss = wildcard_find<"((*|a))(|b)">("xb");
  REQUIRE(nested_star_alt_miss.has_value());
  REQUIRE(*nested_star_alt_miss == "xb");
  auto const nested_star_alt_none = wildcard_find<"((*|a))(|b)">("x");
  REQUIRE_FALSE(nested_star_alt_none.has_value());
  auto const nested_star_alone = wildcard_find<"((a|*))*">("x");
  REQUIRE_FALSE(nested_star_alone.has_value());
  auto const nested_optional_star = wildcard_find<"((|a)*)(|b)">("xb");
  REQUIRE(nested_optional_star.has_value());
  REQUIRE(*nested_optional_star == "xb");
  auto const nested_optional_star_none = wildcard_find<"((|a)*)*">("x");
  REQUIRE_FALSE(nested_optional_star_none.has_value());
  auto const nonempty_shortest = wildcard_find<"(a|ab)(bcd|c)">("abcd");
  REQUIRE(nonempty_shortest.has_value());
  REQUIRE(*nonempty_shortest == "abc");
  auto const nested_nonempty_shortest = wildcard_find<"((a|ab)(bcd|c))">("abcd");
  REQUIRE(nested_nonempty_shortest.has_value());
  REQUIRE(*nested_nonempty_shortest == "abc");
  REQUIRE_FALSE(wildcard_find<"*(|ab)">("a").has_value());
  auto const star_empty_alt = wildcard_find<"*(|ab)">("ab");
  REQUIRE(star_empty_alt.has_value());
  REQUIRE(*star_empty_alt == "ab");
  auto const star_empty_tail = wildcard_find<"*(ab|)">("ab");
  REQUIRE(star_empty_tail.has_value());
  REQUIRE(*star_empty_tail == "ab");
  auto const grouped_star_empty_alt = wildcard_find<"(*)(|ab)">("ab");
  REQUIRE(grouped_star_empty_alt.has_value());
  REQUIRE(*grouped_star_empty_alt == "ab");
  auto const star_empty_alt_short = wildcard_find<"*(|abc|b)">("abc");
  REQUIRE(star_empty_alt_short.has_value());
  REQUIRE(*star_empty_alt_short == "ab");
  REQUIRE(wildcard_match<"((a|b)*)c">("abc"));
  REQUIRE_FALSE(wildcard_match<"((a|b)*)c">("ab"));
  REQUIRE_FALSE(wildcard_match<"((a|b)*)c">("abcx"));
  REQUIRE(wildcard_match<"(a*)(b*)c">("aabbc"));
  REQUIRE_FALSE(wildcard_match<"(a*)(b*)c">("aabb"));
  REQUIRE(wildcard_match<"((|a)*)(|b)">("ab"));
  auto const long_text = std::string(120, 'a') + "b";
  auto const long_literal = wildcard_find<"*a*a*a*a*a*a*a*a*a*ab">(long_text);
  REQUIRE(long_literal.has_value());
  REQUIRE(long_literal->size() == long_text.size());
  auto const long_class = wildcard_find<"*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*ab">(long_text);
  REQUIRE(long_class.has_value());
  REQUIRE(long_class->size() == long_text.size());
}

TEST_CASE("wildcard_find: leading star alternatives skip empty current-start match") {
  constexpr auto r = wildcard_find<"*(a|)">(std::string_view{"ba"});
  static_assert(r.has_value() && *r == "ba");
  REQUIRE(r.has_value());
  REQUIRE(*r == "ba");

  constexpr auto r2 = wildcard_find<"*(|a)">(std::string_view{"xa"});
  static_assert(r2.has_value() && *r2 == "xa");
  REQUIRE(r2.has_value());
  REQUIRE(*r2 == "xa");

  REQUIRE_FALSE(wildcard_find<"*(a|)">(std::string_view{"bb"}).has_value());
  REQUIRE_FALSE(wildcard_find<"*(|a)">(std::string_view{"b"}).has_value());
}

TEST_CASE("wildcard_find_all: leading star alternatives keep later non-empty matches") {
  auto expected = std::array{"ba", "ba"};
  auto i = 0;
  for (auto sv : wildcard_find_all<"*(a|)">(std::string_view{"baba"})) {
    REQUIRE(sv == expected[i++]);
  }
  REQUIRE(i == 2);
}

TEST_CASE("wildcard_find_all: iterator satisfies input_range") {
  auto r = wildcard_find_all<"a">("aba");
  STATIC_REQUIRE(std::ranges::input_range<decltype(r)>);
  REQUIRE(std::ranges::distance(r) == 2);

  auto it = r.begin();
  auto old = it++;
  REQUIRE(*old == "a");
  REQUIRE(*it == "a");
}

TEST_CASE("wildcard: adaptor accepts runtime FrozenString") {
  auto runtime_text = "abc"_fs;
  REQUIRE(ops::wildcard_adaptor<"a*">{}(runtime_text));
  REQUIRE_FALSE(ops::wildcard_adaptor<"b*">{}(runtime_text));
}

TEST_CASE("wildcard: trailing escape in bracket metadata stays in bounds") {
  STATIC_REQUIRE(detail::find_matching_close_bracket<"[a\\">(0) == 3);
  STATIC_REQUIRE(detail::find_matching_close_bracket<"[a\\]">(0) == 4);
}

TEST_CASE("wildcard: suffix patterns use memoization for backtracking") {
  constexpr auto pattern = "*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[q]*z"_fs;
  constexpr auto failing_text = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"_fs;
  constexpr auto text = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaqz"_fs;
  static_assert(!wildcard_match<pattern>(failing_text));
  static_assert(wildcard_match<pattern>(text));
  REQUIRE_FALSE(wildcard_match<pattern>(failing_text.sv()));
  REQUIRE(wildcard_match<pattern>(text.sv()));
  REQUIRE(wildcard_match<pattern>(std::string(48, 'a') + "qz"));
  REQUIRE_FALSE(wildcard_match<pattern>(std::string(48, 'a') + "z"));
}

TEST_CASE("wildcard: alternatives without star use memoization") {
  constexpr auto pattern = "(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)z"_fs;
  STATIC_CHECK(detail::wildcard_needs_memo_v<pattern>);
  STATIC_CHECK(!wildcard_match<pattern>("aaaaaaaaaaaaaaaa"_fs));
  STATIC_CHECK(wildcard_match<pattern>("aaaaaaaaz"_fs));
  STATIC_CHECK(wildcard_match<pattern>("aaaaaaaaaaaaaaaaz"_fs));

  // 後続サフィックス付きの長い括弧列でもメモ化が効くことを確認する
  constexpr auto pattern20 = "(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)z"_fs;
  STATIC_CHECK(detail::wildcard_needs_memo_v<pattern20>);
  STATIC_CHECK(!wildcard_match<pattern20>("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"_fs));
  STATIC_CHECK(wildcard_match<pattern20>("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaz"_fs));
}

TEST_CASE("wildcard: nested groups with suffix use memoization") {
  constexpr auto pattern = "((a*|b*)c|d)e"_fs;
  STATIC_CHECK(detail::wildcard_needs_memo_v<pattern>);
  REQUIRE(wildcard_match<pattern>("aaace"_fs));
  REQUIRE(wildcard_match<pattern>("bbbce"_fs));
  REQUIRE(wildcard_match<pattern>("de"_fs));
  REQUIRE_FALSE(wildcard_match<pattern>("aaacf"_fs));

  constexpr auto nested = "(((a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa)(a|aa))c|d)e"_fs;
  STATIC_CHECK(detail::wildcard_needs_memo_v<nested>);
  REQUIRE(wildcard_match<nested>("aaaaaaaaaaaaaaaace"_fs));
  REQUIRE(wildcard_match<nested>("de"_fs));
  REQUIRE_FALSE(wildcard_match<nested>("aaaaaaaaaaaaaaaacf"_fs));
}

TEST_CASE("wildcard_find_all: alternatives") {
  auto expected = std::array{"ab", "cd"};
  auto i = 0;
  for (auto sv : wildcard_find_all<"(ab|cd)">("xyzabcd")) {
    REQUIRE(sv == expected[i++]);
  }
  REQUIRE(i == 2);
}

TEST_CASE("wildcard: character class escapes and ranges match across paths") {
  static_assert(wildcard_match<"[\\q]*">("q"));
  static_assert(wildcard_match<"[\\q]">("q"));
  static_assert(!wildcard_match<"[\\q]">("\\"));
  static_assert(wildcard_match<"[z-aa]*">("a"));
  static_assert(wildcard_match<"[z-aa]">("a"));
  static_assert(!wildcard_match<"[z-aa]">("z"));
  static_assert(!wildcard_match<"[z-aa]">("m"));
  static_assert(detail::wildcard_to_regex_helper<"[\\--a]">::can_delegate);
  static_assert(wildcard_match<"[\\--a]">("a"));
  static_assert(wildcard_match<"[\\--a]">("-"));
  static_assert(detail::wildcard_to_regex_helper<"[A-\\]]">::can_delegate);
  static_assert(wildcard_match<"[A-\\]]">("A"));
  static_assert(detail::wildcard_to_regex_helper<"[\\^a]">::can_delegate);
  static_assert(wildcard_match<"[\\^a]">("^"));
  static_assert(wildcard_match<"[\\^a]">("a"));
  static_assert(!wildcard_match<"[\\^a]">("b"));
  static_assert(std::is_signed_v<char> == !detail::wildcard_to_regex_helper<"[a-\x80]">::can_delegate);
  static_assert(wildcard_match<"[a-\x80]*">("a"));
  static_assert(wildcard_match<"[a-\x80]*">("\x80"));
  static_assert(wildcard_match<"[a-\x80]">("a"));
  static_assert(wildcard_match<"[a-\x80]">("\x80"));
  static_assert(detail::wildcard_to_regex_helper<"[[!]">::can_delegate);
  static_assert(wildcard_match<"[[!]*">("!"));
  static_assert(wildcard_match<"[[!]">("!"));
  static_assert(wildcard_match<"[[!]">("["));
  static_assert(!wildcard_match<"[[!]*">("^"));
  static_assert(!wildcard_match<"[[!]">("^"));
  static_assert(!detail::wildcard_to_regex_helper<"[\x80-a]">::can_delegate);
  static_assert(!detail::wildcard_to_regex_helper<"[a-b--e]">::can_delegate);
  static_assert(!wildcard_match<"[a-b--e]*">("0"));
  static_assert(!wildcard_match<"[a-b--e]">("0"));
}

TEST_CASE("wildcard: [!...] negation matches punctuation (no regex delegation)") {
  using frozenchars::wildcard_match;
  static_assert(wildcard_match<"[!a-z]">("-"));
  static_assert(wildcard_match<"a[!b]c">("a-c"));
  static_assert(!wildcard_match<"a[!b]c">("abc"));
  static_assert(wildcard_match<"*[!a-z]">("x-"));
}

TEST_CASE("wildcard: suffix fast-reject must not reuse middle characters") {
  using frozenchars::wildcard_match;
  static_assert(!wildcard_match<"[ab]x*x">("ax"));
  static_assert(!wildcard_match<"(a|b)x*x">("ax"));
  static_assert(!wildcard_match<"a[bc]*c">("ac"));
  static_assert(wildcard_match<"[ab]x*x">("axx"));
  static_assert(wildcard_match<"a[bc]*c">("abzzc"));
}

TEST_CASE("wildcard: regex metacharacters are literals in glob patterns") {
  using frozenchars::wildcard_match;
  static_assert(wildcard_match<"{a}">("{a}"));
  static_assert(wildcard_match<"a+b">("a+b"));
  static_assert(!wildcard_match<"a+b">("aab"));
  static_assert(wildcard_match<"^a$">("^a$"));
}

TEST_CASE("wildcard: backtracking over many stars stays bounded") {
  // `*` の後ろに文字クラスが続くと素朴なバックトレッキングは `*` の個数に対して
  // 指数的に増える。ここでは失敗状態をメモ化してコンパイル時のステップ数を
  // 抑えており、このテストのコンパイル自体が回帰ガードになる。
  constexpr auto ten_stars = "*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[q]"_fs;
  constexpr auto text = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"_fs;

  static_assert(!wildcard_match<ten_stars>(text));
  REQUIRE_FALSE(wildcard_match<ten_stars>(text.sv()));

  // 実際にマッチするケースも同じ道を通る
  constexpr auto matching = "*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]*[a]"_fs;
  static_assert(wildcard_match<matching>(text));
  REQUIRE(wildcard_match<matching>(text.sv()));
  REQUIRE(wildcard_match<matching>(std::string(200, 'a')));
}

TEST_CASE("wildcard_match - グループ内の '*' と後続の照合", "[wildcard]") {
  // 最後の '*' がグループ内にある場合、')' 以降を純リテラルのサフィックスとみなさない
  static_assert(wildcard_match<"(y|x*)"_fs>("y"));
  static_assert(wildcard_match<"(a*)b"_fs>("ab"));
  static_assert(wildcard_match<"(*)"_fs>("abc"));
  static_assert(wildcard_match<"(x*|y)"_fs>("y"));
  static_assert(wildcard_match<"a[*]b"_fs>("a*b"));
  static_assert(!wildcard_match<"a[*]b"_fs>("axb"));

  // 分岐内の '*' は後続が失敗したら長く伸ばして再試行する
  static_assert(wildcard_match<"(a*)?"_fs>("aXY"));
  static_assert(wildcard_match<"\\q(a*)b"_fs>("qaXb"));
  static_assert(wildcard_match<"\\q(x*|y)"_fs>("qxx"));
  static_assert(wildcard_match<"(a|ab)c"_fs>("abc"));
  static_assert(wildcard_match<"((a|ab))c"_fs>("abc"));
  static_assert(!wildcard_match<"(a*)b"_fs>("ac"));

  REQUIRE(wildcard_match<"(a*)b"_fs>(std::string_view{"aXXb"}));
  REQUIRE(wildcard_find<"(a*)b"_fs>(std::string_view{"zzaXbzz"}).has_value());
}

TEST_CASE("wildcard_match - プレフィックスとサフィックスが重複する入力", "[wildcard]") {
  // 固定プレフィックスとサフィックスが同じ文字を共有してはならない
  static_assert(!wildcard_match<"ab(x|)*bc"_fs>("abc"));
  static_assert(!wildcard_match<"ab*bc"_fs>("abc"));
  static_assert(wildcard_match<"ab*bc"_fs>("abbc"));
  static_assert(wildcard_match<"ab(x|)*bc"_fs>("abbc"));
  static_assert(wildcard_match<"ab(x|)*bc"_fs>("abxbc"));
  REQUIRE_FALSE(wildcard_match<"ab(x|)*bc"_fs>(std::string_view{"abc"}));
}

TEST_CASE("wildcard: large expansions without * or ? use native matcher") {
  // 展開数が委譲上限 WILDCARD_REGEX_MAX_STRINGS=128 を超えるパターン
  constexpr auto triple_class = "[a-z][a-z][a-z]"_fs;
  constexpr auto thirteen_alts = "(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)"_fs;
  constexpr auto seven_alts = "(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)"_fs;
  constexpr auto eight_alts = "(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)"_fs;

  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<triple_class>::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<thirteen_alts>::can_delegate);
  STATIC_REQUIRE(detail::wildcard_to_regex_helper<seven_alts>::can_delegate);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<eight_alts>::can_delegate);

  // 上限ちょうどは frozen_regex 委譲、上限 + 1 はネイティブマッチャ
  STATIC_REQUIRE(detail::wildcard_regex_expansion_counter<seven_alts>::count_alt(0).count == 128uz);
  STATIC_REQUIRE(detail::wildcard_regex_expansion_counter<eight_alts>::count_alt(0).count == 129uz);
  static_assert(wildcard_match<seven_alts>("aaaaaaa"));
  static_assert(wildcard_match<seven_alts>("abababa"));
  static_assert(!wildcard_match<seven_alts>("ccccccc"));
  static_assert(wildcard_match<eight_alts>("aaaaaaaa"));
  static_assert(!wildcard_match<eight_alts>("cccccccc"));

  static_assert(wildcard_match<triple_class>("abc"));
  static_assert(wildcard_match<triple_class>("zzz"));
  static_assert(!wildcard_match<triple_class>("ab"));
  static_assert(!wildcard_match<triple_class>("abcd"));
  static_assert(!wildcard_match<triple_class>("aBc"));

  REQUIRE(wildcard_match<triple_class>("abc"));
  REQUIRE_FALSE(wildcard_match<triple_class>("aBc"));
  REQUIRE(wildcard_match<thirteen_alts>("aaaaaaaaaaaaa"));
  REQUIRE(wildcard_match<thirteen_alts>("ababababababa"));
  REQUIRE_FALSE(wildcard_match<thirteen_alts>("aaaaaaaaaaaa"));
  REQUIRE_FALSE(wildcard_match<thirteen_alts>("aaaaaaaaaaaaB"));

  // 加算の飽和・プレフィックス付きフォールバック・文字クラス内エスケープ範囲
  constexpr auto sum_overflow = "(a|(a|b)(a|b)(a|b)(a|b)(a|b)(a|b)(a|b))"_fs;
  STATIC_REQUIRE(detail::wildcard_regex_expansion_counter<sum_overflow>::count_alt(0).count == 129uz);
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<sum_overflow>::can_delegate);
  static_assert(wildcard_match<sum_overflow>("aaaaaaa"));
  static_assert(!wildcard_match<sum_overflow>("ccccccc"));
  constexpr auto prefixed = "foo[a-z][a-z][a-z]"_fs;
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<prefixed>::can_delegate);
  static_assert(wildcard_match<prefixed>("fooabc"));
  static_assert(!wildcard_match<prefixed>("barabc"));
  constexpr auto escaped_class = R"([\--z][\--z])"_fs;
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<escaped_class>::can_delegate);
  static_assert(wildcard_match<escaped_class>("az"));
  static_assert(!wildcard_match<escaped_class>("!!"));

  // 複合文字クラス・ネスト構造の展開数
  STATIC_REQUIRE(detail::wildcard_regex_expansion_counter<"[a-z0-9]"_fs>::count_alt(0).count == 36uz);
  STATIC_REQUIRE(detail::wildcard_regex_expansion_counter<"[a-b-c]"_fs>::count_alt(0).count == 4uz);
  STATIC_REQUIRE(detail::wildcard_regex_expansion_counter<"((a|b)(c|d)|e)"_fs>::count_alt(0).count == 5uz);
}

namespace {
// 非委譲パターンで展開数カウンタが実体化されないことの回帰テスト用
template <size_t N>
[[nodiscard]] consteval auto star_with_unclosed_parens() {
  FrozenString<N + 2> pat{};
  pat.buffer[0] = '*';
  for (size_t i = 0; i < N; ++i) {
    pat.buffer[i + 1] = '(';
  }
  pat.length = N + 1;
  return pat;
}
} // namespace

TEST_CASE("wildcard: many unclosed parens do not instantiate expansion counter") {
  constexpr auto pat = star_with_unclosed_parens<260>();
  STATIC_REQUIRE_FALSE(detail::wildcard_to_regex_helper<pat>::can_delegate);
  static_assert(wildcard_match<pat>(std::string_view{pat.buffer.data() + 1, 260}));
}
