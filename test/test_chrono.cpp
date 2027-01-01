#include "catch2/catch_all.hpp"

#include "frozenchars/literals.hpp"
#include "frozenchars/log.hpp"
#include "frozenchars/chrono.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;
using namespace std::chrono;

/** @brief ISO 日付/日時のパース・フォーマット、__DATE__ マクロのパース、コンパイルタイムスタンプのコンパイル時テスト。 */
// ========== ISO 日付のパース ==========

TEST_CASE("parse_iso_date - NTTP") {
  STATIC_CHECK(parse_iso_date<"2026-07-04"_fs>() == year{2026}/7/4);
  STATIC_CHECK(parse_iso_date<"2000-01-01"_fs>() == year{2000}/1/1);
  STATIC_CHECK(parse_iso_date<"2024-02-29"_fs>() == year{2024}/2/29);
  STATIC_CHECK(parse_iso_date<"1999-12-31"_fs>() == year{1999}/12/31);
}

TEST_CASE("parse_iso_date - runtime constexpr") {
  constexpr auto d1 = parse_iso_date("2026-07-04"_fs);
  STATIC_CHECK(d1.has_value());
  STATIC_CHECK(*d1 == year{2026}/7/4);

  constexpr auto d2 = parse_iso_date("2001-09-11"_fs);
  STATIC_CHECK(d2.has_value());
  STATIC_CHECK(*d2 == year{2001}/9/11);
}

TEST_CASE("parse_iso_date - invalid dates are rejected") {
  auto const not_a_date = parse_iso_date("2023-02-30"_fs);
  REQUIRE_FALSE(not_a_date.has_value());
  REQUIRE(not_a_date.error() == std::errc::invalid_argument);

  auto const bad_digits = parse_iso_date("2026-0a-01"_fs);
  REQUIRE_FALSE(bad_digits.has_value());
  REQUIRE(bad_digits.error() == std::errc::invalid_argument);
}

TEST_CASE("parse_iso_date - malformed capacity is rejected before access") {
  constexpr auto forged = [] {
    FrozenString<2> s;
    s.length = 10;
    return s;
  }();
  STATIC_CHECK_FALSE(parse_iso_date(forged).has_value());
}

// ========== ISO 日時のパース ==========

TEST_CASE("parse_iso_datetime - UTC") {
  STATIC_CHECK(parse_iso_datetime<"2026-07-04T14:30:00Z"_fs>()
               == sys_days{year{2026}/7/4} + hours{14} + minutes{30});

  STATIC_CHECK(parse_iso_datetime<"2026-07-04T14:30:00"_fs>()
               == sys_days{year{2026}/7/4} + hours{14} + minutes{30});
}

TEST_CASE("parse_iso_datetime - timezone offset") {
  // +09:00 → 9時間減算して UTC
  constexpr auto with_offset = parse_iso_datetime<"2026-07-04T14:30:00+09:00"_fs>();
  constexpr auto utc_ref = parse_iso_datetime<"2026-07-04T05:30:00Z"_fs>();
  STATIC_CHECK(with_offset == utc_ref);

  // -05:00 → 5時間加算して UTC
  constexpr auto neg_offset = parse_iso_datetime<"2026-07-04T10:00:00-05:00"_fs>();
  constexpr auto utc_ref2 = parse_iso_datetime<"2026-07-04T15:00:00Z"_fs>();
  STATIC_CHECK(neg_offset == utc_ref2);
}

TEST_CASE("parse_iso_datetime - runtime constexpr") {
  constexpr auto dt = parse_iso_datetime("2024-01-15T09:05:01Z"_fs);
  STATIC_CHECK(dt.has_value());
  STATIC_CHECK(*dt == sys_days{year{2024}/1/15} + hours{9} + minutes{5} + seconds{1});

  constexpr auto lowercase_z = parse_iso_datetime("2024-01-15T09:05:01z"_fs);
  STATIC_CHECK(lowercase_z.has_value());
  STATIC_CHECK(*lowercase_z == *dt);

  constexpr auto no_suffix = parse_iso_datetime("2024-01-15T09:05:01"_fs);
  STATIC_CHECK(no_suffix.has_value());
  STATIC_CHECK(*no_suffix == *dt);

  constexpr auto positive_offset = parse_iso_datetime("2024-01-15T09:05:01+01:30"_fs);
  STATIC_CHECK(positive_offset.has_value());
  STATIC_CHECK(*positive_offset == sys_days{year{2024} / 1 / 15} + hours{7} + minutes{35} + seconds{1});

  constexpr auto negative_offset = parse_iso_datetime("2024-01-15T09:05:01-01:30"_fs);
  STATIC_CHECK(negative_offset.has_value());
  STATIC_CHECK(*negative_offset == sys_days{year{2024} / 1 / 15} + hours{10} + minutes{35} + seconds{1});
}

