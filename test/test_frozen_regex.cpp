#include "catch2/catch_all.hpp"

#include <charconv>
#include <string_view>

#include "frozenchars/literals.hpp"
#include "frozenchars/frozen_regex.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

/** @brief frozen_regex のコンパイル時正規表現エンジンの機能テスト。リテラルマッチ、連接、選択、文字クラス、グループ化、エスケープ、列挙、マップ変換を検証する。 */
TEST_CASE("frozen_regex literal match", "[frozen_regex]") {
  using R = frozen_regex<"a"_fs>;
  static_assert(R::count_v == 1);
  static_assert(R::max_length_v == 1);
  REQUIRE(R::contains("a"));
  REQUIRE_FALSE(R::contains("b"));
  REQUIRE_FALSE(R::contains(""));
  REQUIRE_FALSE(R::contains("aa"));
}

TEST_CASE("frozen_regex concatenation", "[frozen_regex]") {
  using R = frozen_regex<"abc"_fs>;
  static_assert(R::count_v == 1);
  static_assert(R::max_length_v == 3);
  REQUIRE(R::contains("abc"));
  REQUIRE_FALSE(R::contains("ab"));
  REQUIRE_FALSE(R::contains("abcd"));
  REQUIRE_FALSE(R::contains(""));
}

TEST_CASE("frozen_regex alternation", "[frozen_regex]") {
  using R = frozen_regex<R"(GET|POST)"_fs>;
  static_assert(R::count_v == 2);
  REQUIRE(R::contains("GET"));
  REQUIRE(R::contains("POST"));
  REQUIRE_FALSE(R::contains("PUT"));
  REQUIRE_FALSE(R::contains(""));
}

TEST_CASE("frozen_regex alternation dedup", "[frozen_regex]") {
  using R = frozen_regex<R"(a|a)"_fs>;
  static_assert(R::count_v == 1);
  REQUIRE(R::contains("a"));
}

TEST_CASE("frozen_regex repeated duplicate alternation stays within limits", "[frozen_regex]") {
  // 中間列挙を重複除去しないと 2^13 件に膨張してコンパイル時に失敗する（回帰）
  using R = frozen_regex<"(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)(a|a)"_fs>;
  static_assert(R::count_v == 1);
  static_assert(R::max_length_v == 13);
  REQUIRE(R::contains("aaaaaaaaaaaaa"));
  REQUIRE_FALSE(R::contains("aaaaaaaaaaaa"));

  // 一意化後の件数で MaxStrings を判定する（旧実装は ALT の重複和で超過していた）
  using R1 = frozen_regex<"(a|a)(a|a)"_fs, 1>;
  static_assert(R1::count_v == 1);
  REQUIRE(R1::contains("aa"));
}

TEST_CASE("frozen_regex duplicate-heavy alternation ignores raw candidate count", "[frozen_regex]") {
  // 重複選択肢 200 個は一意化後 1 件なので MaxStrings=64 で成功する（回帰: issue #268）
  using R = frozen_regex<"a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|"
                         "a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|"
                         "a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|"
                         "a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a|a"_fs,
                         64>;
  static_assert(R::count_v == 1);
  static_assert(R::max_length_v == 1);
  REQUIRE(R::contains("a"));
  REQUIRE_FALSE(R::contains("aa"));
}

