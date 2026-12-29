#include "catch2/catch_all.hpp"
#include "frozenchars/ctre.hpp"

#if __has_include(<ctll/fixed_string.hpp>)

#include <ctre.hpp>
#include "frozenchars/string_ops.hpp"

#include <string_view>

using namespace frozenchars;
using namespace frozenchars::literals;

namespace {

struct rvalue_only_sv {
  std::string_view sv;
  constexpr operator std::string_view() && noexcept { return sv; }
};

} // namespace

/** @brief FrozenString から ctll::fixed_string への変換 (to_ctre) と CTRE 正規表現エンジンとの連携をテストする。 */
// ---- コンパイル時検証: to_ctre パイプ ----
// "hello"_fs は FrozenString<6>: length==5, N-1==5 → to_ctre パイプ適用可
static constexpr auto ctre_pipe_hello = "hello"_fs | ops::to_ctre;
static_assert(ctre_pipe_hello.real_size == 5);

// ---- コンパイル時検証: to_ctre<S>() テンプレート ----
static constexpr auto s_world = "world"_fs;
static constexpr auto ctre_tmpl_world = frozenchars::to_ctre<s_world>();
static_assert(ctre_tmpl_world.real_size == 5);

// ---- コンパイル時検証: shrink_to_fit + to_ctre<S>() ----
// FrozenString<10> に FrozenString<3> からコピーして length==2, N-1==9 の状態を作る
// to_ctre<S>() は S.length ベースで変換するので正しく動作する
static constexpr FrozenString<3> s_hi_small{"hi"};
static constexpr auto s_expanded   = FrozenString<10>{s_hi_small};
static constexpr auto s_shrunk     = shrink_to_fit<s_expanded>();
static constexpr auto ctre_tmpl_hi = frozenchars::to_ctre<s_shrunk>();
static_assert(ctre_tmpl_hi.real_size == 2);

TEST_CASE("to_ctre pipe: FrozenString を ctll::fixed_string に変換") {
  static constexpr auto pattern = "hello"_fs | ops::to_ctre;
  static_assert(pattern.real_size == 5);
  REQUIRE(pattern.real_size == 5);

  // ctre::match で正規表現マッチングに使用できることを確認
  REQUIRE(ctre::match<ctre_pipe_hello>("hello"));
  REQUIRE_FALSE(ctre::match<ctre_pipe_hello>("world"));
  REQUIRE_FALSE(ctre::match<ctre_pipe_hello>("hello!"));
}

TEST_CASE("to_ctre<S>() template: FrozenString を ctll::fixed_string に変換") {
  static constexpr auto s = "world"_fs;
  static constexpr auto pattern = frozenchars::to_ctre<s>();
  static_assert(pattern.real_size == 5);
  REQUIRE(pattern.real_size == 5);

  REQUIRE(ctre::match<ctre_tmpl_world>("world"));
  REQUIRE_FALSE(ctre::match<ctre_tmpl_world>("hello"));
}

TEST_CASE("to_ctre<S>() template: 正規表現パターンとして使用") {
  // "[0-9]+" パターン
  static constexpr auto digit_fs      = "[0-9]+"_fs;
  static constexpr auto digit_pattern = frozenchars::to_ctre<digit_fs>();
  REQUIRE(ctre::match<digit_pattern>("123"));
  REQUIRE_FALSE(ctre::match<digit_pattern>("abc"));

  // "(foo|bar)" パターン
  static constexpr auto alt_fs      = "(foo|bar)"_fs;
  static constexpr auto alt_pattern = frozenchars::to_ctre<alt_fs>();
  REQUIRE(ctre::match<alt_pattern>("foo"));
  REQUIRE(ctre::match<alt_pattern>("bar"));
  REQUIRE_FALSE(ctre::match<alt_pattern>("baz"));
}

TEST_CASE("to_ctre<S>() template: shrink_to_fit と組み合わせ") {
  // バッファサイズ > length+1 の FrozenString は to_ctre パイプ不可
  // to_ctre<S>() は length ベースで変換するため正しく動作する
  static constexpr FrozenString<3> hi_small{"hi"};
  static constexpr auto expanded = FrozenString<10>{hi_small};
  static constexpr auto shrunk   = shrink_to_fit<expanded>();
  static constexpr auto pattern  = frozenchars::to_ctre<shrunk>();
  static_assert(pattern.real_size == 2);
  REQUIRE(pattern.real_size == 2);

  REQUIRE(ctre::match<ctre_tmpl_hi>("hi"));
  REQUIRE_FALSE(ctre::match<ctre_tmpl_hi>("hello"));
}

TEST_CASE("ctre_match<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_match<pattern>("abcde"));
}

TEST_CASE("ctre_search<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_search<pattern>("abcdef"));
}

TEST_CASE("ctre_starts_with<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_starts_with<pattern>("abcdef"));
}