TEST_CASE("parse_iso_datetime - invalid values are rejected") {
  REQUIRE(parse_iso_datetime("2023-02-30T00:00:00Z"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T24:00:00Z"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00+0a:00"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00+"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00-"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00+24:00"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00+23:60"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00-99:99"_fs).error() == std::errc::invalid_argument);

  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00Z00:00"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00z00:00"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00 00:00"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00+00-00"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("2026-07-04T14:30:00+0:000"_fs).error() == std::errc::invalid_argument);
  // UTC 変換後に年 0..9999 の範囲外となるオフセット付き日時は拒否する
  REQUIRE(parse_iso_datetime("0000-01-01T00:00:00+23:59"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_iso_datetime("9999-12-31T23:59:59-23:59"_fs).error() == std::errc::invalid_argument);
  STATIC_CHECK(*parse_iso_datetime("0000-01-01T00:00:00Z"_fs) == sys_seconds{sys_days{year{0} / 1 / 1}});
  STATIC_CHECK(*parse_iso_datetime("9999-12-31T23:59:59Z"_fs) == sys_seconds{sys_days{year{9999} / 12 / 31}} + hours{23} + minutes{59} + seconds{59});
}

TEST_CASE("parse_iso_datetime - malformed capacity is rejected before access") {
  constexpr auto forged = [] {
    FrozenString<2> s;
    s.length = 19;
    return s;
  }();
  STATIC_CHECK_FALSE(parse_iso_datetime(forged).has_value());
}

// ========== __DATE__ マクロのパース ==========

TEST_CASE("parse_date_macro - known formats") {
  // "Jul  4 2026" — 1桁日付の前に空白2つ
  STATIC_CHECK(parse_date_macro<"Jul  4 2026"_fs>() == year{2026}/7/4);
  // "Sep 14 2026" — 2桁日付の前に空白1つ
  STATIC_CHECK(parse_date_macro<"Sep 14 2026"_fs>() == year{2026}/9/14);
  // "Dec 31 2024"
  STATIC_CHECK(parse_date_macro<"Dec 31 2024"_fs>() == year{2024}/12/31);
  // 全12か月を大文字小文字混在で解釈できる
  STATIC_CHECK(*parse_date_macro("Jan 15 2024"_fs) == year{2024} / 1 / 15);
  STATIC_CHECK(*parse_date_macro("Feb 15 2024"_fs) == year{2024} / 2 / 15);
  STATIC_CHECK(*parse_date_macro("Mar 15 2024"_fs) == year{2024} / 3 / 15);
  STATIC_CHECK(*parse_date_macro("Apr 15 2024"_fs) == year{2024} / 4 / 15);
  STATIC_CHECK(*parse_date_macro("May 15 2024"_fs) == year{2024} / 5 / 15);
  STATIC_CHECK(*parse_date_macro("Jun 15 2024"_fs) == year{2024} / 6 / 15);
  STATIC_CHECK(*parse_date_macro("Jul 15 2024"_fs) == year{2024} / 7 / 15);
  STATIC_CHECK(*parse_date_macro("Aug 15 2024"_fs) == year{2024} / 8 / 15);
  STATIC_CHECK(*parse_date_macro("Sep 15 2024"_fs) == year{2024} / 9 / 15);
  STATIC_CHECK(*parse_date_macro("Oct 15 2024"_fs) == year{2024} / 10 / 15);
  STATIC_CHECK(*parse_date_macro("Nov 15 2024"_fs) == year{2024} / 11 / 15);
  STATIC_CHECK(*parse_date_macro("dEc 15 2024"_fs) == year{2024} / 12 / 15);
  REQUIRE(parse_date_macro("Foo 15 2024"_fs).error() == std::errc::invalid_argument);
}

TEST_CASE("parse_date_macro - runtime constexpr") {
  constexpr auto d = parse_date_macro("Jan 15 2024"_fs);
  STATIC_CHECK(d.has_value());
  STATIC_CHECK(*d == year{2024}/1/15);
}

TEST_CASE("parse_date_macro - invalid runtime values are rejected") {
  REQUIRE(parse_date_macro("Feb 30 2024"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_date_macro("Apr 31 2024"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_date_macro("Jan 00 2024"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_date_macro("Jan 32 2024"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_date_macro("Jan  : 2026"_fs).error() == std::errc::invalid_argument);
  REQUIRE(parse_date_macro("Jan  1 20a6"_fs).error() == std::errc::invalid_argument);
}

TEST_CASE("parse_date_macro - malformed capacity is rejected before access") {
  constexpr auto forged = [] {
    FrozenString<2> s;
    s.length = 11;
    return s;
  }();
  STATIC_CHECK_FALSE(parse_date_macro(forged).has_value());
}

// ========== コンパイルタイムスタンプ ==========

TEST_CASE("compilation_timestamp - is valid sys_seconds") {
  constexpr auto ts = compilation_timestamp();
  // 有効な時刻点であること（エポックではない）
  STATIC_CHECK(ts > sys_seconds{});
  STATIC_CHECK(ts < sys_days{year{2100}/1/1});

  // オフセット指定: JST → UTC
  constexpr auto ts_jst = compilation_timestamp(minutes{540});
  STATIC_CHECK(ts_jst == ts - minutes{540});
}

// ========== ISO 日付のフォーマット ==========

TEST_CASE("format_iso_date - basic") {
  STATIC_CHECK(format_iso_date(year{2026}/7/4) == "2026-07-04"_fs);
  STATIC_CHECK(format_iso_date(year{2000}/1/1) == "2000-01-01"_fs);
  STATIC_CHECK(format_iso_date(year{2024}/12/31) == "2024-12-31"_fs);
}

TEST_CASE("format_iso_date - runtime") {
  auto const ymd = year{1999}/12/31;
  REQUIRE(format_iso_date(ymd) == "1999-12-31"_fs);
}

// ========== ISO 日時のフォーマット ==========

TEST_CASE("format_iso_datetime - basic") {
  STATIC_CHECK(format_iso_datetime(sys_days{year{2026}/7/4} + hours{14} + minutes{30})
               == "2026-07-04T14:30:00Z"_fs);
  STATIC_CHECK(format_iso_datetime(sys_days{year{2000}/1/1} + hours{0} + minutes{0})
               == "2000-01-01T00:00:00Z"_fs);
}

TEST_CASE("format_iso_datetime - runtime") {
  auto const tp = sys_days{year{2024}/12/31} + hours{23} + minutes{59} + seconds{59};
  REQUIRE(format_iso_datetime(tp) == "2024-12-31T23:59:59Z"_fs);
}

TEST_CASE("format_iso_datetime - boundary years") {
  STATIC_CHECK(format_iso_datetime(sys_days{year{0} / 1 / 1}) == "0000-01-01T00:00:00Z"_fs);
  // MSVC の minutes は int 表現のため、sys_days に hours/minutes を直接足すと
  // int の範囲を超えて値が壊れる。sys_seconds に変換してから加算する。
  STATIC_CHECK(format_iso_datetime(sys_seconds{sys_days{year{9999} / 12 / 31}} + hours{23} + minutes{59} + seconds{59}) == "9999-12-31T23:59:59Z"_fs);
}

// ========== ラウンドトリップ ==========

TEST_CASE("roundtrip date") {
  constexpr auto ymd = year{2026}/7/4;
  constexpr auto formatted = format_iso_date(ymd);
  constexpr auto parsed = parse_iso_date(formatted);
  STATIC_CHECK(parsed.has_value());
  STATIC_CHECK(*parsed == ymd);
}

TEST_CASE("roundtrip datetime") {
  constexpr auto tp = sys_days{year{2026}/7/4} + hours{14} + minutes{30} + seconds{5};
  constexpr auto formatted = format_iso_datetime(tp);
  // formatted は "2026-07-04T14:30:05Z"
  constexpr auto parsed = parse_iso_datetime(formatted);
  STATIC_CHECK(parsed.has_value());
  STATIC_CHECK(*parsed == tp);
}
