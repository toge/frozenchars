#include <catch2/catch_test_macros.hpp>

#include <array>
#include <concepts>
#include <limits>
#include <string_view>

#include "frozenchars/log.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

/** @brief constexpr_log によるコンパイル時ロギングのテスト */

// --- コンパイル時蓄積 + 実行時 std::string_view / std::array<std::string_view> 取得 ---

consteval auto make_log() {
  constexpr_log<128, 8> log;
  log.log("first line");
  log.log_format<"value={}"_fs>(42);
  return log;
}

constexpr auto g_log = make_log();

static_assert(g_log.message_count() == 2, "constexpr_log: message count");
static_assert(g_log.sv() == std::string_view("first line\nvalue=42\n"), "constexpr_log: sv");
static_assert(g_log.message(0) == std::string_view("first line"), "constexpr_log: message(0)");
static_assert(g_log.message(1) == std::string_view("value=42"), "constexpr_log: message(1)");

TEST_CASE("constexpr_log runtime string_view access", "[constexpr_log]") {
  std::string_view sv = g_log.sv();
  REQUIRE(sv == "first line\nvalue=42\n");

  std::array<std::string_view, 8> msgs = g_log.messages();
  REQUIRE(msgs[0] == "first line");
  REQUIRE(msgs[1] == "value=42");
  REQUIRE(msgs[7].empty());
  REQUIRE(g_log.message_count() == 2);
}

// --- ログレベル: MinLevel 未満は蓄積されない ---

consteval auto make_level_log() {
  constexpr_log<256, 16, false, log_level::info> log;
  log.log<log_level::trace>("trace msg");
  log.log<log_level::debug>("debug msg");
  log.log<log_level::info>("info msg");
  log.log<log_level::error>("error msg");
  log.log("default info msg");
  return log;
}

constexpr auto g_level_log = make_level_log();

static_assert(g_level_log.message_count() == 3, "level: count");
static_assert(g_level_log.sv() == std::string_view("info msg\nerror msg\ndefault info msg\n"), "level: content");

TEST_CASE("constexpr_log filters below MinLevel", "[constexpr_log]") {
  REQUIRE(g_level_log.message_count() == 3);
  REQUIRE(g_level_log.messages()[0] == "info msg");
  REQUIRE(g_level_log.messages()[1] == "error msg");
  REQUIRE(g_level_log.sv() == "info msg\nerror msg\ndefault info msg\n");
}

// --- フィルタされたメッセージは書式化もスキップされる（不正フォーマットでもコンパイルが通る） ---

consteval auto make_filtered_bad_fmt_log() {
  constexpr_log<256, 16, false, log_level::info> log;
  // trace はフィルタされるため、不正なフォーマット文字列でも frozen_format の検証が走らない
  log.log_format<"{"_fs, log_level::trace>("x");
  log.log_format<"ok={}"_fs>(7);
  return log;
}

constexpr auto g_bad_fmt_log = make_filtered_bad_fmt_log();

static_assert(g_bad_fmt_log.message_count() == 1, "bad fmt: count");
static_assert(g_bad_fmt_log.sv() == std::string_view("ok=7\n"), "bad fmt: content");

// --- ビルド時タイムスタンプ付き ---

consteval auto make_ts_log() {
  constexpr_log<256, 8, true, log_level::trace, build_timestamp()> log;
  log.log("hello");
  log.log("world");
  return log;
}

constexpr auto g_ts_log = make_ts_log();

consteval auto make_fixed_ts_log() {
  constexpr_log<128, 4, true, log_level::trace, detail::parse_build_timestamp("Dec 29 2026", "12:34:56")> log;
  log.log("hello");
  return log;
}

constexpr auto g_fixed_ts_log = make_fixed_ts_log();

static_assert(g_fixed_ts_log.sv() == std::string_view("[2026-12-29T12:34:56] hello\n"), "ts: explicit Timestamp NTTP");

static_assert(std::same_as<decltype(build_timestamp()), FrozenString<21>>, "build_timestamp: return type stays FrozenString<21>");
static_assert(build_timestamp().length == 19, "build_timestamp: no UTC suffix");
static_assert(build_timestamp().sv().find('Z') == std::string_view::npos, "build_timestamp: local time must not have Z");

static_assert(std::same_as<decltype(detail::parse_build_timestamp(std::string_view{}, std::string_view{})), FrozenString<21>>, "parse_build_timestamp: return type");
static_assert(detail::parse_build_timestamp("Dec 29 2026", "12:34:56").sv() == "2026-12-29T12:34:56", "parse_build_timestamp: two-digit day");
static_assert(detail::parse_build_timestamp("Jan  5 2024", "01:02:03").sv() == "2024-01-05T01:02:03", "parse_build_timestamp: single-digit day");

