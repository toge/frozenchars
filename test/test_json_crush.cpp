#include "catch2/catch_all.hpp"
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/mman.h>
#include <unistd.h>
#endif

#include "deprecated_warning_guard.hpp"
#include "frozenchars/json/crush.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

FROZENCHARS_TEST_DEPRECATED_PUSH

/** @brief JSON 圧縮 (crush) 関数のテスト。
    @details トークン置換による JSON 構造の圧縮を検証する。*/

TEST_CASE("crush simple object", "[json][crush]") {
  constexpr auto crushed = frozenchars::json::crush<R"({"a":"value"})"_fs>();
  auto const sv = crushed.sv();
  CHECK_FALSE(sv.empty());
  CHECK(sv.back() == '_');
}

TEST_CASE("crush repeated values compresses", "[json][crush]") {
  constexpr auto input = R"({"a":"value","b":"value","c":"value"})"_fs;
  constexpr auto crushed = frozenchars::json::crush<input>();
  auto const sv = crushed.sv();
  CHECK(sv.back() == '_');
  CHECK_FALSE(sv.empty());
  // "value" が3回出現するため、置換文字（デリミタ U+0001）が付与される
  CHECK(sv.contains('\x01'));
  // 圧縮前より短くなること（入力は33バイト）
  CHECK(sv.size() < input.length);
}

TEST_CASE("crush empty object", "[json][crush]") {
  constexpr auto crushed = frozenchars::json::crush<R"({})"_fs>();
  CHECK(crushed.sv().back() == '_');
}

TEST_CASE("crush array", "[json][crush]") {
  constexpr auto crushed = frozenchars::json::crush<R"([1,2,3,1,2,3])"_fs>();
  CHECK(crushed.sv().back() == '_');
}

TEST_CASE("crush preserves output format", "[json][crush]") {
  constexpr auto crushed = frozenchars::json::crush<R"({"a":"test"})"_fs>();
  auto const sv = crushed.sv();
  CHECK(sv.back() == '_');
  // input was swapped: "a" -> 'a', etc. Output is valid crushed format
  CHECK(sv.find('_') != std::string_view::npos);
}

TEST_CASE("crush handles surrogate pairs", "[json][crush]") {
  // U+1F600 はサロゲートペア。候補分割でペアを壊してはいけない
  constexpr auto crushed = frozenchars::json::crush<R"({"a":"😀","b":"😀"})"_fs>();
  auto const sv = crushed.sv();
  CHECK(sv.back() == '_');
  CHECK_FALSE(sv.empty());
}

TEST_CASE("uncrush roundtrip", "[json][crush]") {
  STATIC_CHECK(frozenchars::json::uncrush<
               frozenchars::json::crush<R"({"a":"x"})"_fs>()>().sv() == R"({"a":"x"})");

  STATIC_CHECK(frozenchars::json::uncrush<
               frozenchars::json::crush<R"({"a":"value","b":"value","c":"value","d":"value"})"_fs>()>().sv()
               == R"({"a":"value","b":"value","c":"value","d":"value"})");

  // "ab" の繰り返し（辞書領域が破壊されないことの回帰ケース）
  STATIC_CHECK(frozenchars::json::uncrush<
               frozenchars::json::crush<R"({"k":"abababab"})"_fs>()>().sv() == R"({"k":"abababab"})");

  STATIC_CHECK(frozenchars::json::uncrush<
               frozenchars::json::crush<R"({})"_fs>()>().sv() == R"({})");

  STATIC_CHECK(frozenchars::json::uncrush<
               frozenchars::json::crush<R"([1,2,3,1,2,3])"_fs>()>().sv() == R"([1,2,3,1,2,3])");

  // サロゲートペア
  STATIC_CHECK(frozenchars::json::uncrush<
               frozenchars::json::crush<R"({"a":"😀","b":"😀"})"_fs>()>().sv() == R"({"a":"😀","b":"😀"})");

  // 複数の置換候補を使うケース
  STATIC_CHECK(frozenchars::json::uncrush<frozenchars::json::crush<R"({"alpha":"abcabcabc","beta":"abcabc","gamma":"xyzxyzxyz","delta":"abcabcabc"})"_fs>()>().sv() ==
               R"({"alpha":"abcabcabc","beta":"abcabc","gamma":"xyzxyzxyz","delta":"abcabcabc"})");
}

TEST_CASE("js_crush_utf16 keeps dictionary entries immutable", "[json][crush]") {
  auto const result = frozenchars::json::detail::js_crush_utf16<char16_t>(u"abcdefgh_abcdefgh_abcdefgh_efgh_efgh");
  REQUIRE(result.split == u"'!");
  REQUIRE(result.crushed == u"!!!'_'!abcdefgh_'efgh");

  auto const single = frozenchars::json::detail::js_crush_utf16<char16_t>(u"abcdefgh_abcdefgh_abcdefgh_efgh");
  REQUIRE(single.split == u"!");
  REQUIRE(single.crushed == u"!!!efgh!abcdefgh_");
}

TEST_CASE("crush handles swap expansion input", "[json][crush]") {
  constexpr auto input = R"(!~!~!~!~!~!~!~!~!~!~)"_fs;
  constexpr auto crushed = frozenchars::json::crush<input>();
  STATIC_CHECK(frozenchars::json::uncrush<crushed>().sv() == input.sv());
}

