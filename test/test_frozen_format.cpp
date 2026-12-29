#include "frozenchars/frozen_format.hpp"
#include "frozenchars/minify.hpp"
#include "frozenchars/multiline.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdio>
#include <cstring>
#include <limits>

/** @brief frozen_format によるコンパイル時書式整形のテスト */

using namespace frozenchars;
using namespace frozenchars::literals;

TEST_CASE("frozen_format basic {} replacement", "[frozen_format]") {
  auto r1 = frozen_format<"value={}"_fs>(42);
  REQUIRE(strcmp(r1.sv().data(), "value=42") == 0);

  auto r2 = frozen_format<"hello {}!"_fs>("world");
  REQUIRE(strcmp(r2.sv().data(), "hello world!") == 0);

  auto r3 = frozen_format<"{}+{}={}"_fs>(1, 2, 3);
  REQUIRE(strcmp(r3.sv().data(), "1+2=3") == 0);

  auto r4 = frozen_format<"{{hello}}"_fs>();
  REQUIRE(strcmp(r4.sv().data(), "{hello}") == 0);

  auto r5 = frozen_format<"no placeholders"_fs>();
  REQUIRE(strcmp(r5.sv().data(), "no placeholders") == 0);
}

TEST_CASE("frozen_format negative numbers", "[frozen_format]") {
  auto r = frozen_format<"{}"_fs>(-42);
  REQUIRE(strcmp(r.sv().data(), "-42") == 0);
}

TEST_CASE("frozen_format float", "[frozen_format]") {
  auto r = frozen_format<"{:.2f}"_fs>(3.14159);
  REQUIRE(strcmp(r.sv().data(), "3.14") == 0);
}

TEST_CASE("frozen_format bool", "[frozen_format]") {
  auto r1 = frozen_format<"{}"_fs>(true);
  REQUIRE(strcmp(r1.sv().data(), "true") == 0);
  auto r2 = frozen_format<"{}"_fs>(false);
  REQUIRE(strcmp(r2.sv().data(), "false") == 0);
}

TEST_CASE("frozen_format char", "[frozen_format]") {
  auto r = frozen_format<"{}"_fs>('A');
  REQUIRE(strcmp(r.sv().data(), "A") == 0);
}

TEST_CASE("frozen_format integer types", "[frozen_format]") {
  SECTION("decimal") {
    auto r = frozen_format<"{:d}"_fs>(255);
    REQUIRE(strcmp(r.sv().data(), "255") == 0);
  }
  SECTION("hex lowercase") {
    auto r = frozen_format<"{:x}"_fs>(255);
    REQUIRE(strcmp(r.sv().data(), "ff") == 0);
  }
  SECTION("hex uppercase") {
    auto r = frozen_format<"{:X}"_fs>(255);
    REQUIRE(strcmp(r.sv().data(), "FF") == 0);
  }
  SECTION("octal") {
    auto r = frozen_format<"{:o}"_fs>(255);
    REQUIRE(strcmp(r.sv().data(), "377") == 0);
  }
  SECTION("binary") {
    auto r = frozen_format<"{:b}"_fs>(255);
    REQUIRE(strcmp(r.sv().data(), "11111111") == 0);
  }
  SECTION("binary uppercase") {
    auto r = frozen_format<"{:B}"_fs>(5);
    REQUIRE(r.sv() == "101");
  }
  SECTION("zero") {
    auto r = frozen_format<"{:d}"_fs>(0);
    REQUIRE(strcmp(r.sv().data(), "0") == 0);
  }
}