TEST_CASE("ctre_range<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_range<pattern>("abcdef").begin() != ctre_range<pattern>("abcdef").end());
}

TEST_CASE("ctre_tokenize<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_tokenize<pattern>("abcdef").begin() != ctre_tokenize<pattern>("abcdef").end());
}

TEST_CASE("ctre_split<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_split<pattern>("abcdef").begin() != ctre_split<pattern>("abcdef").end());
}

TEST_CASE("ctre_search_all<S>() template") {
  static constexpr auto pattern = FrozenString{"abcde"};
  REQUIRE(ctre_search_all<pattern>("abcdef").begin() != ctre_search_all<pattern>("abcdef").end());
}

TEST_CASE("ctre_* wrappers are constexpr") {
  static constexpr auto pattern = FrozenString{"abcde"};
  static_assert(ctre_match<pattern>("abcde"));
  static_assert(!ctre_match<pattern>("abc"));
  static_assert(ctre_search<pattern>("xabcdey"));
  static_assert(ctre_starts_with<pattern>("abcdef"));
  static_assert(ctre_range<pattern>("abcde-abcde").begin() != ctre_range<pattern>("abcde-abcde").end());
  static_assert(ctre_tokenize<pattern>("abcdeabcde").begin() != ctre_tokenize<pattern>("abcdeabcde").end());
  static_assert(ctre_split<pattern>("xabcdeyabcdez").begin() != ctre_split<pattern>("xabcdeyabcdez").end());
  static_assert(ctre_search_all<pattern>("abcde-abcde").begin() != ctre_search_all<pattern>("abcde-abcde").end());

  static_assert(ctre_match<pattern>(rvalue_only_sv{"abcde"}));
  static_assert(ctre_search<pattern>(rvalue_only_sv{"xabcdey"}));
  static_assert(ctre_starts_with<pattern>(rvalue_only_sv{"abcdef"}));
  static_assert(ctre_range<pattern>(rvalue_only_sv{"abcde-abcde"}).begin() != ctre_range<pattern>(rvalue_only_sv{"abcde-abcde"}).end());
  static_assert(ctre_tokenize<pattern>(rvalue_only_sv{"abcdeabcde"}).begin() != ctre_tokenize<pattern>(rvalue_only_sv{"abcdeabcde"}).end());
  static_assert(ctre_split<pattern>(rvalue_only_sv{"xabcdeyabcdez"}).begin() != ctre_split<pattern>(rvalue_only_sv{"xabcdeyabcdez"}).end());
  static_assert(ctre_search_all<pattern>(rvalue_only_sv{"abcde-abcde"}).begin() != ctre_search_all<pattern>(rvalue_only_sv{"abcde-abcde"}).end());
  SUCCEED();
}

TEST_CASE("ctre_* wrappers forward variadic arguments and conditional noexcept") {
  static constexpr auto pattern = FrozenString{"abcde"};
  static constexpr std::string_view text = "abcde";
  static_assert(ctre_match<pattern>(text.begin(), text.end()));
  static_assert(ctre_search<pattern>(text.begin(), text.end()));
  static_assert(ctre_starts_with<pattern>(text.begin(), text.end()));
  static_assert(ctre_range<pattern>(text.begin(), text.end()).begin() != ctre_range<pattern>(text.begin(), text.end()).end());
  static_assert(ctre_tokenize<pattern>(text.begin(), text.end()).begin() != ctre_tokenize<pattern>(text.begin(), text.end()).end());
  static_assert(ctre_split<pattern>(text.begin(), text.end()).begin() != ctre_split<pattern>(text.begin(), text.end()).end());
  static_assert(ctre_search_all<pattern>(text.begin(), text.end()).begin() != ctre_search_all<pattern>(text.begin(), text.end()).end());

  static_assert(noexcept(ctre_match<pattern>(text)) == noexcept(ctre::match<to_ctre<pattern>()>(text)));
  static_assert(noexcept(ctre_search<pattern>(text)) == noexcept(ctre::search<to_ctre<pattern>()>(text)));
  static_assert(noexcept(ctre_starts_with<pattern>(text)) == noexcept(ctre::starts_with<to_ctre<pattern>()>(text)));
  static_assert(noexcept(ctre_range<pattern>(text)) == noexcept(ctre::search_all<to_ctre<pattern>()>(text)));
  static_assert(noexcept(ctre_tokenize<pattern>(text)) == noexcept(ctre::tokenize<to_ctre<pattern>()>(text)));
  static_assert(noexcept(ctre_split<pattern>(text)) == noexcept(ctre::split<to_ctre<pattern>()>(text)));
  static_assert(noexcept(ctre_search_all<pattern>(text)) == noexcept(ctre::search_all<to_ctre<pattern>()>(text)));
  REQUIRE(ctre_match<pattern>(text.begin(), text.end()));
}

#endif // __has_include(<ctll/fixed_string.hpp>)
