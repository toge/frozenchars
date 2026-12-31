/// @file test_smoke_concepts_freeze_literals.cpp
/// @brief 6 ヘッダ (concepts / freeze / literals / number_conv / trie_set / glaze_frozen_map) の最小スモークテスト

#include "catch2/catch_all.hpp"

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

#include "frozenchars/concepts.hpp"
#include "frozenchars/freeze.hpp"
#include "frozenchars/literals.hpp"
#include "frozenchars/number_conv.hpp"
#include "frozenchars/trie_set.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

namespace {
struct nothrow_string_view {
  constexpr operator std::string_view() const noexcept { return "x"; }
};
struct throwing_string_view {
  operator std::string_view() const noexcept(false) { return "x"; }
};
struct nonconst_string_view {
  operator std::string_view() { return "x"; }
};
template <typename T>
concept freeze_callable = requires(T const& v) { freeze(v); };
static_assert(noexcept(freeze(std::declval<nothrow_string_view const&>())));
static_assert(!noexcept(freeze(std::declval<throwing_string_view const&>())));
static_assert(!freeze_callable<nonconst_string_view>);
} // namespace

// AGENTS.md 規約: "_fs" リテラル戻り値型は FrozenString<文字数+1> (終端 '\0' を含む)
TEST_CASE("_fs literal returns FrozenString<length+1>", "[literals][concepts]") {
  STATIC_CHECK(std::same_as<decltype("abc"_fs), FrozenString<4>>);
  STATIC_CHECK(std::same_as<decltype("a"_fs), FrozenString<2>>);
  STATIC_CHECK(std::same_as<decltype(""_fs), FrozenString<1>>);
  STATIC_CHECK("abc"_fs.sv() == "abc");
}

// concepts.hpp のタグ型が freeze で文字列化できることの最小確認
TEST_CASE("Hex/Bin/Oct/Precision freeze yields expected string", "[freeze][concepts]") {
  STATIC_CHECK(freeze(Hex{0xABCD}).sv() == "abcd");
  STATIC_CHECK(freeze(Bin{5}).sv() == "101");
  STATIC_CHECK(freeze(Oct{8}).sv() == "10");
  STATIC_CHECK(freeze(Hex{0xFFFFFFFFFFFFFFFFULL}).sv() == "ffffffffffffffff");
  STATIC_CHECK(freeze(Bin{0xFFFFFFFFFFFFFFFFULL}).sv() == "1111111111111111111111111111111111111111111111111111111111111111");
  STATIC_CHECK(freeze(Oct{0xFFFFFFFFFFFFFFFFULL}).sv() == "1777777777777777777777");
  STATIC_CHECK(freeze(Hex{-1}).sv() == "ffffffffffffffff");
  // plain char の値は符号付き/符号なし環境に依存せず unsigned char として扱う
  STATIC_CHECK(Hex{static_cast<char>(0xFF)}.value == 0xFFu);
  STATIC_CHECK(Bin{static_cast<char>(0xFF)}.value == 0xFFu);
  STATIC_CHECK(Oct{static_cast<char>(0xFF)}.value == 0xFFu);
  STATIC_CHECK(freeze(Hex{static_cast<char>(-1)}).sv() == "ff");
  STATIC_CHECK(std::is_same_v<decltype(Hex{1}.value), unsigned long long>);
  STATIC_CHECK(std::is_same_v<decltype(Bin{1}.value), unsigned long long>);
  STATIC_CHECK(std::is_same_v<decltype(Oct{1}.value), unsigned long long>);
  static_assert(!std::constructible_from<Hex, bool>);
  static_assert(!std::constructible_from<Bin, bool>);
  static_assert(!std::constructible_from<Oct, bool>);
  STATIC_CHECK(freeze(Precision{3.14, 2}).sv() == "3.14");
  // 二進誤差で切り捨てず四捨五入する
  STATIC_CHECK(freeze(Precision{0.57, 2}).sv() == "0.57");
  STATIC_CHECK(freeze(Precision{1.15, 2}).sv() == "1.15");
  STATIC_CHECK(freeze(Precision{2.999, 2}).sv() == "3.00");
  STATIC_CHECK(freeze(Precision{-0.996, 2}).sv() == "-1.00");
  STATIC_CHECK(freeze(Precision{-0.0, 2}).sv() == "-0.00");
  STATIC_CHECK(freeze(Precision{2.5, 0}).sv() == "2");
  STATIC_CHECK(freeze(Precision{1.5, 0}).sv() == "2");
  STATIC_CHECK(freeze(Precision{3.5, 0}).sv() == "4");
  STATIC_CHECK(freeze(Precision{0.125, 2}).sv() == "0.12");
  STATIC_CHECK(freeze(Precision{0.375, 2}).sv() == "0.38");
  // ちょうど半分より大きい値は sticky ビットにより切り上げる
  STATIC_CHECK(freeze(Precision{std::bit_cast<double>(std::uint64_t{0x4004000000000001}), 0}).sv() == "3");
  STATIC_CHECK(freeze(Precision{1.5, 20}).sv() == "1.50000000000000000000");
  STATIC_CHECK(freeze(Precision{1.5, 26}).sv() == "1.50000000000000000000000000");
  // 0.5 の直前（0.5 - 2^-54）は正確な値が 0.5 未満なので 0 に丸める
  STATIC_CHECK(freeze(Precision{std::bit_cast<double>(std::uint64_t{0x3FDFFFFFFFFFFFFF}), 0}).sv() == "0");
  // 高精度でも double の ULP に丸めを潰されず正確に丸める
  STATIC_CHECK(freeze(Precision{std::bit_cast<double>(std::uint64_t{0x3FEFFFFFFFFFFFFF}), 16}).sv() == "0.9999999999999999");
  STATIC_CHECK(freeze(Precision{std::bit_cast<double>(std::uint64_t{0x3FEFFFFFFFFFFFFF}), 26}).sv() == "0.99999999999999988897769754");
  // 15 桁以下でも double 演算の +0.5 丸めによる誤切り上げ・二重丸めを起こさない
  STATIC_CHECK(freeze(Precision{std::bit_cast<double>(std::uint64_t{0x3FA9999999999999}), 1}).sv() == "0.0");
  STATIC_CHECK(freeze(Precision{std::bit_cast<double>(std::uint64_t{0x3FEFFFFFFFFFFFFB}), 15}).sv() == "0.999999999999999");
  STATIC_CHECK(freeze(42).sv() == "42");
  STATIC_CHECK(freeze(-42).sv() == "-42");
  STATIC_CHECK(freeze(true).sv() == "true");
  STATIC_CHECK(freeze(false).sv() == "false");
  STATIC_CHECK(freeze(2.5).sv() == "2.50");
  STATIC_CHECK(freeze("hello"_fs).sv() == "hello");
}

