#include "catch2/catch_all.hpp"

#include <bit>
#include <cstdint>
#include <expected>
#include <limits>
#include <system_error>

#include "frozenchars/split.hpp"
#include "frozenchars/string_ops.hpp"

/** @brief parse_number による整数・浮動小数点数のパースと境界値・エラーケースのテスト。 */

using namespace frozenchars;
using namespace frozenchars::literals;

static_assert(*parse_number<int>("42"_fs) == 42);
static_assert(*parse_number<int>("-100"_fs) == -100);
static_assert(*parse_number<int>("0xff"_fs) == 255);
static_assert(*parse_number<int>("0b1010"_fs) == 10);
static_assert(*parse_number<int>("0o77"_fs) == 63);
static_assert(*parse_number<int>("077"_fs) == 77);
static_assert(*parse_number<int>("-0xff"_fs) == -255);
static_assert(*parse_number<int>("+077"_fs) == 77);
static_assert(*parse_number<int>("+0o77"_fs) == 63);
static_assert(*parse_number<int>("-0b10"_fs) == -2);
// 符号なし型でも "-0" は 0 として受理する
static_assert(*parse_number<unsigned>("-0"_fs) == 0u);
static_assert(*parse_number<int>("08"_fs) == 8);
static_assert(parse_number<int>("0o8"_fs).error() == std::errc::invalid_argument);
static_assert(*parse_number<double>("3.14"_fs) == 3.14);
static_assert(*parse_number<float>("-1.5"_fs) == -1.5f);
static_assert(*parse_number<double>("1e2"_fs) == 100.0);
static_assert(*parse_number<double>("-2.5e1"_fs) == -25.0);
static_assert(!parse_number<int>("abc"_fs).has_value());
static_assert(parse_number<int>("abc"_fs).error() == std::errc::invalid_argument);
// inf/nan はコンパイル時・実行時の双方で invalid_argument
static_assert(parse_number<double>("inf"_fs).error() == std::errc::invalid_argument);
static_assert(parse_number<double>("nan"_fs).error() == std::errc::invalid_argument);
static_assert(parse_number<float>("-infinity"_fs).error() == std::errc::invalid_argument);
// コンパイル時パスの指数処理: 大きな指数でも溢れずに扱える
static_assert(parse_number<double>("1e300"_fs).has_value());
static_assert(parse_number<double>("1e-320"_fs).has_value());
static_assert(parse_number<float>("1e38"_fs).has_value());
static_assert(parse_number<double>("1e309"_fs).error() == std::errc::result_out_of_range);
static_assert(parse_number<float>("1e39"_fs).error() == std::errc::result_out_of_range);
// 負数の指数オーバーフローもコンパイル時に検出する
static_assert(parse_number<double>("-1e309"_fs).error() == std::errc::result_out_of_range);
static_assert(parse_number<double>("-10e308"_fs).error() == std::errc::result_out_of_range);
static_assert(parse_number<float>("-1e39"_fs).error() == std::errc::result_out_of_range);
static_assert(parse_number<float>("-10e38"_fs).error() == std::errc::result_out_of_range);
// 指数だけで範囲外判定せず仮数部の桁数と小数点位置を考慮する
static_assert(*parse_number<double>("0.01e309"_fs) == 1e307);
static_assert(*parse_number<double>("1000000000e-330"_fs) == 1e-321);
// コンパイル時パスも std::from_chars と同じく正しく丸める
static_assert(*parse_number<double>("1.5e-300"_fs) == 1.5e-300);
static_assert(*parse_number<double>("1e-320"_fs) == 1e-320);
static_assert(*parse_number<double>("5e-324"_fs) == 5e-324);
static_assert(parse_number<double>("2e-324"_fs).error() == std::errc::result_out_of_range);
static_assert(parse_number<double>("1e-324"_fs).error() == std::errc::result_out_of_range);
static_assert(*parse_number<double>("1.7976931348623157e308"_fs) == 1.7976931348623157e308);
static_assert(parse_number<double>("1.7976931348623159e308"_fs).error() == std::errc::result_out_of_range);
static_assert(*parse_number<float>("1.5e-38"_fs) == 1.5e-38f);
static_assert(*parse_number<float>("3.1415927"_fs) == 3.1415927f);
static_assert(*parse_number<float>("7.0064924e-46"_fs) == std::numeric_limits<float>::denorm_min());
static_assert(parse_number<float>("7.0064923e-46"_fs).error() == std::errc::result_out_of_range);
// tie-to-even・境界・負のゼロ・long double
static_assert(*parse_number<double>("1.00000000000000011102230246251565404236316680908203125"_fs) == 1.0);
static_assert(*parse_number<double>("1.00000000000000033306690738754696212708950042724609375"_fs) == 1.0 + 2.0 * std::numeric_limits<double>::epsilon());
static_assert(std::bit_cast<std::uint64_t>(*parse_number<double>("-0.0"_fs)) == 0x8000000000000000ULL);
static_assert(parse_number<double>("2.4703282292062327e-324"_fs).error() == std::errc::result_out_of_range);
static_assert(*parse_number<double>("2.4703282292062328e-324"_fs) == std::numeric_limits<double>::denorm_min());
static_assert(*parse_number<double>("2.2250738585072014e-308"_fs) == std::numeric_limits<double>::min());
static_assert(*parse_number<float>("3.4028234663852886e38"_fs) == std::numeric_limits<float>::max());
static_assert(parse_number<float>("3.4028236e38"_fs).error() == std::errc::result_out_of_range);
static_assert(*parse_number<long double>("1.5"_fs) == 1.5L);
// 小数部が 18 桁を超えても有効桁を落とさない（小数点位置のずれの回帰）
static_assert(*parse_number<double>("3.14159265358979323846"_fs) == 3.14159265358979323846);
static_assert(*parse_number<double>("0.1234567890123456789"_fs) == 0.1234567890123456789);
static_assert(*parse_number<double>("0.0001234567890123456789"_fs) == 0.0001234567890123456789);
// 保持上限付近まで有効桁がある値でも big_uint の容量内で正しく変換できる
static_assert([] {
  constexpr auto long_hi = "1."_fs + repeat_char<1139, '9'>() + "e307"_fs;
  constexpr auto v = parse_number<double>(long_hi);
  return v.has_value() && *v == 2e307;
}());
static_assert([] {
  constexpr auto long_lo = "1."_fs + repeat_char<1139, '9'>() + "e-307"_fs;
  constexpr auto v = parse_number<double>(long_lo);
  return v.has_value() && *v == 2e-307;
}());
static_assert(parse_number<double>("1."_fs + repeat_char<1139, '9'>() + "e-324"_fs).error() == std::errc::result_out_of_range);
// 不正文字は桁あふれより優先して invalid_argument を返す
static_assert(parse_number<long long>("999999999999999999999999999xyz"_fs).error() == std::errc::invalid_argument);
static_assert(parse_number<unsigned long long>("999999999999999999999999999xyz"_fs).error() == std::errc::invalid_argument);
static_assert(parse_number<long long>("999999999999999999999999999"_fs).error() == std::errc::result_out_of_range);
static_assert(parse_number<unsigned long long>("999999999999999999999999999"_fs).error() == std::errc::result_out_of_range);
// big_uint の容量境界ちょうどまで使えること
static_assert([] {
  detail::big_uint<2> value{};
  value.set_u64(UINT64_MAX);
  return value.size == 2 && value.bit_length() == 64;
}());
static_assert([] {
  detail::big_uint<2> value{};
  value.set_u64(1);
  value.shl_bits(63);
  return value.size == 2 && value.bit_length() == 64;
}());