TEST_CASE("frozen_regex duplicate-heavy concatenation ignores raw candidate count", "[frozen_regex]") {
  // 直積 14*14=196 は途中しきい値 155 を超えるが、一意化後は 27 件なので MaxStrings=27 で成功する（回帰: issue #268）
  using R = frozen_regex<"(a|aa|aaa|aaaa|aaaaa|aaaaaa|aaaaaaa|aaaaaaaa|aaaaaaaaa|aaaaaaaaaa|aaaaaaaaaaa|aaaaaaaaaaaa|aaaaaaaaaaaaa|aaaaaaaaaaaaaa)"
                         "(a|aa|aaa|aaaa|aaaaa|aaaaaa|aaaaaaa|aaaaaaaa|aaaaaaaaa|aaaaaaaaaa|aaaaaaaaaaa|aaaaaaaaaaaa|aaaaaaaaaaaaa|aaaaaaaaaaaaaa)"_fs,
                         27>;
  static_assert(R::count_v == 27);
  static_assert(R::max_length_v == 28);
  REQUIRE(R::contains("aa"));
  REQUIRE(R::contains("aaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
  REQUIRE_FALSE(R::contains("aaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
}

TEST_CASE("frozen_regex duplicate-heavy concatenation with large MaxStrings", "[frozen_regex]") {
  // MaxStrings=512 ではしきい値が 1024 になる。直積 36*36=1296 は途中で重複除去されるが、一意化後 71 件なので成功する（回帰: issue #268）
  using R = frozen_regex<"(a|aa|aaa|aaaa|aaaaa|aaaaaa|aaaaaaa|aaaaaaaa|aaaaaaaaa|aaaaaaaaaa|aaaaaaaaaaa|aaaaaaaaaaaa|aaaaaaaaaaaaa|aaaaaaaaaaaaaa|"
                         "aaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaa|aaaaaaaaa"
                         "aaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaa"
                         "aaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaa"
                         "aaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaa"
                         "aaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa)(a|aa|aaa|aaaa|aa"
                         "aaa|aaaaaa|aaaaaaa|aaaaaaaa|aaaaaaaaa|aaaaaaaaaa|aaaaaaaaaaa|aaaaaaaaaaaa|aaaaaaaaaaaaa|aaaaaaaaaaaaaa|aaaaaaaaaaaaaaa|a"
                         "aaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaa|aaaa"
                         "aaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaa"
                         "|aaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|a"
                         "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaa"
                         "aaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa|aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa)"_fs,
                         512>;
  static_assert(R::count_v == 71);
  static_assert(R::max_length_v == 72);
  REQUIRE(R::contains("aa"));
  REQUIRE(R::contains("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
  REQUIRE_FALSE(R::contains("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
}

TEST_CASE("frozen_regex concatenation dedup", "[frozen_regex]") {
  using R = frozen_regex<R"((ab|a)(c|bc))"_fs>;
  static_assert(R::count_v == 3);
  static_assert(R::max_length_v == 4);
  REQUIRE(R::contains("abc"));
  REQUIRE(R::contains("abbc"));
  REQUIRE(R::contains("ac"));
  REQUIRE_FALSE(R::contains("abbcabc"));
}

TEST_CASE("frozen_regex concatenation fallback dedups above-product result", "[frozen_regex]") {
  // 直積 2*2=4 は MaxStrings=3 を超えるが、一意化後は 3 件なので成功する
  using R = frozen_regex<"(a|aa)(a|aa)"_fs, 3>;
  static_assert(R::count_v == 3);
  static_assert(R::max_length_v == 4);
  REQUIRE(R::contains("aa"));
  REQUIRE(R::contains("aaa"));
  REQUIRE(R::contains("aaaa"));
  REQUIRE_FALSE(R::contains("a"));
}

TEST_CASE("frozen_regex duplicate custom DotChars", "[frozen_regex]") {
  // 重複した DotChars を展開したままにすると直積が 3*3=9 件となり MaxStrings=4 に誤って超過する（回帰）
  using R = frozen_regex<".."_fs, 4, "aab"_fs>;
  static_assert(R::count_v == 4);
  static_assert(R::max_length_v == 2);
  REQUIRE(R::contains("aa"));
  REQUIRE(R::contains("ab"));
  REQUIRE(R::contains("ba"));
  REQUIRE(R::contains("bb"));
  REQUIRE_FALSE(R::contains("aaa"));
}

TEST_CASE("frozen_regex char class explicit", "[frozen_regex]") {
  using R = frozen_regex<"[abc]"_fs>;
  static_assert(R::count_v == 3);
  REQUIRE(R::contains("a"));
  REQUIRE(R::contains("b"));
  REQUIRE(R::contains("c"));
  REQUIRE_FALSE(R::contains("d"));
}

TEST_CASE("frozen_regex char class range", "[frozen_regex]") {
  using R = frozen_regex<"[a-z]"_fs>;
  static_assert(R::count_v == 26);
  REQUIRE(R::contains("a"));
  REQUIRE(R::contains("m"));
  REQUIRE(R::contains("z"));
  REQUIRE_FALSE(R::contains("A"));
  REQUIRE_FALSE(R::contains("0"));
}

TEST_CASE("frozen_regex char class range ending at signed char max", "[frozen_regex]") {
  // char が符号付きでも範囲終端で ++ch がオーバーフローしない（回帰）
  using R = frozen_regex<"[a-\x7f]"_fs>;
  static_assert(R::count_v == 31);
  REQUIRE(R::contains("a"));
  REQUIRE(R::contains("\x7f"));
  REQUIRE_FALSE(R::contains("`"));
}

TEST_CASE("frozen_regex char class range across signed char boundary", "[frozen_regex]") {
  // 符号付き char でも 0x70..0x85 の範囲が通る（回帰）
  using R = frozen_regex<"[\x70-\x85]"_fs>;
  static_assert(R::count_v == 22);
  REQUIRE(R::contains("\x70"));
  REQUIRE(R::contains("\x7f"));
  REQUIRE(R::contains("\x80"));
  REQUIRE(R::contains("\x85"));
  REQUIRE_FALSE(R::contains("o"));
  REQUIRE_FALSE(R::contains("\x86"));
}

TEST_CASE("frozen_regex char class deduplicates entries", "[frozen_regex]") {
  using R = frozen_regex<"[aab a-c]"_fs>;
  static_assert(R::count_v == 4);
  REQUIRE(R::contains("a"));
  REQUIRE(R::contains("b"));
  REQUIRE(R::contains("c"));
  REQUIRE(R::contains(" "));
  REQUIRE_FALSE(R::contains("d"));
}

TEST_CASE("frozen_regex repeated char classes stay within MaxStrings", "[frozen_regex]") {
  // 重複文字を展開したままにすると 72*72=5184 > 4096 で誤って超過する（回帰）
  using R = frozen_regex<"[a-z0-9a-z0-9][a-z0-9a-z0-9]"_fs>;
  static_assert(R::count_v == 1296);
  REQUIRE(R::contains("aa"));
  REQUIRE(R::contains("z9"));
  REQUIRE(R::contains("0z"));
  REQUIRE_FALSE(R::contains("A0"));
}

TEST_CASE("frozen_regex char class negate", "[frozen_regex]") {
  using R = frozen_regex<"[^a]"_fs>;
  static_assert(R::count_v == 62);
  REQUIRE_FALSE(R::contains("a"));
  REQUIRE(R::contains("b"));
  REQUIRE(R::contains("A"));
  REQUIRE(R::contains("0"));
  REQUIRE(R::contains("_"));
  REQUIRE_FALSE(R::contains("-"));
}

TEST_CASE("frozen_regex dot default charset", "[frozen_regex]") {
  using R = frozen_regex<"."_fs>;
  static_assert(R::count_v == 63);
  REQUIRE(R::contains("a"));
  REQUIRE(R::contains("Z"));
  REQUIRE(R::contains("0"));
  REQUIRE(R::contains("_"));
  REQUIRE_FALSE(R::contains("-"));
  REQUIRE_FALSE(R::contains("/"));
  REQUIRE_FALSE(R::contains("."));
}

TEST_CASE("frozen_regex group", "[frozen_regex]") {
  using R = frozen_regex<R"((ab|cd))"_fs>;
  static_assert(R::count_v == 2);
  REQUIRE(R::contains("ab"));
  REQUIRE(R::contains("cd"));
  REQUIRE_FALSE(R::contains("abc"));
}

TEST_CASE("frozen_regex concat with group", "[frozen_regex]") {
  using R = frozen_regex<R"(a(b|c))"_fs>;
  static_assert(R::count_v == 2);
  REQUIRE(R::contains("ab"));
  REQUIRE(R::contains("ac"));
  REQUIRE_FALSE(R::contains("a"));
  REQUIRE_FALSE(R::contains("abc"));
}

TEST_CASE("frozen_regex escape dot", "[frozen_regex]") {
  using R = frozen_regex<R"(a\.\.b)"_fs>;
  static_assert(R::count_v == 1);
  REQUIRE(R::contains("a..b"));
  REQUIRE_FALSE(R::contains("a.b"));
}

TEST_CASE("frozen_regex escape pipe", "[frozen_regex]") {
  using R = frozen_regex<R"(a\|b)"_fs>;
  static_assert(R::count_v == 1);
  REQUIRE(R::contains("a|b"));
  REQUIRE_FALSE(R::contains("a"));
  REQUIRE_FALSE(R::contains("b"));
}

TEST_CASE("frozen_regex escape paren", "[frozen_regex]") {
  using R = frozen_regex<R"(\(a\))"_fs>;
  static_assert(R::count_v == 1);
  REQUIRE(R::contains("(a)"));
}

TEST_CASE("frozen_regex escape quantifier metacharacters", "[frozen_regex]") {
  using R = frozen_regex<R"(a\+b\*c\?d\{e\})"_fs>;
  static_assert(R::count_v == 1);
  REQUIRE(R::contains("a+b*c?d{e}"));
  REQUIRE_FALSE(R::contains("a"));
  REQUIRE_FALSE(R::contains("aa"));

  using Group = frozen_regex<R"((\?))"_fs>;
  STATIC_CHECK(Group::count_v == 1);
  REQUIRE(Group::contains("?"));
}

TEST_CASE("frozen_regex escape quantifier metacharacters in class", "[frozen_regex]") {
  using R = frozen_regex<R"([\+\*\?\{\}])"_fs>;
  static_assert(R::count_v == 5);
  REQUIRE(R::contains("+"));
  REQUIRE(R::contains("*"));
  REQUIRE(R::contains("?"));
  REQUIRE(R::contains("{"));
  REQUIRE(R::contains("}"));
  REQUIRE_FALSE(R::contains("aa"));
}

TEST_CASE("frozen_regex enumerate returns sorted", "[frozen_regex]") {
  using R = frozen_regex<R"(POST|GET|PUT)"_fs>;
  auto const arr = R::enumerate();
  static_assert(decltype(R::enumerate())::extent == 3);
  REQUIRE(arr.size() == 3);
  REQUIRE(arr[0].sv() == "GET");
  REQUIRE(arr[1].sv() == "POST");
  REQUIRE(arr[2].sv() == "PUT");
}

TEST_CASE("frozen_regex keys returns sorted span", "[frozen_regex]") {
  using R = frozen_regex<R"(POST|GET|PUT)"_fs>;
  auto const views = R::keys();
  REQUIRE(views.size() == 3);
  REQUIRE(views[0] == "GET");
  REQUIRE(views[1] == "POST");
  REQUIRE(views[2] == "PUT");
}

TEST_CASE("frozen_regex to_frozen_map int values", "[frozen_regex]") {
  using R = frozen_regex<R"(GET|POST|PUT)"_fs>;
  auto const map = R::template to_frozen_map<int, 200, 201, 204>();
  static_assert(map.size() == 3);
  REQUIRE(map.at("GET")->get() == 200);
  REQUIRE(map.at("POST")->get() == 201);
  REQUIRE(map.at("PUT")->get() == 204);
}

TEST_CASE("frozen_regex to_frozen_map double values", "[frozen_regex]") {
  using R = frozen_regex<R"(dev|prd|stg)"_fs>;
  auto const map = R::template to_frozen_map<double, 0.5, 1.0, 1.5>();
  static_assert(map.size() == 3);
  REQUIRE(map.at("dev")->get() == 0.5);
  REQUIRE(map.at("prd")->get() == 1.0);
  REQUIRE(map.at("stg")->get() == 1.5);
}

TEST_CASE("frozen_regex complex pattern 7 HTTP methods", "[frozen_regex]") {
  using R = frozen_regex<R"(GET|POST|PUT|DELETE|PATCH|HEAD|OPTIONS)"_fs>;
  static_assert(R::count_v == 7);
  REQUIRE(R::contains("GET"));
  REQUIRE(R::contains("POST"));
  REQUIRE(R::contains("PUT"));
  REQUIRE(R::contains("DELETE"));
  REQUIRE(R::contains("PATCH"));
  REQUIRE(R::contains("HEAD"));
  REQUIRE(R::contains("OPTIONS"));
  REQUIRE_FALSE(R::contains("TRACE"));
}

TEST_CASE("frozen_regex compile-time static_assert only", "[frozen_regex]") {
  using R = frozen_regex<R"(a(b|c)d)"_fs>;
  static_assert(R::count_v == 2);
  static_assert(R::max_length_v == 3);
  static_assert(R::contains("abd"));
  static_assert(R::contains("acd"));
  static_assert(!R::contains("a"));
  static_assert(!R::contains(""));
  static_assert(!R::contains("abcd"));
}

TEST_CASE("frozen_regex single space", "[frozen_regex]") {
  using R = frozen_regex<" "_fs>;
  static_assert(R::count_v == 1);
  static_assert(R::max_length_v == 1);
  REQUIRE(R::contains(" "));
  REQUIRE_FALSE(R::contains(""));
  REQUIRE_FALSE(R::contains("  "));
}

TEST_CASE("frozen_regex to_frozen_set alternation", "[frozen_regex][frozen_set]") {
  constexpr auto set =
    frozen_regex<"GET|POST|PUT|DELETE"_fs>::to_frozen_set();
  static_assert(set.contains("GET"));
  static_assert(set.contains("DELETE"));
  static_assert(set.contains("POST"));
  static_assert(set.contains("PUT"));
  static_assert(!set.contains("PATCH"));
  static_assert(set.size() == 4);
}

TEST_CASE("frozen_regex to_frozen_set char class", "[frozen_regex][frozen_set]") {
  constexpr auto set = frozen_regex<"[abc]"_fs>::to_frozen_set();
  static_assert(set.contains("a"));
  static_assert(set.contains("b"));
  static_assert(set.contains("c"));
  static_assert(!set.contains("d"));
  static_assert(set.size() == 3);
}

TEST_CASE("frozen_regex regex_map string length", "[frozen_regex][frozen_map]") {
  constexpr auto map =
    frozen_regex<"cat|dog|elephant|hi"_fs>::regex_map<[](std::string_view s) {
      return s.size();
    }>();
  static_assert(map.at("cat")->get() == 3);
  static_assert(map.at("dog")->get() == 3);
  static_assert(map.at("elephant")->get() == 8);
  static_assert(map.at("hi")->get() == 2);
  REQUIRE(map.at("cat")->get() == 3);
  REQUIRE(map.at("hi")->get() == 2);
  REQUIRE(map.find("bird") == map.end());
}

TEST_CASE("frozen_regex regex_map parse int", "[frozen_regex][frozen_map]") {
  constexpr auto map =
    frozen_regex<"100|200|300|400"_fs>::regex_map<[](std::string_view s) {
      int v{};
      std::from_chars(s.data(), s.data() + s.size(), v);
      return v;
    }>();
  static_assert(map.at("100")->get() == 100);
  static_assert(map.at("200")->get() == 200);
  static_assert(map.at("300")->get() == 300);
  static_assert(map.at("400")->get() == 400);
  REQUIRE(map.at("100")->get() == 100);
  REQUIRE(map.at("400")->get() == 400);
  REQUIRE(map.find("500") == map.end());
}

TEST_CASE("frozen_regex regex_map custom type", "[frozen_regex][frozen_map]") {
  struct wrapper { int value; };
  constexpr auto map =
    frozen_regex<"a|b|c"_fs>::regex_map<[](std::string_view) {
      return wrapper{42};
    }>();
  static_assert(map.at("a")->get().value == 42);
  static_assert(map.at("b")->get().value == 42);
  static_assert(map.at("c")->get().value == 42);
  REQUIRE(map.at("a")->get().value == 42);
}

TEST_CASE("frozen_regex regex_map asserts count_v", "[frozen_regex][frozen_map]") {
  // 間違った値の個数で to_frozen_map がコンパイルエラーになることの確認
  using R = frozen_regex<"x|y"_fs>;
  static_assert(R::count_v == 2);
  // regex_map は列挙から自動的に count_v を推論するため手動カウントは不要
  constexpr auto map = R::regex_map<[](std::string_view) { return 1; }>();
  static_assert(map.at("x")->get() == 1);
  static_assert(map.at("y")->get() == 1);
}

namespace {
inline constexpr int ref_map_a = 10;
inline constexpr int ref_map_b = 20;
} // namespace

TEST_CASE("frozen_regex regex_map accepts reference-returning MapFn", "[frozen_regex][frozen_map]") {
  constexpr auto map = frozen_regex<"a|b"_fs>::regex_map<[](std::string_view s) -> int const& { return s == "a" ? ref_map_a : ref_map_b; }>();
  static_assert(map.at("a")->get() == 10);
  static_assert(map.at("b")->get() == 20);
  REQUIRE(map.at("a")->get() == 10);
  REQUIRE(map.at("b")->get() == 20);
}

TEST_CASE("frozen_regex regex_trie_map accepts reference-returning MapFn", "[frozen_regex][frozen_trie]") {
  constexpr auto map = frozen_regex<"a|b"_fs>::regex_trie_map<[](std::string_view s) -> int const& { return s == "a" ? ref_map_a : ref_map_b; }>();
  static_assert(map.at("a")->get() == 10);
  static_assert(map.at("b")->get() == 20);
  REQUIRE(map.at("a")->get() == 10);
  REQUIRE(map.at("b")->get() == 20);
}