TEST_CASE("frozen_format alignment", "[frozen_format]") {
  SECTION("right align (default)") {
    auto r = frozen_format<"{:10}"_fs>(42);
    REQUIRE(strcmp(r.sv().data(), "        42") == 0);
  }
  SECTION("left align") {
    auto r = frozen_format<"{:<10}"_fs>(42);
    REQUIRE(strcmp(r.sv().data(), "42        ") == 0);
  }
  SECTION("center") {
    auto r = frozen_format<"{:^10}"_fs>(42);
    REQUIRE(strcmp(r.sv().data(), "    42    ") == 0);
  }
  SECTION("custom fill") {
    auto r = frozen_format<"{:*<10}"_fs>(42);
    REQUIRE(strcmp(r.sv().data(), "42********") == 0);
  }
  SECTION("right align keeps sign") {
    auto r = frozen_format<"{:>10}"_fs>(-42);
    REQUIRE(strcmp(r.sv().data(), "       -42") == 0);
  }
  SECTION("center align keeps sign") {
    auto r = frozen_format<"{:^10}"_fs>(-42);
    REQUIRE(strcmp(r.sv().data(), "   -42    ") == 0);
  }
  SECTION("alignment characters are accepted as fill") {
    constexpr auto r1 = frozen_format<"{:<<5}"_fs>(42);
    static_assert(r1.sv() == "42<<<");
    REQUIRE(r1.sv() == "42<<<");
    constexpr auto r2 = frozen_format<"{:>>5}"_fs>(42);
    static_assert(r2.sv() == ">>>42");
    REQUIRE(r2.sv() == ">>>42");
    constexpr auto r3 = frozen_format<"{:^^6}"_fs>(42);
    static_assert(r3.sv() == "^^42^^");
    REQUIRE(r3.sv() == "^^42^^");
  }
}

TEST_CASE("frozen_format sign", "[frozen_format]") {
  SECTION("always sign") {
    auto r1 = frozen_format<"{:+}"_fs>(42);
    REQUIRE(strcmp(r1.sv().data(), "+42") == 0);
    auto r2 = frozen_format<"{:+}"_fs>(-42);
    REQUIRE(strcmp(r2.sv().data(), "-42") == 0);
  }
  SECTION("space for positive") {
    auto r = frozen_format<"{: }"_fs>(42);
    REQUIRE(strcmp(r.sv().data(), " 42") == 0);
  }
}