TEST_CASE("parse_number handles integer boundaries", "[parse_number]") {
  auto constexpr int_max = "2147483647"_fs;
  auto constexpr int_min = "-2147483648"_fs;
  auto constexpr long_long_max = "9223372036854775807"_fs;
  auto constexpr long_long_min = "-9223372036854775808"_fs;
  auto constexpr ulong_long_max = "18446744073709551615"_fs;

  REQUIRE(*parse_number<int>(int_max) == std::numeric_limits<int>::max());
  REQUIRE(*parse_number<int>(int_min) == std::numeric_limits<int>::min());
  REQUIRE(*parse_number<long long>(long_long_max) == std::numeric_limits<long long>::max());
  REQUIRE(*parse_number<long long>(long_long_min) == std::numeric_limits<long long>::min());
  REQUIRE(*parse_number<unsigned long long>(ulong_long_max)
          == std::numeric_limits<unsigned long long>::max());
}

TEST_CASE("parse_number integer prefixes and unsigned negative zero", "[parse_number]") {
  auto constexpr octal = "0o77"_fs;
  auto constexpr leading_zero = "077"_fs;
  auto constexpr invalid_octal = "0o8"_fs;
  auto constexpr neg_zero = "-0"_fs;
  auto constexpr neg_one = "-1"_fs;

  REQUIRE(*parse_number<int>(octal) == 63);
  REQUIRE(*parse_number<int>(leading_zero) == 77);
  REQUIRE(parse_number<int>(invalid_octal).error() == std::errc::invalid_argument);
  REQUIRE(*parse_number<unsigned>(neg_zero) == 0u);
  REQUIRE(parse_number<unsigned>(neg_one).error() == std::errc::invalid_argument);
}