TEST_CASE("detail::to_dec_chars_fallback handles boundary values", "[number_conv]") {
  auto constexpr check = [](auto v, std::string_view expected) {
    auto const p = detail::to_dec_chars_fallback(v);
    return std::string_view(p.first.data(), p.second) == expected;
  };
  STATIC_CHECK(check(0LL, "0"));
  STATIC_CHECK(check(0ULL, "0"));
  STATIC_CHECK(check(-1LL, "-1"));
  STATIC_CHECK(check(1LL, "1"));
  STATIC_CHECK(check(std::numeric_limits<long long>::min(), "-9223372036854775808"));
  STATIC_CHECK(check(std::numeric_limits<long long>::max(), "9223372036854775807"));
  STATIC_CHECK(check(std::numeric_limits<unsigned long long>::max(), "18446744073709551615"));
}

// number_conv のランタイム/コンパイル時 parse_number スモーク
TEST_CASE("parse_number integer and float", "[number_conv]") {
  STATIC_CHECK(*parse_number<int>("42"_fs) == 42);
  STATIC_CHECK(*parse_number<int>("-7"_fs) == -7);
  STATIC_CHECK(*parse_number<unsigned>("0x1A"_fs) == 0x1Au);
  REQUIRE(*parse_number<double>("3.14"_fs) == 3.14);
  REQUIRE(*parse_number<float>("1.5"_fs) == 1.5f);
}

// trie_set: 1 キーと複数キーのスモーク
TEST_CASE("frozen_trie_set basic find/contains", "[trie_set]") {
  using single = frozen_trie_set<"only"_fs>;
  STATIC_CHECK(single::contains("only"));
  STATIC_CHECK_FALSE(single::contains("other"));

  using multi = frozen_trie_set<"alpha"_fs, "beta"_fs, "gamma"_fs>;
  STATIC_CHECK(multi::contains("alpha"));
  STATIC_CHECK(multi::contains("beta"));
  STATIC_CHECK(multi::contains("gamma"));
  STATIC_CHECK_FALSE(multi::contains("delta"));
  STATIC_CHECK(multi::size() == 3);
  STATIC_CHECK(multi::count("alpha") == 1);
  STATIC_CHECK(multi::count("delta") == 0);
}