TEST_CASE("frozen_format zero-pad", "[frozen_format]") {
  SECTION("basic zero pad") {
    auto r = frozen_format<"{:010}"_fs>(42);
    REQUIRE(strcmp(r.sv().data(), "0000000042") == 0);
  }
  SECTION("zero pad hex") {
    auto r = frozen_format<"{:08x}"_fs>(255);
    REQUIRE(strcmp(r.sv().data(), "000000ff") == 0);
  }
  SECTION("zero pad is ignored for non-finite values") {
    constexpr auto inf = frozen_format<"{:06f}"_fs>(std::numeric_limits<double>::infinity());
    static_assert(inf.sv() == "   inf");
    REQUIRE(inf.sv() == "   inf");
    REQUIRE(frozen_format<"{:06f}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "  -inf");
    REQUIRE(frozen_format<"{:06f}"_fs>(std::numeric_limits<double>::quiet_NaN()).sv() == "   nan");
    REQUIRE(frozen_format<"{:+06f}"_fs>(std::numeric_limits<double>::infinity()).sv() == "  +inf");
    REQUIRE(frozen_format<"{:06e}"_fs>(std::numeric_limits<double>::infinity()).sv() == "   inf");
    REQUIRE(frozen_format<"{:06g}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "  -inf");
    REQUIRE(frozen_format<"{:^06f}"_fs>(std::numeric_limits<double>::infinity()).sv() == " inf  ");
    REQUIRE(frozen_format<"{:06.2f}"_fs>(1.5).sv() == "001.50");
    REQUIRE(frozen_format<"{:06.2f}"_fs>(-1.5).sv() == "-01.50");
  }
}

TEST_CASE("frozen_format float types", "[frozen_format]") {
  SECTION("fixed default precision") {
    auto r = frozen_format<"{:f}"_fs>(3.14);
    REQUIRE(strcmp(r.sv().data(), "3.140000") == 0);
  }
  SECTION("fixed uppercase") {
    auto r = frozen_format<"{:F}"_fs>(1.5);
    REQUIRE(r.sv() == "1.500000");
    REQUIRE(frozen_format<"{:F}"_fs>(std::numeric_limits<double>::infinity()).sv() == "INF");
    REQUIRE(frozen_format<"{:F}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "-INF");
    REQUIRE(frozen_format<"{:F}"_fs>(std::numeric_limits<double>::quiet_NaN()).sv() == "NAN");
    REQUIRE(frozen_format<"{:F}"_fs>(1e19).sv() == "1.000000E+19");
  }
  SECTION("fixed with precision") {
    auto r = frozen_format<"{:.2f}"_fs>(3.14159);
    REQUIRE(strcmp(r.sv().data(), "3.14") == 0);
  }
  SECTION("scientific uppercase") {
    auto r = frozen_format<"{:E}"_fs>(1.5);
    REQUIRE(r.sv() == "1.500000E+00");
    REQUIRE(frozen_format<"{:E}"_fs>(std::numeric_limits<double>::infinity()).sv() == "INF");
    REQUIRE(frozen_format<"{:E}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "-INF");
    REQUIRE(frozen_format<"{:E}"_fs>(std::numeric_limits<double>::quiet_NaN()).sv() == "NAN");
  }
}

TEST_CASE("frozen_format string types", "[frozen_format]") {
  REQUIRE(frozen_format<"{:s}"_fs>(true).sv() == "true");
  REQUIRE(frozen_format<"{:s}"_fs>("hello").sv() == "hello");
  REQUIRE(frozen_format<"{:c}"_fs>("hello").sv() == "h");
  REQUIRE(frozen_format<"{:c}"_fs>('A').sv() == "A");
}

TEST_CASE("frozen_format float rounding", "[frozen_format]") {
  // 小数部は最近接偶数丸め（std::format と同じ規則）
  SECTION("round half to even") {
    REQUIRE(frozen_format<"{:.2f}"_fs>(0.125).sv() == "0.12");
    REQUIRE(frozen_format<"{:.2f}"_fs>(2.675).sv() == "2.67");
    REQUIRE(frozen_format<"{:.1f}"_fs>(0.999).sv() == "1.0");
    REQUIRE(frozen_format<"{:.2f}"_fs>(0.57).sv() == "0.57");
    REQUIRE(frozen_format<"{:.3f}"_fs>(0.0009999).sv() == "0.001");
  }
  SECTION("scientific carries into exponent") {
    REQUIRE(frozen_format<"{:.3e}"_fs>(9.9999).sv() == "1.000e+01");
    REQUIRE(frozen_format<"{:.2e}"_fs>(1234.5).sv() == "1.23e+03");
  }
  SECTION("general picks prefix and strips trailing zeros") {
    REQUIRE(frozen_format<"{}"_fs>(3.14).sv() == "3.14");
    REQUIRE(frozen_format<"{}"_fs>(100000.0).sv() == "100000");
    REQUIRE(frozen_format<"{}"_fs>(1000000.0).sv() == "1e+06");
    REQUIRE(frozen_format<"{}"_fs>(0.0001).sv() == "0.0001");
    REQUIRE(frozen_format<"{}"_fs>(1e-5).sv() == "1e-05");
    REQUIRE(frozen_format<"{}"_fs>(123456789.0).sv() == "123456789");
  }
  SECTION("values beyond long long use scientific instead of wrapping") {
    REQUIRE(frozen_format<"{:.0f}"_fs>(1e19).sv() == "1e+19");
    REQUIRE(frozen_format<"{}"_fs>(1e19).sv() == "1e+19");
  }
  SECTION("non-finite values") {
    REQUIRE(frozen_format<"{:.2f}"_fs>(std::numeric_limits<double>::quiet_NaN()).sv() == "nan");
    REQUIRE(frozen_format<"{}"_fs>(std::numeric_limits<double>::infinity()).sv() == "inf");
    REQUIRE(frozen_format<"{:.2f}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "-inf");
  }
}

TEST_CASE("frozen_format general uppercase non-finite values", "[frozen_format]") {
  REQUIRE(frozen_format<"{:G}"_fs>(std::numeric_limits<double>::infinity()).sv() == "INF");
  REQUIRE(frozen_format<"{:G}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "-INF");
  REQUIRE(frozen_format<"{:G}"_fs>(std::numeric_limits<double>::quiet_NaN()).sv() == "NAN");
  REQUIRE(frozen_format<"{:.3G}"_fs>(std::numeric_limits<double>::infinity()).sv() == "INF");
  REQUIRE(frozen_format<"{:.3G}"_fs>(-std::numeric_limits<double>::infinity()).sv() == "-INF");
  REQUIRE(frozen_format<"{:.3G}"_fs>(std::numeric_limits<double>::quiet_NaN()).sv() == "NAN");
}

TEST_CASE("frozen_format general format with explicit precision", "[frozen_format]") {
  // 明示精度は有効桁数（std::format の 'g' と同じ）
  REQUIRE(frozen_format<"{:.3g}"_fs>(1234.0).sv() == "1.23e+03");
  REQUIRE(frozen_format<"{:.3g}"_fs>(0.00123).sv() == "0.00123");
  REQUIRE(frozen_format<"{:.3g}"_fs>(0.00001).sv() == "1e-05");
  REQUIRE(frozen_format<"{:.3}"_fs>(12.3456).sv() == "12.3");
  REQUIRE(frozen_format<"{:.1g}"_fs>(0.0).sv() == "0");
  REQUIRE(frozen_format<"{:.3G}"_fs>(1234.0).sv() == "1.23E+03");
  // 丸め繰り上がりで 10 進指数が増える境界
  REQUIRE(frozen_format<"{:.1g}"_fs>(9.999).sv() == "1e+01");
  REQUIRE(frozen_format<"{:.2g}"_fs>(99.99).sv() == "1e+02");
  // long long 範囲を超える値でも固定小数点表現を選択した場合は正確な 10 進展開を使う
  REQUIRE(frozen_format<"{:.20g}"_fs>(1.5e19).sv() == "15000000000000000000");
  REQUIRE(frozen_format<"{:.20g}"_fs>(9.223372036854776e18).sv() == "9223372036854775808");
  REQUIRE(frozen_format<"{:.20g}"_fs>(-1.5e19).sv() == "-15000000000000000000");
  REQUIRE(frozen_format<"{:.20g}"_fs>(1.2345678901234567e20).sv() == "1.2345678901234566758e+20");
  REQUIRE(frozen_format<"{:.25g}"_fs>(1.2345678901234567e20).sv() == "123456789012345667584");
}

TEST_CASE("frozen_format general default precision handles extreme exponents", "[frozen_format]") {
  constexpr auto huge = frozen_format<"{}"_fs>(1e100);
  static_assert(huge.sv() == "1e+100");
  REQUIRE(huge.sv() == "1e+100");
  REQUIRE(frozen_format<"{}"_fs>(-1e100).sv() == "-1e+100");
  REQUIRE(frozen_format<"{:g}"_fs>(1e308).sv() == "1e+308");
  REQUIRE(frozen_format<"{:g}"_fs>(1e-100).sv() == "1e-100");
  REQUIRE(frozen_format<"{}"_fs>(std::numeric_limits<double>::max()).sv() == "1.797693e+308");
}

TEST_CASE("frozen_format preserves negative NaN sign", "[frozen_format]") {
  constexpr auto neg_nan = -std::numeric_limits<double>::quiet_NaN();
  constexpr auto pos_nan = std::numeric_limits<double>::quiet_NaN();
  constexpr auto r1 = frozen_format<"{:f}"_fs>(neg_nan);
  static_assert(r1.sv() == "-nan");
  REQUIRE(r1.sv() == "-nan");
  REQUIRE(frozen_format<"{:+f}"_fs>(neg_nan).sv() == "-nan");
  REQUIRE(frozen_format<"{:e}"_fs>(neg_nan).sv() == "-nan");
  REQUIRE(frozen_format<"{:g}"_fs>(neg_nan).sv() == "-nan");
  REQUIRE(frozen_format<"{:F}"_fs>(neg_nan).sv() == "-NAN");
  REQUIRE(frozen_format<"{:f}"_fs>(pos_nan).sv() == "nan");
  REQUIRE(frozen_format<"{:+f}"_fs>(pos_nan).sv() == "+nan");
}

TEST_CASE("frozen_format preserves negative zero", "[frozen_format]") {
  REQUIRE(frozen_format<"{:.2f}"_fs>(-0.0).sv() == "-0.00");
  REQUIRE(frozen_format<"{:.2e}"_fs>(-0.0).sv() == "-0.00e+00");
  REQUIRE(frozen_format<"{}"_fs>(-0.0).sv() == "-0");
}

TEST_CASE("frozen_format edge cases", "[frozen_format]") {
  SECTION("empty string arg") {
    auto r = frozen_format<"[{}]"_fs>("");
    REQUIRE(strcmp(r.sv().data(), "[]") == 0);
  }
  SECTION("empty string with :c does not read out of bounds") {
    auto constexpr r = frozen_format<"[{:c}]"_fs>("");
    static_assert(r.sv() == "[]");
    REQUIRE(r.sv() == "[]");
  }
  SECTION("long long min formats without signed overflow") {
    auto constexpr r = frozen_format<"{}"_fs>(std::numeric_limits<long long>::min());
    static_assert(r.sv() == "-9223372036854775808");
    REQUIRE(r.sv() == "-9223372036854775808");
  }
  SECTION("long literal") {
    auto r = frozen_format<"Hello, {}! Welcome to {}."_fs>("world", "frozenchars");
    REQUIRE(strcmp(r.sv().data(), "Hello, world! Welcome to frozenchars.") == 0);
  }
}

TEST_CASE("frozen_format Capacity", "[frozen_format]") {
  SECTION("default capacity 4096") {
    auto r = frozen_format<"value={}"_fs>(42);
    REQUIRE(r.length == 8);
    REQUIRE(strcmp(r.sv().data(), "value=42") == 0);
  }
  SECTION("large capacity exceeds 4096") {
    // string_view リテラルはコンパイル時評価可能なので、consteval な frozen_format に渡せる
    constexpr std::string_view big = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx";
    auto r = frozen_format<"{}"_fs, 9000>(big);
    REQUIRE(r.length == 5000);
    REQUIRE(r.sv().size() == 5000);
  }
  SECTION("small capacity truncates mid-string") {
    // Capacity=5 の場合、"big hello" は途中で切り捨てられ "big " (4文字) になる
    auto r = frozen_format<"big {}"_fs, 5>("hello");
    REQUIRE(r.length == 4);
    REQUIRE(strcmp(r.sv().data(), "big ") == 0);
  }
  SECTION("small capacity truncates numeric field") {
    // "{:08X}" と 0xABCD は "0000ABCD" (8文字)。Capacity=4 で "000" (3文字) に切り捨て
    auto r = frozen_format<"{:08X}"_fs, 4>(0xABCD);
    REQUIRE(r.length == 3);
    REQUIRE(strcmp(r.sv().data(), "000") == 0);
  }
  SECTION("small capacity truncates literal") {
    // リテラル "abcdef" は 6文字。Capacity=3 で "ab" (2文字) に切り捨て
    auto r = frozen_format<"abcdef"_fs, 3>();
    REQUIRE(r.length == 2);
    REQUIRE(strcmp(r.sv().data(), "ab") == 0);
  }
}

TEST_CASE("frozen_format zero flag with leading-zero width", "[frozen_format]") {
  // 独自拡張: ゼロフラグに続く '0' は幅の桁として扱う（"{:005d}" はゼロ埋め幅 5）
  constexpr auto R1 = frozen_format<"{:005d}"_fs>(42);
  static_assert(R1.sv() == "00042");
  REQUIRE(R1.sv() == "00042");

  constexpr auto R2 = frozen_format<"{:0005d}"_fs>(-42);
  static_assert(R2.sv() == "-0042");
  REQUIRE(R2.sv() == "-0042");

  constexpr auto R3 = frozen_format<"{:005}"_fs>(123456);
  static_assert(R3.sv() == "123456");
  REQUIRE(R3.sv() == "123456");

  constexpr auto R4 = frozen_format<"{:+005d}"_fs>(42);
  static_assert(R4.sv() == "+0042");
  REQUIRE(R4.sv() == "+0042");

  constexpr auto R5 = frozen_format<"{:008x}"_fs>(255);
  static_assert(R5.sv() == "000000ff");
  REQUIRE(R5.sv() == "000000ff");

  constexpr auto R6 = frozen_format<"{:008.2f}"_fs>(3.14);
  static_assert(R6.sv() == "00003.14");
  REQUIRE(R6.sv() == "00003.14");

  constexpr auto R7 = frozen_format<"{:<005d}"_fs>(42);
  static_assert(R7.sv() == "42   ");
  REQUIRE(R7.sv() == "42   ");

  constexpr auto R8 = frozen_format<"{:0>005d}"_fs>(42);
  static_assert(R8.sv() == "00042");
  REQUIRE(R8.sv() == "00042");

  constexpr auto R9 = frozen_format<"{:009999999999999d}"_fs, 10000>(42);
  STATIC_CHECK(R9.sv().size() == 9999);
}

TEST_CASE("frozen_format huge width and precision saturate", "[frozen_format]") {
  // 幅・精度は 9999 で飽和し、定数評価中の符号付きオーバーフローを防ぐ
  constexpr auto wide = frozen_format<"{:99999999999}", 10000>(1);
  static_assert(wide.sv().size() == 9999);
  REQUIRE(wide.sv().size() == 9999);
  REQUIRE(wide.sv().ends_with("1"));

  constexpr auto precise = frozen_format<"{:.99999999999f}", 10002>(1.0);
  static_assert(precise.sv().size() == 10001);
  REQUIRE(precise.sv().size() == 10001);
  REQUIRE(precise.sv().starts_with("1."));
  REQUIRE(precise.sv().ends_with("00"));

  constexpr std::string_view huge_width = "{:99999999999}";
  constexpr auto spec_w = detail::parse_spec(huge_width.data(), huge_width.size(), 0, huge_width.size() - 1);
  static_assert(spec_w.width == 9999);
  constexpr std::string_view huge_precision = "{:.99999999999f}";
  constexpr auto spec_p = detail::parse_spec(huge_precision.data(), huge_precision.size(), 0, huge_precision.size() - 1);
  static_assert(spec_p.precision == 9999 && spec_p.type == 'f');
}

TEST_CASE("frozen_format general precision is not clamped to 18 digits", "[frozen_format]") {
  constexpr auto third = frozen_format<"{:.25g}"_fs>(1.0 / 3.0);
  static_assert(third.sv() == "0.3333333333333333148296163");
  REQUIRE(third.sv() == "0.3333333333333333148296163");
  REQUIRE(frozen_format<"{:.20g}"_fs>(1.0 / 3.0).sv() == "0.33333333333333331483");
}

TEST_CASE("max_precision_in ignores text outside format fields", "[frozen_format]") {
  constexpr std::string_view literal = "192.168.0.10000 {}";
  static_assert(detail::max_precision_in(literal.data(), literal.size()) == 0);
  constexpr std::string_view fields = "{:.25g} {:3d} {{.999}}";
  static_assert(detail::max_precision_in(fields.data(), fields.size()) == 25);

  constexpr auto r = frozen_format<"192.168.0.10000 {}"_fs>(42);
  static_assert(r.sv() == "192.168.0.10000 42");
  REQUIRE(r.sv() == "192.168.0.10000 42");
}

TEST_CASE("frozen_format float rounding matches exact double value", "[frozen_format]") {
  // 最近接偶数丸めを倍精度の乗算結果ではなく入力 double の正確な 10 進値で判定する
  REQUIRE(frozen_format<"{:.2f}"_fs>(0.005).sv() == "0.01");
  REQUIRE(frozen_format<"{:.2f}"_fs>(0.015).sv() == "0.01");
  REQUIRE(frozen_format<"{:.17g}"_fs>(0.1).sv() == "0.10000000000000001");
  REQUIRE(frozen_format<"{:.20f}"_fs>(0.1).sv() == "0.10000000000000000555");
}

TEST_CASE("frozen_format explicit alignment ignores zero padding", "[frozen_format]") {
  REQUIRE(frozen_format<"{:<08}"_fs>(42).sv() == "42      ");
  REQUIRE(frozen_format<"{:>08}"_fs>(42).sv() == "      42");
  REQUIRE(frozen_format<"{:^08}"_fs>(42).sv() == "   42   ");
  REQUIRE(frozen_format<"{:<08}"_fs>(-42).sv() == "-42     ");
  REQUIRE(frozen_format<"{:<08.2f}"_fs>(1.5).sv() == "1.50    ");
  REQUIRE(frozen_format<"{:>08.2f}"_fs>(1.5).sv() == "    1.50");
  REQUIRE(frozen_format<"{:^08.2f}"_fs>(1.5).sv() == "  1.50  ");
}

TEST_CASE("frozen_format supports float precision beyond the legacy 128 byte work buffer", "[frozen_format]") {
  // 作業バッファは書式文字列の精度に追従する（旧実装は char[128] 固定で
  // {:.124}f を超える精度でバッファ外へ書き込んでいた）
  auto const wide = frozen_format<"{:.200f}">(1.5);
  REQUIRE(wide.sv().size() == 202);
  REQUIRE(wide.sv().starts_with("1.5"));
  REQUIRE(wide.sv().ends_with("00"));

  auto const sci = frozen_format<"{:.120e}">(1.5);
  REQUIRE(sci.sv().size() == 126);
  REQUIRE(sci.sv().ends_with("e+00"));

  // 汎用形式（'g'）は末尾のゼロを落として短い方を採用するため、結果は "{:.300}" でも "1.5"
  auto const general = frozen_format<"{:.300}">(1.5);
  REQUIRE(general.sv() == "1.5");
}
#if defined(__cpp_lib_constexpr_format)
TEST_CASE("frozen_std_format basic formatting", "[frozen_format][frozen_std_format]") {
  constexpr auto value = frozen_std_format<"value={}"_fs>(42);
  STATIC_CHECK(value.sv() == "value=42");
  STATIC_CHECK(value.length == 8);
  STATIC_CHECK(value.buffer[value.length] == '\0');

  constexpr auto mixed = frozen_std_format<"{}:{:.2f}"_fs>(std::string_view{"pi"}, 3.14159);
  STATIC_CHECK(mixed.sv() == "pi:3.14");
}

TEST_CASE("frozen_std_format capacity boundary", "[frozen_format][frozen_std_format]") {
  // 出力 "42" (2 文字) + 終端 '\0' で Capacity=3 がちょうど収まる上限
  constexpr auto exact = frozen_std_format<"{}"_fs, 3>(42);
  STATIC_CHECK(exact.buffer.size() == 3);
  STATIC_CHECK(exact.length == 2);
  STATIC_CHECK(exact.sv() == "42");
  STATIC_CHECK(exact.buffer[exact.length] == '\0');

  constexpr auto roomy = frozen_std_format<"{}"_fs, 8>(42);
  STATIC_CHECK(roomy.sv() == "42");
  STATIC_CHECK(roomy.buffer[roomy.length] == '\0');
}
#endif