TEST_CASE("parse_number rejects consecutive signs in floating point", "[parse_number]") {
  auto constexpr plus_minus = "+-1.5"_fs;
  auto constexpr plus_plus = "++1.5"_fs;
  for (auto input : {plus_minus, plus_plus}) {
    auto const rd = parse_number<double>(input);
    REQUIRE_FALSE(rd.has_value());
    REQUIRE(rd.error() == std::errc::invalid_argument);
    auto const rf = parse_number<float>(input);
    REQUIRE_FALSE(rf.has_value());
    REQUIRE(rf.error() == std::errc::invalid_argument);
  }

  auto constexpr c1 = parse_number<double>("+-1.5"_fs);
  static_assert(!c1.has_value());
  static_assert(c1.error() == std::errc::invalid_argument);
  auto constexpr c2 = parse_number<double>("++1.5"_fs);
  static_assert(!c2.has_value());
  static_assert(c2.error() == std::errc::invalid_argument);
}

TEST_CASE("parse_number rejects non-finite floating point literals", "[parse_number]") {
  auto constexpr inf = "inf"_fs;
  auto constexpr infinity = "infinity"_fs;
  auto constexpr nan = "nan"_fs;
  auto constexpr neg_inf = "-inf"_fs;
  auto constexpr nan_payload = "nan(123)"_fs;
  auto const check = [](auto const& input) {
    auto const rd = parse_number<double>(input);
    REQUIRE_FALSE(rd.has_value());
    REQUIRE(rd.error() == std::errc::invalid_argument);
    auto const rf = parse_number<float>(input);
    REQUIRE_FALSE(rf.has_value());
    REQUIRE(rf.error() == std::errc::invalid_argument);
  };
  check(inf);
  check(infinity);
  check(nan);
  check(neg_inf);
  check(nan_payload);
}

TEST_CASE("parse_number reports runtime errors via expected", "[parse_number]") {
  auto constexpr alpha = "abc"_fs;
  auto constexpr missing_hex = "0x"_fs;
  auto constexpr invalid_binary = "0b102"_fs;
  auto constexpr invalid_octal = "0o8"_fs;
  auto constexpr leading_space = " -1"_fs;
  auto constexpr negative_unsigned = "-1"_fs;
  auto constexpr malformed_float = "1.0.0"_fs;
  auto constexpr invalid_exponent = "1e"_fs;
  auto constexpr float_overflow = "1e999"_fs;
  auto constexpr int_overflow = "2147483648"_fs;

  auto const check_invalid = [](auto const& v) {
    REQUIRE_FALSE(v.has_value());
    REQUIRE(v.error() == std::errc::invalid_argument);
  };
  auto const check_range = [](auto const& v) {
    REQUIRE_FALSE(v.has_value());
    REQUIRE(v.error() == std::errc::result_out_of_range);
  };

  check_invalid(parse_number<int>(alpha));
  check_invalid(parse_number<int>(missing_hex));
  check_invalid(parse_number<int>(invalid_binary));
  check_invalid(parse_number<int>(invalid_octal));
  check_invalid(parse_number<unsigned>(leading_space));
  check_invalid(parse_number<unsigned>(negative_unsigned));
  check_invalid(parse_number<float>(malformed_float));
  check_invalid(parse_number<double>(invalid_exponent));
  check_range(parse_number<double>(float_overflow));
  check_range(parse_number<int>(int_overflow));
}