TEST_CASE("json detail dedup_candidates preserves first occurrence", "[json][crush]") {
  using frozenchars::json::detail::dedup_candidates;
  using frozenchars::json::detail::OrderedCandidate;
  REQUIRE(dedup_candidates<char16_t>({}).empty());
  auto const one = dedup_candidates<char16_t>({{u"x", 7}});
  REQUIRE(one.size() == 1);
  REQUIRE(one[0].value == u"x");
  REQUIRE(one[0].count == 7);

  std::vector<OrderedCandidate<char16_t>> input{{u"b", 1}, {u"a", 2}, {u"b", 3}, {u"c", 4}, {u"a", 5}};
  auto const result = dedup_candidates<char16_t>(input);
  REQUIRE(result.size() == 3);
  REQUIRE(result[0].value == u"b");
  REQUIRE(result[0].count == 1);
  REQUIRE(result[1].value == u"a");
  REQUIRE(result[1].count == 2);
  REQUIRE(result[2].value == u"c");
  REQUIRE(result[2].count == 4);
}

TEST_CASE("crush handles characters around replacement table boundary", "[json][crush]") {
  constexpr auto input = R"({"a":"þþþþþþ","b":"ÿÿÿÿÿÿ","c":"ĀĀĀĀĀĀ"})"_fs;
  constexpr auto crushed = frozenchars::json::crush<input>();
  STATIC_CHECK(frozenchars::json::uncrush<crushed>().sv() == input.sv());
  CHECK(crushed.sv().back() == '_');
}

TEST_CASE("json detail utf conversion reports errors via expected", "[json][crush]") {
  auto const bad = frozenchars::json::detail::utf8_to_utf16("\xff\xff");
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
  auto const ok = frozenchars::json::detail::utf8_to_utf16("abc");
  REQUIRE(ok.has_value());
  REQUIRE(*ok == u"abc");
}

TEST_CASE("json detail UTF conversions reject non-RFC-3629 data", "[json][crush]") {
  for (auto const bytes : {std::string_view{"\xC0\x80", 2}, std::string_view{"\xE0\x80\x80", 3}, std::string_view{"\xED\xA0\x80", 3}, std::string_view{"\xF0\x80\x80\x80", 4},
                           std::string_view{"\xF4\x90\x80\x80", 4}, std::string_view{"\xC2", 1}, std::string_view{"\x80", 1}}) {
    auto index = std::size_t{0};
    CHECK_FALSE(frozenchars::json::detail::decode_utf8(bytes, index).has_value());
    CHECK(index == 0);
    CHECK_FALSE(frozenchars::json::detail::utf8_to_utf16(bytes).has_value());
  }
  CHECK_FALSE(frozenchars::json::detail::utf16_to_utf8(u"\xD800").has_value());
  CHECK_FALSE(frozenchars::json::detail::utf16_to_utf8(u"\xDC00").has_value());
}

TEST_CASE("decode_utf8 rejects truncated sequences without reading past the end", "[json][crush]") {
  auto const decode_at_end_of_buffer = [](char lead) {
    auto index = std::size_t{0};
    return frozenchars::json::detail::decode_utf8(std::string_view{&lead, 1}, index);
  };
  // 途中で切れたシーケンスは不正。入力の直後にあるメモリを読み飛ばさないこと
  // （ページ境界に文字列を置いて検証する）。
  REQUIRE_FALSE(decode_at_end_of_buffer('\xE3').has_value());
  REQUIRE_FALSE(decode_at_end_of_buffer('\xC3').has_value());
  REQUIRE_FALSE(decode_at_end_of_buffer('\xF0').has_value());

#if defined(__unix__) || defined(__APPLE__)
  // 読み取り可能な最後のバイトにリードバイトを置いたページ境界で検証する
  auto const page = static_cast<std::size_t>(::sysconf(_SC_PAGESIZE));
  auto* const base = static_cast<char*>(::mmap(nullptr, page * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
  REQUIRE(base != MAP_FAILED);
  REQUIRE(::mprotect(base + page, page, PROT_NONE) == 0);
  auto* const lead = base + page - 1;
  for (auto const byte : {'\xE3', '\xF0'}) {
    *lead = byte;
    auto index = std::size_t{0};
    auto const decoded = frozenchars::json::detail::decode_utf8(std::string_view{lead, 1}, index);
    CHECK_FALSE(decoded.has_value());
    CHECK(index == 0);
  }
  ::munmap(base, page * 2);
#endif
}

TEST_CASE("crush handles inputs beyond the default constexpr step budget", "[json][crush]") {
  // 180 バイト程度の JSON は GCC の既定の constexpr 上限（ops 33554432）を超える。
  // CMakeLists.txt の -fconstexpr-ops-limit / -fconstexpr-loop-limit が外れると
  // このテストはコンパイルに失敗する（ビルド設定の回帰ガード）。
  constexpr auto input = R"({"k0":"value-0","k1":"value-1","k2":"value-2","k3":"value-3","k4":"value-4","k5":"value-5","k6":"value-6","k7":"value-0","k8":"value-1","k9":"value-2","k10":"value-3","k11":"value-4"})"_fs;
  constexpr auto crushed = frozenchars::json::crush<input>();
  static_assert(crushed.length < input.length);
  CHECK(crushed.sv().back() == '_');
}

FROZENCHARS_TEST_DEPRECATED_POP