static_assert(g_ts_log.message_count() == 2, "ts: count");
static_assert(g_ts_log.message(0).starts_with("[20"), "ts: starts with build year");
static_assert(g_ts_log.message(0).find("] hello") != std::string_view::npos, "ts: suffix");
static_assert(g_ts_log.message(0).find("Z] hello") == std::string_view::npos, "ts: local time has no Z");

TEST_CASE("constexpr_log with timestamp prefix", "[constexpr_log]") {
  auto const sv = g_ts_log.sv();
  REQUIRE(g_fixed_ts_log.sv() == "[2026-12-29T12:34:56] hello\n");
  REQUIRE(sv.front() == '[');
  REQUIRE(sv.size() > 40);
  REQUIRE(g_ts_log.message(1).find("] world") != std::string_view::npos);
  REQUIRE(g_ts_log.message(1).find("Z] world") == std::string_view::npos);
}

// --- バッファ / メッセージ数上限の飽和 ---

consteval auto make_truncated_log() {
  constexpr_log<16, 4> log;
  log.log("0123456789");
  log.log("0123456789");
  log.log("abcdefghij");
  log.log("klmnopqrst");
  log.log("uvwxyz");
  return log;
}

constexpr auto g_trunc = make_truncated_log();

// 1 行目 "0123456789\n"（11 文字）のみ収まり、以降の行は丸ごと拒否される
static_assert(g_trunc.sv() == "0123456789\n", "trunc: capacity bound");
static_assert(g_trunc.message_count() == 1, "trunc: rejected lines are not counted");

consteval auto make_max_messages_log() {
  constexpr_log<64, 2> log;
  log.log("a");
  log.log("b");
  log.log("c");
  return log;
}

static_assert(make_max_messages_log().message_count() == 2, "trunc: MaxMessages bound");

consteval auto overflow_returns_false() {
  constexpr_log<4> log;
  auto const first = log.log("hello"); // "hello\n" は 6 文字で収まらない
  auto const second = log.log("ab");   // "ab\n" は 3 文字で収まる
  return !first && second && log.message_count() == 1 && log.message(0) == "ab";
}

static_assert(overflow_returns_false(), "trunc: overflowing line returns false and is not stored");

consteval auto exact_fit_log() {
  constexpr_log<6> log;
  auto const ok = log.log("01234"); // "01234\n" はちょうど 6 文字
  auto const bad = log.log("");     // '\n' 1 文字分の空きがない
  return ok && !bad && log.sv() == "01234\n" && log.message_count() == 1 && log.message(0) == "01234";
}

static_assert(exact_fit_log(), "trunc: exact capacity fit is accepted and empty line rejected");

consteval auto small_timestamp_log() {
  constexpr_log<10, 2, true, log_level::trace, build_timestamp()> log; // タイムスタンププレフィクスだけで 23 文字必要
  auto const rejected = log.log("x");
  return !rejected && log.message_count() == 0 && log.sv().empty();
}

static_assert(small_timestamp_log(), "trunc: timestamp prefix rejects when capacity is smaller than prefix");

TEST_CASE("constexpr_log saturates at Capacity and MaxMessages", "[constexpr_log]") {
  REQUIRE(g_trunc.sv() == "0123456789\n");
  REQUIRE(g_trunc.message_count() == 1);
  REQUIRE(g_trunc.message(0) == "0123456789");
  REQUIRE(make_max_messages_log().message_count() == 2);
  REQUIRE(overflow_returns_false());
  REQUIRE(exact_fit_log());
  REQUIRE(small_timestamp_log());
}

TEST_CASE("constexpr_log rejects huge message sizes without wraparound", "[constexpr_log]") {
  constexpr_log<16, 4> log;
  // 容量チェックだけで拒否され、内容は読まれない
  std::string_view const huge{"x", std::numeric_limits<size_t>::max()};
  REQUIRE_FALSE(log.log(huge));
  REQUIRE(log.message_count() == 0);
  REQUIRE(log.sv().empty());

  constexpr_log<64, 4, true, log_level::trace, build_timestamp()> ts_log;
  REQUIRE_FALSE(ts_log.log(huge));
  REQUIRE(ts_log.message_count() == 0);
  REQUIRE(ts_log.sv().empty());
}