TEST_CASE("parse_number integer error priority prefers invalid_argument over out_of_range", "[parse_number]") {
  auto constexpr overflow_with_suffix = "999999999999999999999999999xyz"_fs;
  auto constexpr overflow_only = "999999999999999999999999999"_fs;
  auto constexpr invalid_hex = "0xFFFFFFFFFFFFFFFFFFFFFFFFG"_fs;
  auto constexpr overflow_hex = "0xFFFFFFFFFFFFFFFFFFFFFFFF"_fs;

  auto const check_invalid = [](auto const& v) {
    REQUIRE_FALSE(v.has_value());
    REQUIRE(v.error() == std::errc::invalid_argument);
  };
  auto const check_range = [](auto const& v) {
    REQUIRE_FALSE(v.has_value());
    REQUIRE(v.error() == std::errc::result_out_of_range);
  };

  check_invalid(parse_number<int>(overflow_with_suffix));
  check_invalid(parse_number<long long>(overflow_with_suffix));
  check_invalid(parse_number<unsigned>(overflow_with_suffix));
  check_invalid(parse_number<unsigned long long>(overflow_with_suffix));
  check_invalid(parse_number<long long>(invalid_hex));
  check_invalid(parse_number<unsigned long long>(invalid_hex));
  check_range(parse_number<int>(overflow_only));
  check_range(parse_number<long long>(overflow_only));
  check_range(parse_number<unsigned>(overflow_only));
  check_range(parse_number<unsigned long long>(overflow_only));
  check_range(parse_number<long long>(overflow_hex));
  check_range(parse_number<unsigned long long>(overflow_hex));
}

TEST_CASE("parse_number float exponent range", "[parse_number]") {
  SECTION("large and small exponents are accepted") {
    REQUIRE(*parse_number<double>("1e300"_fs) == 1e300);
    REQUIRE(*parse_number<double>("1e-300"_fs) == 1e-300);
    REQUIRE(*parse_number<float>("1e38"_fs) == 1e38f);
  }
  SECTION("overflow reports result_out_of_range") {
    auto const d = parse_number<double>("1e309"_fs);
    REQUIRE_FALSE(d.has_value());
    REQUIRE(d.error() == std::errc::result_out_of_range);

    auto const f = parse_number<float>("1e39"_fs);
    REQUIRE_FALSE(f.has_value());
    REQUIRE(f.error() == std::errc::result_out_of_range);

    auto const dn = parse_number<double>("-10e308"_fs);
    REQUIRE_FALSE(dn.has_value());
    REQUIRE(dn.error() == std::errc::result_out_of_range);

    auto const fn = parse_number<float>("-10e38"_fs);
    REQUIRE_FALSE(fn.has_value());
    REQUIRE(fn.error() == std::errc::result_out_of_range);
  }
}

TEST_CASE("parse_number compile-time and runtime results match bitwise", "[parse_number]") {
#define CHECK_PARITY(lit)                                                          \
  do {                                                                             \
    constexpr auto ct = *parse_number<double>(lit);                                \
    auto const rt = *parse_number<double>(FrozenString{lit});                      \
    REQUIRE(std::bit_cast<std::uint64_t>(ct) == std::bit_cast<std::uint64_t>(rt)); \
  } while (false)
  CHECK_PARITY("0.1");
  CHECK_PARITY("-0.0");
  CHECK_PARITY("1e-320");
  CHECK_PARITY("5e-324");
  CHECK_PARITY("1.5e-300");
  CHECK_PARITY("3.14159265358979323846");
  CHECK_PARITY("1.7976931348623157e308");
  CHECK_PARITY("0.01e309");
  CHECK_PARITY("1000000000e-330");
#undef CHECK_PARITY
}

TEST_CASE("parse_number uses sticky digits beyond the retained precision", "[parse_number]") {
  constexpr auto sticky = "1.00000000000000011102230246251565404236316680908203125"_fs + repeat_char<1100, '0'>() + "1"_fs;
  constexpr auto parsed = *parse_number<double>(sticky);
  auto const runtime = *parse_number<double>(sticky);
  static_assert(parsed == 1.0 + std::numeric_limits<double>::epsilon());
  REQUIRE(parsed == runtime);
}
