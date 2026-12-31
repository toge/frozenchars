#include "catch2/catch_all.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <expected>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

// fork()/waitpid() による中断検証は実プロセスを持つ Unix/macOS 限定。
// Emscripten は __unix__ を定義するが fork() をサポートしないため除外する。
#if (defined(__unix__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__)
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "frozenchars/glaze_frozen_map.hpp"
#include "frozenchars/literals.hpp"
#include "frozenchars/map.hpp"
#include "frozenchars/multimap.hpp"
#include "frozenchars/set.hpp"
#include "frozenchars/string_ops.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

/**
 * @brief frozen_map の基本機能・イテレータ・初期化方法・ユーティリティのテスト。
 *   glaze 連携、ルックアップ、イテレータモデル、各種初期化（宣言順・キー指定・make_frozen_map）、
 *   ソート済みキー取得、get_value_or、contains_all、operator== を網羅する。
 */

TEST_CASE("frozen_map glaze detection matches available headers", "[frozen_map][glaze]") {
#if defined(__has_include)
#if __has_include(<glaze/json.hpp>) && __has_include(<glaze/version.hpp>)
  STATIC_REQUIRE(FROZENCHARS_HAS_GLAZE == 1);
#else
  STATIC_REQUIRE(FROZENCHARS_HAS_GLAZE == 0);
#endif
#endif
}

#if FROZENCHARS_HAS_GLAZE
#include <glaze/json.hpp>

TEST_CASE("frozen_map glaze detects json header and supported version", "[frozen_map][glaze]") {
  STATIC_REQUIRE(FROZENCHARS_HAS_GLAZE == 1);
  STATIC_REQUIRE(glz::version >= glz::version_t{FROZENCHARS_GLAZE_MIN_VERSION_MAJOR, FROZENCHARS_GLAZE_MIN_VERSION_MINOR, FROZENCHARS_GLAZE_MIN_VERSION_PATCH});
}

TEST_CASE("frozen_map glaze read_json ignores unknown keys", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"timeout", 30},
    std::pair{"retry", 5}
  );

  auto const ec = glz::read_json(map, R"({"timeout":45,"retry":9,"unknown":100})");
  REQUIRE(!ec);
  REQUIRE(map.at("timeout")->get() == 45);
  REQUIRE(map.at("retry")->get() == 9);
}

TEST_CASE("frozen_map glaze read_json resolves escaped keys", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs, "b"_fs>(
    std::pair{"a", 1},
    std::pair{"b", 2}
  );

  // JSON 側のキーがエスケープされていても、NTTP のキーと突き合わせて反映される
  auto const ec = glz::read_json(map, R"({"\u0061":10,"b":20})");
  REQUIRE(!ec);
  REQUIRE(map.at("a")->get() == 10);
  REQUIRE(map.at("b")->get() == 20);

  // エスケープされていないキーも同じ経路で読める
  auto map2 = make_frozen_map<int, "a"_fs, "b"_fs>(
    std::pair{"a", 1},
    std::pair{"b", 2}
  );
  REQUIRE(!glz::read_json(map2, R"({"a":7})"));
  REQUIRE(map2.at("a")->get() == 7);
}

TEST_CASE("frozen_map glaze read_json resolves long escaped keys", "[frozen_map][glaze]") {
  constexpr auto long_key = repeat<520>("a"_fs);
  auto map = make_frozen_map<int, long_key>(std::pair{long_key.sv(), 1});

  auto raw_json = std::string{"{\""};
  raw_json.append(520, 'a');
  raw_json += "\":42}";
  REQUIRE(!glz::read_json(map, raw_json));
  REQUIRE(map.at(long_key.sv())->get() == 42);

  auto escaped_json = std::string{R"({")"};
  escaped_json.reserve(escaped_json.size() + 520 * 6 + 5);
  for (int i = 0; i < 520; ++i)
    escaped_json += "\\u0061";
  escaped_json += "\":99}";
  REQUIRE(!glz::read_json(map, escaped_json));
  REQUIRE(map.at(long_key.sv())->get() == 99);
}

TEST_CASE("frozen_map glaze read_json skips overlong escaped unknown keys", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs>(std::pair{"a", 1});
  auto const ec = glz::read_json(map, R"({"\u0061\u0062":{"nested":[1,2]},"a":42})");
  REQUIRE(!ec);
  REQUIRE(map.at("a")->get() == 42);
}

TEST_CASE("frozen_map glaze read_json max_key_length boundaries", "[frozen_map][glaze]") {
  constexpr auto long_key = repeat<520>("a"_fs);
  auto mixed = make_frozen_map<int, "short"_fs, long_key>(std::pair{"short", 1}, std::pair{long_key.sv(), 2});
  auto escaped_short = std::string{R"({"\u0073hort":10,")"};
  for (int i = 0; i < 520; ++i)
    escaped_short += "\\u0061";
  escaped_short += R"(":20})";
  REQUIRE(!glz::read_json(mixed, escaped_short));
  REQUIRE(mixed.at("short")->get() == 10);
  REQUIRE(mixed.at(long_key.sv())->get() == 20);

  auto empty_key_map = make_frozen_map<int, ""_fs>(std::pair{"", 1});
  REQUIRE(!glz::read_json(empty_key_map, R"({"\u0061":10,"":7})"));
  REQUIRE(empty_key_map.at("")->get() == 7);
}

TEST_CASE("frozen_map glaze write_json emits known keys", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"timeout", 45},
    std::pair{"retry", 9}
  );

  auto json = std::string{};
  auto const ec = glz::write_json(map, json);
  REQUIRE(!ec);

  auto decoded = std::unordered_map<std::string, int>{};
  auto const decode_ec = glz::read_json(decoded, json);
  REQUIRE(!decode_ec);
  REQUIRE(decoded == std::unordered_map<std::string, int>{{"timeout", 45}, {"retry", 9}});
}

struct validate_utf8_opts : glz::opts {
  bool validate_utf8 = true;
};

struct skip_utf8_opts : glz::opts {
  bool validate_utf8 = false;
};

TEST_CASE("frozen_map glaze read_json validates raw keys", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  auto const ec = glz::read_json(map, std::string{"{\"a\nb\":9,\"b\":2}"});
  REQUIRE(ec.ec == glz::error_code::syntax_error);

  auto utf8_map = make_frozen_map<int, "日本語"_fs>(std::pair{"日本語", 1});
  auto const ec_utf8 = glz::read_json(utf8_map, std::string{R"({"日本語":42})"});
  REQUIRE(!ec_utf8);
  REQUIRE(utf8_map.at("日本語")->get() == 42);

  auto map2 = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  auto const ec2 = glz::read<validate_utf8_opts{}>(map2, std::string{"{\"a\xff\":9,\"b\":2}"});
  REQUIRE(ec2.ec == glz::error_code::invalid_utf8);

  auto map3 = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  auto const ec3 = glz::read_json(map3, std::string{"{\"a\xff\":9,\"b\":2}"});
  REQUIRE(ec3.ec == glz::error_code::invalid_utf8);

  auto map4 = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  auto const ec4 = glz::read<skip_utf8_opts{}>(map4, std::string{"{\"a\xff\":9,\"b\":20}"});
  REQUIRE(!ec4);
  REQUIRE(map4.at("b")->get() == 20);
}

TEST_CASE("frozen_map glaze read_json rejects invalid escaped key", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  auto const ec = glz::read_json(map, R"({"\x61":10})");
  REQUIRE(ec);
}

TEST_CASE("frozen_map glaze read_json rejects invalid escapes after buffer exhaustion", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs>(std::pair{"a", 1});
  auto json = std::string{"{\""};
  json.append(513, 'a');
  json += R"(\x":10})";

  auto const ec = glz::read_json(map, json);
  REQUIRE(ec.ec == glz::error_code::syntax_error);
}

TEST_CASE("frozen_map glaze write_json supports move-only values", "[frozen_map][glaze]") {
  auto values = std::array<std::unique_ptr<int>, 2>{std::make_unique<int>(10), std::make_unique<int>(20)};
  auto map = frozen_map<std::unique_ptr<int>, "first"_fs, "second"_fs>{std::move(values)};
  auto json = std::string{};
  auto const ec = glz::write_json(map, json);
  REQUIRE(!ec);

  auto decoded = std::unordered_map<std::string, int>{};
  auto const decode_ec = glz::read_json(decoded, json);
  REQUIRE(!decode_ec);
  REQUIRE(decoded == std::unordered_map<std::string, int>{{"first", 10}, {"second", 20}});
}

TEST_CASE("frozen_map glaze write_json escapes keys", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "he\"llo"_fs>(std::pair{"he\"llo", 1});
  auto json = std::string{};
  auto const ec = glz::write_json(map, json);
  REQUIRE(!ec);
  REQUIRE(json == R"({"he\"llo":1})");
}

TEST_CASE("frozen_map glaze write_json prettifies", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  auto json = std::string{};
  auto const ec = glz::write<glz::opts{.prettify = true}>(map, json);
  REQUIRE(!ec);
  REQUIRE(json == "{\n   \"a\": 1,\n   \"b\": 2\n}");
}

TEST_CASE("frozen_map glaze write_json prettifies into exact fixed buffer", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs, "b"_fs>(std::pair{"a", 1}, std::pair{"b", 2});
  constexpr auto EXPECTED = std::string_view{"{\n   \"a\": 1,\n   \"b\": 2\n}"};

  // 値の書き出しは Glaze 側が数バイトの余裕を要求するため、その余裕だけを足したバッファで検証する
  auto exact = std::array<char, EXPECTED.size() + 64>{};
  auto const ec = glz::write<glz::opts{.prettify = true}>(map, exact);
  REQUIRE(!ec);
  REQUIRE(ec.count == EXPECTED.size());
  REQUIRE(std::string_view{exact.data(), ec.count} == EXPECTED);

  auto too_small = std::array<char, EXPECTED.size() - 1>{};
  auto const overflow = glz::write<glz::opts{.prettify = true}>(map, too_small);
  REQUIRE(overflow.ec == glz::error_code::buffer_overflow);

  using inner_map = frozen_map<int, "x"_fs>;
  auto outer = make_frozen_map<inner_map, "inner"_fs>(std::pair{"inner", make_frozen_map<int, "x"_fs>(std::pair{"x", 7})});
  constexpr auto NESTED_EXPECTED = std::string_view{"{\n   \"inner\": {\n      \"x\": 7\n   }\n}"};
  auto nested = std::array<char, NESTED_EXPECTED.size() + 64>{};
  auto const nested_ec = glz::write<glz::opts{.prettify = true}>(outer, nested);
  REQUIRE(!nested_ec);
  REQUIRE(nested_ec.count == NESTED_EXPECTED.size());
  REQUIRE(std::string_view{nested.data(), nested_ec.count} == NESTED_EXPECTED);
}

TEST_CASE("frozen_map glaze read_json honors handled options and resets child options", "[frozen_map][glaze]") {
  using inner_map = std::map<std::string, int>;
  constexpr auto OPENING_HANDLED = glz::opening_handled<glz::opts{}>();

  auto map = make_frozen_map<inner_map, "outer"_fs>(std::pair{"outer", inner_map{}});
  glz::context ctx{};
  ctx.depth = 1;
  auto const body = std::string_view{R"("outer":{"inner":1}})"};
  auto it = body.data();
  auto const end = it + body.size();
  glz::parse<glz::JSON>::op<OPENING_HANDLED>(map, ctx, it, end);
  REQUIRE(ctx.error == glz::error_code::none);
  REQUIRE(it == end);
  REQUIRE(ctx.depth == 0);
  REQUIRE(map.at("outer")->get().at("inner") == 1);

  constexpr auto BOTH_HANDLED = glz::opening_and_closing_handled<glz::opts{}>();

  auto body_only = make_frozen_map<inner_map, "outer"_fs>(std::pair{"outer", inner_map{}});
  glz::context body_ctx{};
  body_ctx.depth = 1;
  auto const handled_body = std::string_view{R"("outer":{"inner":2})"};
  auto body_it = handled_body.data();
  auto const body_end = body_it + handled_body.size();
  glz::parse<glz::JSON>::op<BOTH_HANDLED>(body_only, body_ctx, body_it, body_end);
  REQUIRE(body_ctx.error == glz::error_code::none);
  REQUIRE(body_it == body_end);
  REQUIRE(body_ctx.depth == 1);
  REQUIRE(body_only.at("outer")->get().at("inner") == 2);

  auto closing_left = make_frozen_map<inner_map, "outer"_fs>(std::pair{"outer", inner_map{}});
  glz::context closing_ctx{};
  closing_ctx.depth = 1;
  auto const handled_closing = std::string_view{R"("outer":{"inner":3}})"};
  auto closing_it = handled_closing.data();
  auto const closing_end = closing_it + handled_closing.size();
  glz::parse<glz::JSON>::op<BOTH_HANDLED>(closing_left, closing_ctx, closing_it, closing_end);
  REQUIRE(closing_ctx.error == glz::error_code::none);
  REQUIRE(closing_it == closing_end - 1);
  REQUIRE(*closing_it == '}');
  REQUIRE(closing_ctx.depth == 1);
  REQUIRE(closing_left.at("outer")->get().at("inner") == 3);
}

TEST_CASE("frozen_map glaze read_json enforces recursion depth", "[frozen_map][glaze]") {
  auto map = make_frozen_map<int, "a"_fs>(std::pair{"a", 1});
  glz::context ctx{};
  ctx.depth = glz::max_recursive_depth_limit;
  auto const ec = glz::read<glz::opts{}>(map, std::string_view{R"({"a":1})"}, ctx);
  REQUIRE(ec.ec == glz::error_code::exceeded_max_recursive_depth);
}

TEST_CASE("frozen_map glaze write_json reports fixed-buffer overflow", "[frozen_map][glaze]") {
  auto map = make_frozen_map<std::optional<int>, "a"_fs>(std::pair{"a", std::optional<int>{}});

  auto empty = std::array<char, 0>{};
  auto const opening_ec = glz::write_json(map, empty);
  REQUIRE(opening_ec.ec == glz::error_code::buffer_overflow);
  REQUIRE(opening_ec.count == 0);

  auto one_byte = std::array<char, 1>{};
  auto const closing_ec = glz::write_json(map, one_byte);
  REQUIRE(closing_ec.ec == glz::error_code::buffer_overflow);
  REQUIRE(closing_ec.count == 1);
}

TEST_CASE("frozen_map glaze write_json honors handled delimiters", "[frozen_map][glaze]") {
  auto map = make_frozen_map<std::map<std::string, int>, "outer"_fs>(std::pair{"outer", std::map<std::string, int>{{"inner", 1}}});
  auto json = std::string{};
  constexpr auto HANDLED = glz::opening_and_closing_handled<glz::opts{}>();

  auto const ec = glz::write<HANDLED>(map, json);
  REQUIRE(!ec);
  REQUIRE(json == R"("outer":{"inner":1})");
}

TEST_CASE("frozen_map glaze write_json opening-only handled keeps depth", "[frozen_map][glaze]") {
  using Map = frozen_map<int, "a"_fs>;
  auto map = make_frozen_map<int, "a"_fs>(std::pair{"a", 1});
  constexpr auto OPENING_ONLY = glz::opening_handled<glz::opts{.prettify = true}>();
  glz::context ctx{};
  ctx.depth = 1;
  std::array<char, 128> buf{};
  size_t ix = 0;
  glz::to<glz::JSON, Map>::op<OPENING_ONLY>(map, ctx, buf, ix);
  REQUIRE(ctx.error == glz::error_code::none);
  REQUIRE(ctx.depth == 1);
}

TEST_CASE("frozen_map glaze write_json closing-handled keeps depth and formatting", "[frozen_map][glaze]") {
  using Map = frozen_map<int, "a"_fs>;
  auto map = make_frozen_map<int, "a"_fs>(std::pair{"a", 1});
  constexpr auto CLOSING_ONLY = [] {
    auto opts = glz::opts{.prettify = true};
    opts.internal = static_cast<std::uint32_t>(glz::opts_internal::closing_handled);
    return opts;
  }();
  glz::context ctx{};
  ctx.depth = 1;
  std::array<char, 128> buf{};
  size_t ix = 0;
  glz::to<glz::JSON, Map>::op<CLOSING_ONLY>(map, ctx, buf, ix);
  REQUIRE(ctx.error == glz::error_code::none);
  REQUIRE(ctx.depth == 1);
  // closing_handled なので閉じ '}' 前の改行・インデントは出力されない
  REQUIRE(std::string_view(buf.data(), ix).back() != '\n');
  REQUIRE(!std::string_view(buf.data(), ix).ends_with("}"));
  REQUIRE(std::string_view(buf.data(), ix).ends_with("1"));

  constexpr auto OPENING_ONLY = glz::opening_handled<glz::opts{.prettify = true}>();
  glz::context open_ctx{};
  open_ctx.depth = 1;
  std::array<char, 128> open_buf{};
  size_t open_ix = 0;
  glz::to<glz::JSON, Map>::op<OPENING_ONLY>(map, open_ctx, open_buf, open_ix);
  REQUIRE(open_ctx.error == glz::error_code::none);
  REQUIRE(open_ctx.depth == 1);
  REQUIRE(std::string_view(open_buf.data(), open_ix).ends_with("\n }"));
}

TEST_CASE("frozen_map glaze write_json honors skip_null_members", "[frozen_map][glaze]") {
  auto map = make_frozen_map<std::optional<int>, "a"_fs, "b"_fs>(std::pair{"a", std::optional<int>{1}}, std::pair{"b", std::optional<int>{}});

  auto skipped = std::string{};
  auto const ec = glz::write<glz::opts{.skip_null_members = true}>(map, skipped);
  REQUIRE(!ec);
  REQUIRE(skipped == R"({"a":1})");

  auto kept = std::string{};
  auto const ec2 = glz::write<glz::opts{.skip_null_members = false}>(map, kept);
  REQUIRE(!ec2);
  REQUIRE(kept == R"({"a":1,"b":null})");
}

TEST_CASE("frozen_map glaze write_json prettifies skipped members without stray whitespace", "[frozen_map][glaze]") {
  auto empty = make_frozen_map<std::optional<int>, "a"_fs, "b"_fs>(std::pair{"a", std::optional<int>{}}, std::pair{"b", std::optional<int>{}});
  auto empty_json = std::string{};
  auto const empty_ec = glz::write<glz::opts{.skip_null_members = true, .prettify = true}>(empty, empty_json);
  REQUIRE(!empty_ec);
  REQUIRE(empty_json == "{}");

  auto partial = make_frozen_map<std::optional<int>, "a"_fs, "b"_fs>(std::pair{"a", std::optional<int>{}}, std::pair{"b", std::optional<int>{2}});
  auto partial_json = std::string{};
  auto const partial_ec = glz::write<glz::opts{.skip_null_members = true, .prettify = true}>(partial, partial_json);
  REQUIRE(!partial_ec);
  REQUIRE(partial_json == "{\n   \"b\": 2\n}");

  using inner_map = frozen_map<std::optional<int>, "a"_fs, "b"_fs>;
  auto inner_empty = make_frozen_map<std::optional<int>, "a"_fs, "b"_fs>(std::pair{"a", std::optional<int>{}}, std::pair{"b", std::optional<int>{}});
  auto inner_after = make_frozen_map<std::optional<int>, "a"_fs, "b"_fs>(std::pair{"a", std::optional<int>{}}, std::pair{"b", std::optional<int>{2}});
  auto outer = make_frozen_map<inner_map, "empty"_fs, "after"_fs>(std::pair{"empty", inner_empty}, std::pair{"after", inner_after});
  auto outer_json = std::string{};
  auto const outer_ec = glz::write<glz::opts{.skip_null_members = true, .prettify = true}>(outer, outer_json);
  REQUIRE(!outer_ec);
  REQUIRE(outer_json == "{\n   \"empty\": {},\n   \"after\": {\n      \"b\": 2\n   }\n}");
}
#endif

TEST_CASE("frozen_map basic shape", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> map{};

  static_assert(frozen_map<int, "timeout"_fs, "retry"_fs>::size() == 2);
  REQUIRE(map.contains("timeout"));
  REQUIRE(map.contains("retry"));
  REQUIRE_FALSE(map.contains("other"));
}

// fork() が使える実プロセス環境でのみ検証する（Emscripten は fork 非対応）。
#if (defined(__unix__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__)
TEST_CASE("frozen_map operator[] aborts on a missing key even in release builds", "[frozen_map]") {
  auto const map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"timeout", 30},
    std::pair{"retry", 5}
  );
  REQUIRE(map["retry"] == 5);

  // NDEBUG でも未検出キーは範囲外アクセスではなく中断すること
  auto const pid = fork();
  REQUIRE(pid >= 0);
  if (pid == 0) {
    // 子プロセスの診断出力で Catch2 の結果が乱れないように stderr を捨てる
    if (std::freopen("/dev/null", "w", stderr) == nullptr) {
      std::_Exit(2);
    }
    static_cast<void>(map["missing"]);
    std::_Exit(0);
  }
  int status = 0;
  REQUIRE(waitpid(pid, &status, 0) == pid);
  REQUIRE(WIFSIGNALED(status));
  REQUIRE(WTERMSIG(status) == SIGABRT);
}

TEST_CASE("frozen_map constructor aborts on size mismatch at runtime", "[frozen_map]") {
  int fds[2] = {-1, -1};
  REQUIRE(pipe(fds) == 0);
  auto const pid = fork();
  REQUIRE(pid >= 0);
  if (pid == 0) {
    close(fds[0]);
    if (dup2(fds[1], STDERR_FILENO) < 0) {
      std::_Exit(2);
    }
    close(fds[1]);
    std::signal(SIGABRT, SIG_DFL);
    try {
      frozen_map<std::string, "a"_fs, "b"_fs> m{"only-one"};
      (void)m;
    } catch (...) {
      std::_Exit(3);
    }
    std::_Exit(0);
  }
  close(fds[1]);
  auto output = std::string{};
  auto buf = std::array<char, 256>{};
  for (;;) {
    auto const n = read(fds[0], buf.data(), buf.size());
    if (n <= 0) {
      break;
    }
    output.append(buf.data(), static_cast<std::size_t>(n));
  }
  close(fds[0]);
  int status = 0;
  REQUIRE(waitpid(pid, &status, 0) == pid);
  REQUIRE(WIFSIGNALED(status));
  REQUIRE(WTERMSIG(status) == SIGABRT);
  REQUIRE(output.find("frozenchars: precondition failed: frozen_map size mismatch") != std::string::npos);
}
#endif

TEST_CASE("frozen_map converts to requested STL containers by explicit result type",
    "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    std::array<int, 3>{30, 7, 2}
  };

  auto const ordered = map.to<std::map<std::string, int>>();
  auto const hashed = map.to<std::unordered_map<std::string_view, int>>();
  auto const array =
      map.to<std::array<std::pair<std::string_view, int>, 3>>();

  REQUIRE(ordered == std::map<std::string, int>{
    {"backoff", 2},
    {"retry", 7},
    {"timeout", 30},
  });
  REQUIRE(hashed == std::unordered_map<std::string_view, int>{
    {"timeout", 30},
    {"retry", 7},
    {"backoff", 2},
  });
  REQUIRE(array == std::array<std::pair<std::string_view, int>, 3>{
    std::pair<std::string_view, int>{"timeout", 30},
    std::pair<std::string_view, int>{"retry", 7},
    std::pair<std::string_view, int>{"backoff", 2},
  });

}

TEST_CASE("frozen_map exposes container-like type aliases and size helpers", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs>;

  static_assert(std::same_as<Map::key_type, std::string_view>);
  static_assert(std::same_as<Map::mapped_type, int>);
  static_assert(std::same_as<Map::size_type, std::size_t>);
  static_assert(std::same_as<Map::difference_type, std::ptrdiff_t>);
  static_assert(Map::size() == 2);
  static_assert(Map::max_size() == 2);
  static_assert(!Map::empty());
}

TEST_CASE("frozen_map lookup and miss handling", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> map{};

  map["timeout"] = 30;
  map["retry"] = 5;

  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 5);
  REQUIRE(map.at("timeout")->get() == 30);
  REQUIRE(map.get("timeout")->get() == 30);
  REQUIRE_FALSE(map.get("missing").has_value());
  auto const miss = map.at("missing");
  REQUIRE_FALSE(miss.has_value());
  REQUIRE(miss.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_map supports find and count", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> map{};
  map["timeout"] = 30;

  auto const found = map.find("timeout");
  auto const missing = map.find("missing");

  REQUIRE(found != map.end());
  REQUIRE(missing == map.end());
  REQUIRE(map.count("timeout") == 1);
  REQUIRE(map.count("missing") == 0);
}

static_assert(std::default_initializable<
  frozen_map<int, "timeout"_fs, "retry"_fs>::iterator>);
static_assert(std::default_initializable<
  frozen_map<int, "timeout"_fs, "retry"_fs>::const_iterator>);
static_assert(std::same_as<
  decltype(std::declval<frozen_map<int, "timeout"_fs, "retry"_fs>::iterator const&>().operator->()),
  frozen_map<int, "timeout"_fs, "retry"_fs>::iterator::arrow_proxy>);
static_assert(std::same_as<
  decltype(std::declval<frozen_map<int, "timeout"_fs, "retry"_fs>::const_iterator const&>().operator->()),
  frozen_map<int, "timeout"_fs, "retry"_fs>::const_iterator::arrow_proxy>);
/** @brief コンセプトチェック用の型エイリアス。size/find/at/get/contains/count の存在を requires で検証する。 */
using IntPerfectMap = frozen_map<int, "timeout"_fs, "retry"_fs>;
static_assert(requires { { IntPerfectMap::size() } -> std::same_as<IntPerfectMap::size_type>; });
static_assert(requires(IntPerfectMap& map, IntPerfectMap const& cmap) {
  { map.find("timeout") };
  { cmap.find("timeout") };
  { map.at("timeout") } -> std::same_as<std::expected<std::reference_wrapper<int>, std::errc>>;
  { cmap.at("timeout") } -> std::same_as<std::expected<std::reference_wrapper<int const>, std::errc>>;
  { map.get("timeout") } -> std::same_as<std::optional<std::reference_wrapper<int>>>;
  { cmap.get("timeout") } -> std::same_as<std::optional<std::reference_wrapper<int const>>>;
  { cmap.contains("timeout") } -> std::same_as<bool>;
  { cmap.count("timeout") } -> std::same_as<IntPerfectMap::size_type>;
});

TEST_CASE("frozen_map 64 same-length keys compile and lookup", "[frozen_map]") {
  using Map =
      frozen_map<int, "k000"_fs, "k001"_fs, "k002"_fs, "k003"_fs, "k004"_fs, "k005"_fs, "k006"_fs, "k007"_fs, "k008"_fs, "k009"_fs, "k010"_fs, "k011"_fs, "k012"_fs, "k013"_fs, "k014"_fs, "k015"_fs,
                 "k016"_fs, "k017"_fs, "k018"_fs, "k019"_fs, "k020"_fs, "k021"_fs, "k022"_fs, "k023"_fs, "k024"_fs, "k025"_fs, "k026"_fs, "k027"_fs, "k028"_fs, "k029"_fs, "k030"_fs, "k031"_fs,
                 "k032"_fs, "k033"_fs, "k034"_fs, "k035"_fs, "k036"_fs, "k037"_fs, "k038"_fs, "k039"_fs, "k040"_fs, "k041"_fs, "k042"_fs, "k043"_fs, "k044"_fs, "k045"_fs, "k046"_fs, "k047"_fs,
                 "k048"_fs, "k049"_fs, "k050"_fs, "k051"_fs, "k052"_fs, "k053"_fs, "k054"_fs, "k055"_fs, "k056"_fs, "k057"_fs, "k058"_fs, "k059"_fs, "k060"_fs, "k061"_fs, "k062"_fs, "k063"_fs>;
  constexpr Map map = [] {
    auto values = std::array<int, 64>{};
    for (auto i = 0uz; i < values.size(); ++i)
      values[i] = static_cast<int>(i);
    return Map{values};
  }();
  auto constexpr all_found = [&] {
    for (auto i = 0uz; i < Map::size(); ++i) {
      auto const key = Map::keys_in_declaration_order()[i];
      auto const it = map.find(key);
      if (it == map.end() || it->value != static_cast<int>(i))
        return false;
    }
    return true;
  }();
  STATIC_CHECK(all_found);
  REQUIRE(all_found);
  for (auto i = 0uz; i < Map::size(); ++i) {
    auto const key = Map::keys_in_declaration_order()[i];
    REQUIRE(map.at(key).has_value());
    REQUIRE(map.at(key)->get() == static_cast<int>(i));
  }
  REQUIRE_FALSE(map.contains("k064"));
  REQUIRE_FALSE(map.contains("k00"));
  REQUIRE_FALSE(map.contains("k0000"));
  REQUIRE(map.at("k064").error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_map 64 16-byte same-length keys compile and lookup", "[frozen_map]") {
  using Map =
      frozen_map<int, "bbbbbbbbbbbb_000"_fs, "bbbbbbbbbbbb_001"_fs, "bbbbbbbbbbbb_002"_fs, "bbbbbbbbbbbb_003"_fs, "bbbbbbbbbbbb_004"_fs, "bbbbbbbbbbbb_005"_fs, "bbbbbbbbbbbb_006"_fs,
                 "bbbbbbbbbbbb_007"_fs, "bbbbbbbbbbbb_008"_fs, "bbbbbbbbbbbb_009"_fs, "bbbbbbbbbbbb_010"_fs, "bbbbbbbbbbbb_011"_fs, "bbbbbbbbbbbb_012"_fs, "bbbbbbbbbbbb_013"_fs, "bbbbbbbbbbbb_014"_fs,
                 "bbbbbbbbbbbb_015"_fs, "bbbbbbbbbbbb_016"_fs, "bbbbbbbbbbbb_017"_fs, "bbbbbbbbbbbb_018"_fs, "bbbbbbbbbbbb_019"_fs, "bbbbbbbbbbbb_020"_fs, "bbbbbbbbbbbb_021"_fs, "bbbbbbbbbbbb_022"_fs,
                 "bbbbbbbbbbbb_023"_fs, "bbbbbbbbbbbb_024"_fs, "bbbbbbbbbbbb_025"_fs, "bbbbbbbbbbbb_026"_fs, "bbbbbbbbbbbb_027"_fs, "bbbbbbbbbbbb_028"_fs, "bbbbbbbbbbbb_029"_fs, "bbbbbbbbbbbb_030"_fs,
                 "bbbbbbbbbbbb_031"_fs, "bbbbbbbbbbbb_032"_fs, "bbbbbbbbbbbb_033"_fs, "bbbbbbbbbbbb_034"_fs, "bbbbbbbbbbbb_035"_fs, "bbbbbbbbbbbb_036"_fs, "bbbbbbbbbbbb_037"_fs, "bbbbbbbbbbbb_038"_fs,
                 "bbbbbbbbbbbb_039"_fs, "bbbbbbbbbbbb_040"_fs, "bbbbbbbbbbbb_041"_fs, "bbbbbbbbbbbb_042"_fs, "bbbbbbbbbbbb_043"_fs, "bbbbbbbbbbbb_044"_fs, "bbbbbbbbbbbb_045"_fs, "bbbbbbbbbbbb_046"_fs,
                 "bbbbbbbbbbbb_047"_fs, "bbbbbbbbbbbb_048"_fs, "bbbbbbbbbbbb_049"_fs, "bbbbbbbbbbbb_050"_fs, "bbbbbbbbbbbb_051"_fs, "bbbbbbbbbbbb_052"_fs, "bbbbbbbbbbbb_053"_fs, "bbbbbbbbbbbb_054"_fs,
                 "bbbbbbbbbbbb_055"_fs, "bbbbbbbbbbbb_056"_fs, "bbbbbbbbbbbb_057"_fs, "bbbbbbbbbbbb_058"_fs, "bbbbbbbbbbbb_059"_fs, "bbbbbbbbbbbb_060"_fs, "bbbbbbbbbbbb_061"_fs, "bbbbbbbbbbbb_062"_fs,
                 "bbbbbbbbbbbb_063"_fs>;
  constexpr Map map = [] {
    auto values = std::array<int, 64>{};
    for (auto i = 0uz; i < values.size(); ++i)
      values[i] = static_cast<int>(i);
    return Map{values};
  }();
  STATIC_CHECK(map.at("bbbbbbbbbbbb_000")->get() == 0);
  STATIC_CHECK(map.at("bbbbbbbbbbbb_063")->get() == 63);
  REQUIRE(map.at("bbbbbbbbbbbb_031")->get() == 31);
  REQUIRE_FALSE(map.contains("bbbbbbbbbbbb_064"));
  REQUIRE(map.at("bbbbbbbbbbbb_064").error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_map iterators model random_access_iterator", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs>;
  static_assert(std::forward_iterator<Map::iterator>);
  static_assert(std::forward_iterator<Map::const_iterator>);
  static_assert(std::random_access_iterator<Map::iterator>);
  static_assert(std::random_access_iterator<Map::const_iterator>);
  static_assert(std::same_as<typename Map::iterator::iterator_category, std::input_iterator_tag>);
  static_assert(std::same_as<typename Map::const_iterator::iterator_category, std::input_iterator_tag>);
  static_assert(std::same_as<typename Map::iterator::iterator_concept, std::random_access_iterator_tag>);
  static_assert(std::same_as<typename Map::const_iterator::iterator_concept, std::random_access_iterator_tag>);
  auto map = Map{std::array<int, 2>{30, 5}};
  REQUIRE(map.begin()[1].first == "retry");
  REQUIRE(map.begin()[1].second == 5);
  map.begin()[1].second = 7;
  REQUIRE(map.cbegin()[1].second == 7);
  REQUIRE((map.end() - 2)[0].first == "timeout");
}

TEST_CASE("frozen_map default-constructed iterators compare equal by type", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs>;
  REQUIRE(Map::iterator{} == Map::iterator{});
  REQUIRE(Map::const_iterator{} == Map::const_iterator{});
}

TEST_CASE("frozen_map iterator converts to const_iterator and compares across types", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs>;
  static_assert(std::convertible_to<Map::iterator, Map::const_iterator>);
  static_assert(!std::convertible_to<Map::const_iterator, Map::iterator>);
  auto map = Map{std::array<int, 2>{30, 5}};

  Map::const_iterator ci = map.begin();
  REQUIRE(ci == map.begin());
  REQUIRE(map.begin() == ci);
  REQUIRE(map.cbegin() == map.begin());
  REQUIRE(map.begin() == map.cbegin());
  REQUIRE(map.end() == map.cend());
  REQUIRE(map.cend() == map.end());
  REQUIRE_FALSE(map.begin() == map.cend());
  REQUIRE(map.begin() != map.cend());
  REQUIRE(map.cend() - map.begin() == 2);
  REQUIRE(map.end() - ci == 2);
  REQUIRE(ci - map.end() == -2);
  REQUIRE(map.begin() < map.cend());
  REQUIRE(map.cend() > map.begin());
  REQUIRE((map.cbegin() <=> map.end()) < 0);
  REQUIRE((map.begin() <=> map.cend()) < 0);
  REQUIRE(ci->key == "timeout");
  REQUIRE(ci->value == 30);
}

TEST_CASE("frozen_map iterator arrow_proxy exposes first and second", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(std::pair{"retry", 5}, std::pair{"timeout", 30});
  auto it = map.find("timeout");
  REQUIRE(it != map.end());
  static_assert(std::same_as<decltype(it->first), std::string_view const&>);
  static_assert(std::same_as<decltype(it->second), int&>);
  static_assert(std::same_as<decltype(it->first), decltype(it->key)>);
  static_assert(std::same_as<decltype(it->second), decltype(it->value)>);
  REQUIRE(it->first == "timeout");
  REQUIRE(it->second == 30);
  REQUIRE(it->first == (*it).first);
  REQUIRE(it->second == (*it).second);
  it->second += 2;
  REQUIRE(map["timeout"] == 32);

  auto const cmap = make_frozen_map<int, "timeout"_fs>(std::pair{"timeout", 30});
  auto cit = cmap.find("timeout");
  static_assert(std::same_as<decltype(cit->first), std::string_view const&>);
  static_assert(std::same_as<decltype(cit->second), int const&>);
  REQUIRE(cit->first == (*cit).first);
  REQUIRE(cit->second == (*cit).second);
}

TEST_CASE("frozen_map iterator comparisons are constrained to related iterators", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs>;
  using OtherValueMap = frozen_map<double, "timeout"_fs, "retry"_fs>;
  using OtherMulti = frozen_multimap<int, "timeout"_fs, "retry"_fs>;
  using OtherSet = frozen_set<"timeout"_fs, "retry"_fs>;

  static_assert(std::same_as<Map::iterator::value_type, Map::const_iterator::value_type>);
  static_assert(std::equality_comparable_with<Map::iterator, Map::iterator>);
  static_assert(std::equality_comparable_with<Map::const_iterator, Map::const_iterator>);
  static_assert(std::sized_sentinel_for<Map::const_iterator, Map::iterator>);
  static_assert(std::sized_sentinel_for<Map::iterator, Map::const_iterator>);
  static_assert(requires(Map::iterator it, Map::const_iterator cit) {
    { it == cit } -> std::same_as<bool>;
    { cit == it } -> std::same_as<bool>;
    { it != cit } -> std::same_as<bool>;
    { it < cit } -> std::same_as<bool>;
    { it - cit } -> std::same_as<std::ptrdiff_t>;
  });
  static_assert(std::convertible_to<Map::iterator, Map::const_iterator>);
  static_assert(!std::convertible_to<Map::iterator, OtherValueMap::const_iterator>);

  static_assert(!std::equality_comparable_with<Map::iterator, OtherSet::iterator>);
  static_assert(!std::equality_comparable_with<Map::const_iterator, OtherSet::iterator>);
  static_assert(!std::sized_sentinel_for<OtherSet::iterator, Map::iterator>);
  static_assert(!std::sized_sentinel_for<Map::iterator, OtherSet::iterator>);
  static_assert(!std::equality_comparable_with<Map::iterator, OtherMulti::iterator>);
  static_assert(!std::equality_comparable_with<Map::const_iterator, OtherMulti::const_iterator>);
  static_assert(!std::sized_sentinel_for<OtherMulti::iterator, Map::iterator>);
  static_assert(!std::sized_sentinel_for<Map::iterator, OtherMulti::iterator>);
}

TEST_CASE("frozen_map reference key is const", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs>;
  static_assert(std::same_as<typename Map::reference, std::pair<std::string_view const, int&>>);
  static_assert(std::same_as<typename Map::const_reference, std::pair<std::string_view const, int const&>>);
  auto map = Map{std::array<int, 2>{30, 5}};
  using Iter = Map::iterator;
  using CIter = Map::const_iterator;
  static_assert(!std::is_assignable_v<decltype((*std::declval<Iter>()).first), std::string_view>);
  static_assert(!std::is_assignable_v<decltype((*std::declval<CIter>()).first), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Iter>().operator->()->first), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Iter>().operator->()->key), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<CIter>().operator->()->first), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<CIter>().operator->()->key), std::string_view>);
  static_assert(std::is_assignable_v<decltype((*std::declval<Iter>()).second), int>);
  static_assert(std::is_assignable_v<decltype(std::declval<Iter>().operator->()->second), int>);
  static_assert(!std::is_assignable_v<decltype((*std::declval<CIter>()).second), int>);
  static_assert(!std::is_assignable_v<decltype(std::declval<CIter>().operator->()->second), int>);
  REQUIRE((*map.begin()).first == "timeout");
}

TEST_CASE("frozen_map iterator operator-> exposes key and value", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", 5},
    std::pair{"timeout", 30}
  );

  auto it = map.find("timeout");
  REQUIRE(it != map.end());
  REQUIRE(it->key == "timeout");
  REQUIRE(it->value == 30);
}

TEST_CASE("frozen_map const_iterator operator-> exposes key and value", "[frozen_map]") {
  auto const map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", 5},
    std::pair{"timeout", 30}
  );

  auto it = map.find("timeout");
  REQUIRE(it != map.end());
  REQUIRE(it->key == "timeout");
  REQUIRE(it->value == 30);
}

TEST_CASE("frozen_map iterator operator-> preserves writable mapped access", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", 5},
    std::pair{"timeout", 30}
  );

  auto it = map.find("timeout");
  REQUIRE(it != map.end());
  it->value += 7;
  REQUIRE(map["timeout"] == 37);
}

TEST_CASE("frozen_map iterator arrow_proxy copy rebinds references", "[frozen_map]") {
  auto map = make_frozen_map<int, "hello"_fs>(std::pair{"hello", 1});
  auto first = map.begin().operator->();
  static_assert(!std::is_reference_v<decltype(first.ref_v.first)>);
  auto copy = first;
  REQUIRE(&first.ref_v.first != &copy.ref_v.first);
  REQUIRE(&copy.key == &copy.ref_v.first);
  REQUIRE(&copy.value == &copy.ref_v.second);
  REQUIRE(&copy.first == &copy.ref_v.first);
  REQUIRE(&copy.second == &copy.ref_v.second);
  REQUIRE(copy.key == "hello");
  REQUIRE(copy.value == 1);
  REQUIRE(copy.first == "hello");
  REQUIRE(copy.second == 1);

  auto moved = std::move(copy);
  REQUIRE(&moved.key == &moved.ref_v.first);
  REQUIRE(&moved.value == &moved.ref_v.second);
  REQUIRE(&moved.first == &moved.ref_v.first);
  REQUIRE(&moved.second == &moved.ref_v.second);
  REQUIRE(moved.key == "hello");
  REQUIRE(moved.value == 1);
}

namespace {

/** @brief デフォルト構築不可能な値型。frozen_map が非デフォルト構築可能型を正しく扱えるか検証する。 */
struct NoDefault {
  explicit constexpr NoDefault(int initial_value) noexcept
  : value{initial_value} {
  }

  int value;
};

/** @brief ムーブオンリーな値型。frozen_map がムーブのみ可能な型を正しく格納・変換できるか検証する。 */
struct MoveOnly {
  explicit MoveOnly(int initial_value) noexcept
  : value{initial_value} {
  }

  MoveOnly(MoveOnly&&) noexcept = default;
  auto operator=(MoveOnly&&) noexcept -> MoveOnly& = default;
  MoveOnly(MoveOnly const&) = delete;
  auto operator=(MoveOnly const&) -> MoveOnly& = delete;

  int value;
};

TEST_CASE("frozen_map moves values when converting rvalues", "[frozen_map]") {
  auto map = make_frozen_map<MoveOnly, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", MoveOnly{5}},
    std::pair{"timeout", MoveOnly{30}}
  );

  auto moved = std::move(map).to<std::unordered_map<std::string, MoveOnly>>();

  REQUIRE(moved.at("timeout").value == 30);
  REQUIRE(moved.at("retry").value == 5);
}

/** @brief std::pair に代わる pair-like 型。tuple_size/tuple_element の特殊化と get フリー関数により構造化束縛に対応する。 */
template <typename T>
struct PairLikeEntry {
  std::string_view key;
  T value;
};

/** @brief PairLikeEntry の左辺値参照版 get。構造化束縛および make_frozen_map の pair-like 入力として機能する。 */
template <std::size_t I, typename T>
constexpr decltype(auto) get(PairLikeEntry<T>& entry) noexcept {
  static_assert(I < 2);
  if constexpr (I == 0) {
    return (entry.key);
  } else {
    return (entry.value);
  }
}

/** @brief PairLikeEntry の const 左辺値参照版 get。const コンテキストでの構造化束縛に対応する。 */
template <std::size_t I, typename T>
constexpr decltype(auto) get(PairLikeEntry<T> const& entry) noexcept {
  static_assert(I < 2);
  if constexpr (I == 0) {
    return entry.key;
  } else {
    return (entry.value);
  }
}

/** @brief PairLikeEntry の右辺値参照版 get。ムーブセマンティクスに対応する。 */
template <std::size_t I, typename T>
constexpr decltype(auto) get(PairLikeEntry<T>&& entry) noexcept {
  static_assert(I < 2);
  if constexpr (I == 0) {
    return std::move(entry.key);
  } else {
    return std::move(entry.value);
  }
}

} // namespace

/** @brief PairLikeEntry を tuple-like 型として扱うための std::tuple_size / std::tuple_element の特殊化。 */
namespace std {

template <typename T>
struct tuple_size<PairLikeEntry<T>>
  : integral_constant<std::size_t, 2> {
};

template <typename T>
struct tuple_element<0, PairLikeEntry<T>> {
  using type = std::string_view;
};

template <typename T>
struct tuple_element<1, PairLikeEntry<T>> {
  using type = T;
};

} // namespace std

TEST_CASE("frozen_map supports declaration-order initialization", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    std::array<int, 3>{30, 7, 2}
  };

  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 7);
  REQUIRE(map["backoff"] == 2);
}

TEST_CASE("frozen_map supports keyed entry initialization", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    std::array{
      frozen_map_entry<int>{"retry", 7},
      frozen_map_entry<int>{"backoff", 2},
      frozen_map_entry<int>{"timeout", 30},
    }
  };

  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 7);
  REQUIRE(map["backoff"] == 2);
}

TEST_CASE("frozen_map make_frozen_map builds from pair-like entries", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", 5},
    std::pair{"timeout", 30}
  );

  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 5);
}

TEST_CASE("frozen_map keyed initialization rejects unknown keys", "[frozen_map]") {
  auto const bad = frozen_map<int, "timeout"_fs, "retry"_fs>::try_make(
    std::array{
      frozen_map_entry<int>{"timeout", 30},
      frozen_map_entry<int>{"other", 5},
    });
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_map keyed initialization rejects duplicate keys", "[frozen_map]") {
  auto const bad = frozen_map<int, "timeout"_fs, "retry"_fs>::try_make(
    std::array{
      frozen_map_entry<int>{"timeout", 30},
      frozen_map_entry<int>{"timeout", 5},
    });
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_map keyed initialization supports non-default-constructible values",
    "[frozen_map]") {
  auto map = make_frozen_map<NoDefault, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", NoDefault{5}},
    std::pair{"timeout", NoDefault{30}}
  );

  REQUIRE(map["timeout"].value == 30);
  REQUIRE(map["retry"].value == 5);
}

TEST_CASE("frozen_map keyed initialization supports move-only values", "[frozen_map]") {
  auto map = make_frozen_map<MoveOnly, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", MoveOnly{5}},
    std::pair{"timeout", MoveOnly{30}}
  );

  REQUIRE(map["timeout"].value == 30);
  REQUIRE(map["retry"].value == 5);
}

TEST_CASE("frozen_map make_frozen_map accepts pair-like entries", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    PairLikeEntry<int>{"retry", 5},
    PairLikeEntry<int>{"timeout", 30}
  );

  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 5);
}

TEST_CASE("frozen_map make_frozen_map accepts std::tuple entries", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::tuple{"retry", 5},
    std::tuple{"timeout", 30}
  );

  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 5);
}

TEST_CASE("frozen_map_entry supports structured bindings and pair-like construction", "[frozen_map]") {
  static_assert(std::same_as<decltype(get<0>(std::declval<frozen_map_entry<int>&>())), std::string_view&>);
  static_assert(std::same_as<decltype(get<0>(std::declval<frozen_map_entry<int> const&>())), std::string_view const&>);
  static_assert(std::same_as<decltype(get<0>(std::declval<frozen_map_entry<int>&&>())), std::string_view&&>);
  static_assert(std::same_as<decltype(get<0>(std::declval<frozen_map_entry<int> const&&>())), std::string_view const&&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<frozen_map_entry<int>&>())), int&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<frozen_map_entry<int> const&>())), int const&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<frozen_map_entry<int>&&>())), int&&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<frozen_map_entry<int> const&&>())), int const&&>);

  static_assert([] {
    frozen_map_entry<int> entry{"a", 1};
    auto [k, v] = entry;
    return k == "a" && v == 1;
  }());

  frozen_map_entry<int> entry{"a", 1};
  auto [k, v] = entry;
  REQUIRE(k == "a");
  REQUIRE(v == 1);

  auto& [rk, rv] = entry;
  rv = 42;
  REQUIRE(rk == "a");
  REQUIRE(entry.value == 42);

  auto const& [ck, cv] = entry;
  REQUIRE(ck == "a");
  REQUIRE(cv == 42);

  auto&& [mk, mv] = frozen_map_entry<int>{"b", 2};
  REQUIRE(mk == "b");
  REQUIRE(mv == 2);

  auto const&& [cmk, cmv] = std::move(std::as_const(entry));
  REQUIRE(cmk == "a");
  REQUIRE(cmv == 42);

  constexpr auto map = make_frozen_map<int, "a"_fs, "b"_fs>(frozen_map_entry<int>{"b", 2}, frozen_map_entry<int>{"a", 1});
  static_assert(map["a"] == 1);
  static_assert(map["b"] == 2);
  REQUIRE(map["a"] == 1);
  REQUIRE(map["b"] == 2);
}

TEST_CASE("kv supports structured bindings and pair-like construction", "[frozen_map]") {
  static_assert(std::same_as<decltype(get<0>(std::declval<kv<2, int>&>())), FrozenString<2>&>);
  static_assert(std::same_as<decltype(get<0>(std::declval<kv<2, int> const&>())), FrozenString<2> const&>);
  static_assert(std::same_as<decltype(get<0>(std::declval<kv<2, int>&&>())), FrozenString<2>&&>);
  static_assert(std::same_as<decltype(get<0>(std::declval<kv<2, int> const&&>())), FrozenString<2> const&&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<kv<2, int>&>())), int&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<kv<2, int> const&>())), int const&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<kv<2, int>&&>())), int&&>);
  static_assert(std::same_as<decltype(get<1>(std::declval<kv<2, int> const&&>())), int const&&>);

  static_assert([] {
    kv entry{"a", 1};
    auto [k, v] = entry;
    return k == "a" && v == 1;
  }());

  kv entry{"a", 1};
  auto [k, v] = entry;
  REQUIRE(k == "a");
  REQUIRE(v == 1);

  auto& [rk, rv] = entry;
  rv = 42;
  REQUIRE(rk == "a");
  REQUIRE(entry.value == 42);

  auto const& [ck, cv] = entry;
  REQUIRE(ck.sv() == "a");
  REQUIRE(cv == 42);

  auto const&& [kv_cmk, kv_cmv] = std::move(std::as_const(entry));
  REQUIRE(kv_cmk.sv() == "a");
  REQUIRE(kv_cmv == 42);

  auto&& [mk, mv] = kv{"b", 2};
  REQUIRE(mk.sv() == "b");
  REQUIRE(mv == 2);

  constexpr auto key_copy = get<0>(kv{"a", 1});
  static_assert(key_copy.sv() == "a");

  constexpr auto map = make_frozen_map<int, "a"_fs, "b"_fs>(kv{"b", 2}, kv{"a", 1});
  static_assert(map["a"] == 1);
  static_assert(map["b"] == 2);
  REQUIRE(map["a"] == 1);
  REQUIRE(map["b"] == 2);
}

namespace {
template <typename E, std::size_t I>
concept has_tuple_get = requires(E&& e) { get<I>(std::forward<E>(e)); };

template <typename E, std::size_t I>
concept has_tuple_element = requires { typename std::tuple_element<I, E>::type; };
} // namespace

TEST_CASE("frozen_map_entry and kv get preserve value categories and constrain index", "[frozen_map]") {
  static_assert(has_tuple_get<frozen_map_entry<int>&, 0>);
  static_assert(has_tuple_get<frozen_map_entry<int>&, 1>);
  static_assert(!has_tuple_get<frozen_map_entry<int>&, 2>);
  static_assert(has_tuple_get<kv<2, int>&, 0>);
  static_assert(has_tuple_get<kv<2, int>&, 1>);
  static_assert(!has_tuple_get<kv<2, int>&, 2>);

  static_assert(has_tuple_element<frozen_map_entry<int>, 0>);
  static_assert(has_tuple_element<frozen_map_entry<int>, 1>);
  static_assert(!has_tuple_element<frozen_map_entry<int>, 2>);
  static_assert(has_tuple_element<kv<2, int>, 0>);
  static_assert(has_tuple_element<kv<2, int>, 1>);
  static_assert(!has_tuple_element<kv<2, int>, 2>);

  struct move_only {
    int value;
    constexpr move_only(int v) : value(v) {}
    move_only(move_only const&) = delete;
    constexpr move_only(move_only&&) = default;
  };
  auto&& [k1, v1] = frozen_map_entry<move_only>{"a", move_only{7}};
  REQUIRE(k1 == "a");
  REQUIRE(v1.value == 7);
  constexpr auto move_map = make_frozen_map<move_only, "a"_fs>(frozen_map_entry<move_only>{"a", move_only{7}});
  static_assert(move_map["a"].value == 7);

  constexpr auto kv_move_map = make_frozen_map<move_only, "a"_fs>(kv{"a", move_only{8}});
  static_assert(kv_move_map["a"].value == 8);

  int external = 3;
  static_assert(std::same_as<decltype(get<1>(std::declval<frozen_map_entry<int&> const&&>())), int&>);
  auto&& [k2, v2] = frozen_map_entry<int&>{"b", external};
  REQUIRE(k2 == "b");
  REQUIRE(&v2 == &external);
  v2 = 9;
  REQUIRE(external == 9);
}

TEST_CASE("frozen_map make_frozen_map_kv builds from compile-time kv entries", "[frozen_map]") {
  auto map = make_frozen_map_kv<int,
    kv{"retry", 5},
    kv{"timeout", 30},
    kv{"backoff", 2}
  >();

  static_assert(std::same_as<
    decltype(map),
    frozen_map<int, "retry"_fs, "timeout"_fs, "backoff"_fs>>);
  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 5);
  REQUIRE(map["backoff"] == 2);
}

TEST_CASE("frozen_map example supports make_frozen_map", "[frozen_map]") {
  auto map = make_frozen_map<int, "timeout"_fs, "retry"_fs>(
    std::pair{"retry", 5},
    std::pair{"timeout", 30}
  );

  REQUIRE(map.find("timeout") != map.end());
  REQUIRE(map["timeout"] == 30);
  REQUIRE(map["retry"] == 5);
}

TEST_CASE("frozen_map const access returns const references", "[frozen_map]") {
  auto const map = frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs>{
    std::array<int, 3>{30, 7, 2}
  };

  static_assert(std::same_as<decltype(map.at("timeout")),
    std::expected<std::reference_wrapper<int const>, std::errc>>);
  REQUIRE(map.at("timeout")->get() == 30);
  REQUIRE(map.get("timeout")->get() == 30);
  REQUIRE(map["timeout"] == 30);
}

static_assert(!std::default_initializable<frozen_map<NoDefault, "timeout"_fs>>);

TEST_CASE("frozen_map example flow", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> map{};
  map["timeout"] = 30;
  map["retry"] = 5;

  auto const pair = std::tuple{map["timeout"], map["retry"]};
  auto const timeout = std::get<0>(pair);

  REQUIRE(timeout == 30);
}

TEST_CASE("frozen_map iterates with key and value access", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    std::array<int, 3>{30, 7, 2}
  };

  std::array<std::string_view, 3> keys{};
  std::array<int, 3> values{};
  auto index = 0uz;

  for (auto&& [key, value] : map) {
    keys[index] = key;
    values[index] = value;
    ++index;
  }

  REQUIRE(index == 3);
  REQUIRE(std::ranges::find(values, 30) != values.end());
  REQUIRE(keys == std::array<std::string_view, 3>{"timeout", "retry", "backoff"});
}

TEST_CASE("frozen_map iterates with key and value access (string)", "[frozen_map]") {
  frozen_map<std::string_view, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    std::array<std::string_view, 3>{"100", "200", "300"}
  };

  std::array<std::string_view, 3> keys{};
  std::array<std::string_view, 3> values{};
  auto index = 0uz;

  for (auto&& [key, value] : map) {
    keys[index] = key;
    values[index] = value;
    ++index;
  }

  REQUIRE(index == 3);
  REQUIRE(std::ranges::find(values, std::string_view{"300"}) != values.end());
  REQUIRE(keys == std::array<std::string_view, 3>{"timeout", "retry", "backoff"});
}

TEST_CASE("frozen_map supports std::string declaration-order initialization", "[frozen_map]") {
  frozen_map<std::string, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    std::array<std::string, 3>{"100", "200", "300"}
  };

  REQUIRE(map["timeout"] == "100");
  REQUIRE(map["retry"] == "200");
  REQUIRE(map["backoff"] == "300");
}

TEST_CASE("frozen_map supports std::string initializer_list initialization", "[frozen_map]") {
  frozen_map<std::string, "timeout"_fs, "retry"_fs, "backoff"_fs> map{
    "100", "200", "300"
  };

  REQUIRE(map["timeout"] == "100");
  REQUIRE(map["retry"] == "200");
  REQUIRE(map["backoff"] == "300");
}

TEST_CASE("frozen_map initializer_list initialization rejects wrong size", "[frozen_map]") {
  auto const bad = frozen_map<std::string, "timeout"_fs, "retry"_fs, "backoff"_fs>::try_make(
    {"100", "200"});
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_map structured bindings mutate mapped value", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> map{};

  for (auto&& [key, value] : map) {
    if (key == "timeout") {
      value = 42;
    }
  }

  REQUIRE(map["timeout"] == 42);
}

TEST_CASE("frozen_map const iteration uses cbegin and cend", "[frozen_map]") {
  auto const map = frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs>{
    std::array<int, 3>{30, 7, 2}
  };

  auto it = map.cbegin();
  REQUIRE(it != map.cend());

  auto const [key, value] = *it;
  REQUIRE_FALSE(key.empty());
  REQUIRE((value == 30 || value == 7 || value == 2));
}

TEST_CASE("frozen_map example supports find and iterator loops", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> map{};
  map["timeout"] = 30;
  map["retry"] = 5;

  auto const found = map.find("timeout");
  REQUIRE(found != map.end());

  auto total = 0;
  for (auto it = map.begin(); it != map.end(); it++) {
    auto const [key, value] = *it;
    std::ignore = key;
    total += value;
  }

  REQUIRE(total == 35);
}

TEST_CASE("frozen_map supports more than 10 keys (linear search fallback)", "[frozen_map]") {
  frozen_map<int,
    "k1"_fs, "k2"_fs, "k3"_fs, "k4"_fs, "k5"_fs,
    "k6"_fs, "k7"_fs, "k8"_fs, "k9"_fs, "k10"_fs,
    "k11"_fs, "k12"_fs> map{
    std::array<int, 12>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}
  };

  REQUIRE(map.size() == 12);
  REQUIRE(map["k1"] == 1);
  REQUIRE(map["k10"] == 10);
  REQUIRE(map["k11"] == 11);
  REQUIRE(map["k12"] == 12);
  REQUIRE_FALSE(map.contains("k13"));
}

TEST_CASE("frozen_map sorted keys", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs>;
  auto keys = Map::keys();
  std::array<std::string_view, 3> expected{"backoff", "retry", "timeout"};
  REQUIRE(std::ranges::equal(keys, expected));
}

TEST_CASE("frozen_map get_value_or returns value or default", "[frozen_map]") {
  frozen_map<std::string_view, "dev"_fs, "stg"_fs> map{
    std::array<std::string_view, 2>{"https://dev.example.com", "https://stg.example.com"}
  };

  // 既存キーはそのまま返す
  REQUIRE(map.get_value_or("dev", "fallback") == "https://dev.example.com");

  // 未知キーは default を返す (optional<reference_wrapper>::value_or が使えない問題を 1 行で解決)
  REQUIRE(map.get_value_or("prd", "https://example.com") == "https://example.com");

  // 整数型でも動く
  frozen_map<int, "timeout"_fs, "retry"_fs> cfg{
    std::array<int, 2>{30, 5}
  };
  REQUIRE(cfg.get_value_or("timeout", 0) == 30);
  REQUIRE(cfg.get_value_or("unknown", 999) == 999);
}

TEST_CASE("frozen_map keys_in_declaration_order preserves declaration order", "[frozen_map]") {
  using Map = frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs>;
  auto const decl_keys = Map::keys_in_declaration_order();
  std::array<std::string_view, 3> const expected_decl{"timeout", "retry", "backoff"};
  REQUIRE(std::ranges::equal(decl_keys, expected_decl));

  // 既存の keys() はソート順を維持 (後方互換)
  auto const sorted_keys = Map::keys();
  std::array<std::string_view, 3> const expected_sorted{"backoff", "retry", "timeout"};
  REQUIRE(std::ranges::equal(sorted_keys, expected_sorted));
}

TEST_CASE("frozen_map contains_all checks a set of keys at once", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs, "backoff"_fs> m{
    std::array<int, 3>{30, 5, 100}
  };

  // 全部存在 → true
  static_assert(m.contains_all<"timeout"_fs, "retry"_fs>());  // consteval-able
  REQUIRE(m.contains_all<"timeout"_fs, "retry"_fs>());
  REQUIRE(m.contains_all<"timeout"_fs, "backoff"_fs>());

  // 1つでも欠けると false
  REQUIRE_FALSE(m.contains_all<"timeout"_fs, "missing"_fs>());
  REQUIRE_FALSE(m.contains_all<"missing"_fs, "timeout"_fs>());

  // 空パックは true
  static_assert(m.contains_all<>());  // vacuous true
  REQUIRE(m.contains_all<>());
}

TEST_CASE("frozen_map operator== compares values across all keys", "[frozen_map]") {
  frozen_map<int, "timeout"_fs, "retry"_fs> a{std::array<int, 2>{30, 5}};
  frozen_map<int, "timeout"_fs, "retry"_fs> b{std::array<int, 2>{30, 5}};
  frozen_map<int, "timeout"_fs, "retry"_fs> c{std::array<int, 2>{60, 5}};
  frozen_map<std::string_view, "host"_fs, "path"_fs> s1{
    std::array<std::string_view, 2>{"https://example.com", "/api"}
  };
  frozen_map<std::string_view, "host"_fs, "path"_fs> s2{
    std::array<std::string_view, 2>{"https://example.com", "/api"}
  };
  frozen_map<std::string_view, "host"_fs, "path"_fs> s3{
    std::array<std::string_view, 2>{"https://example.com", "/v2"}
  };

  // 同じ値 → true
  REQUIRE(a == b);
  REQUIRE_FALSE(a != b);
  REQUIRE(s1 == s2);
  REQUIRE_FALSE(s1 != s2);

  // 値が違う → false
  REQUIRE_FALSE(a == c);
  REQUIRE(a != c);
  REQUIRE_FALSE(s1 == s3);
  REQUIRE(s1 != s3);
}

namespace {
constexpr std::array<std::uint32_t, 3> k_hash_seeds{0U, 0x12345678U, 0xFFFFFFFFU};

consteval auto make_hash_key() noexcept -> std::array<char, 64> {
  std::array<char, 64> buf{};
  for (std::size_t i = 0; i < buf.size(); ++i) {
    buf[i] = static_cast<char>((i * 37 + 0x80) & 0xFF); // 0x80..0xFF の非 ASCII バイトを含む
  }
  return buf;
}

constexpr auto crc32c_seed0(std::string_view s) noexcept -> std::uint32_t {
  std::uint32_t crc = 0;
  for (auto const c : s)
    crc = detail::crc32c::update_byte(crc, static_cast<std::uint8_t>(c));
  return crc;
}
} // namespace

TEST_CASE("frozen_map runtime hash_impl matches constexpr hash_impl for every chunk boundary", "[frozen_map]") {
  // 期待値は constexpr 評価（ソフトウェア CRC32C）で事前算出する
  constexpr auto expected = [] {
    std::array<std::array<std::array<std::uint64_t, 41>, 8>, k_hash_seeds.size()> table{};
    constexpr auto buf = make_hash_key();
    for (std::size_t s = 0; s < k_hash_seeds.size(); ++s) {
      for (std::size_t off = 0; off < 8; ++off) {
        for (std::size_t len = 0; len <= 40; ++len) {
          table[s][off][len] = detail::hash_impl(std::string_view(buf.data() + off, len), k_hash_seeds[s]);
        }
      }
    }
    return table;
  }();

  auto buf = make_hash_key();               // 実行時バッファ（非アライン開始オフセット 0..7 を検証）
  volatile std::uint32_t volatile_seed = 0; // 実行時パスへの定数畳み込みを防ぐ
  for (std::size_t s = 0; s < k_hash_seeds.size(); ++s) {
    volatile_seed = k_hash_seeds[s];
    auto const seed = static_cast<std::uint32_t>(volatile_seed);
    for (std::size_t off = 0; off < 8; ++off) {
      for (std::size_t len = 0; len <= 40; ++len) {
        REQUIRE(detail::hash_impl(std::string_view(buf.data() + off, len), seed) == expected[s][off][len]);
        // SSO / 終端 NUL が無い exact-size ヒープ確保で、末尾 redzone による過剰読み取りを検出する
        std::vector<char> const exact(buf.data(), buf.data() + off + len);
        auto const exact_view = len == 0 ? std::string_view{} : std::string_view(exact.data() + off, len);
        REQUIRE(detail::hash_impl(exact_view, seed) == expected[s][off][len]);
      }
    }
  }
  volatile_seed = k_hash_seeds[1];
  REQUIRE(detail::hash_impl(std::string_view{}, static_cast<std::uint32_t>(volatile_seed)) == expected[1][0][0]);
}

TEST_CASE("frozen_map same-length CRC32C collision keys are separated by seed", "[frozen_map]") {
  // CRC32C(seed=0) が一致する同長キー。CRC32C の GF(2) 線形性により旧実装では全シードで衝突していた
  constexpr std::string_view k1 = "EDCr6Mud";
  constexpr std::string_view k2 = "m5oAAUp9";
  static_assert(k1.size() == k2.size());
  static_assert(crc32c_seed0(k1) == crc32c_seed0(k2));

  // シードを変えてもキー同士が同じハッシュになる旧実装の性質が解消されていること
  for (auto const seed : {0u, 1u, 0x12345678u, 0xFFFFFFFFu}) {
    REQUIRE(detail::hash_impl(k1, seed) != detail::hash_impl(k2, seed));
  }

  using Map = frozen_map<int, "EDCr6Mud"_fs, "m5oAAUp9"_fs>;
  constexpr auto map = Map{std::array<int, 2>{11, 22}};
  static_assert(map.at("EDCr6Mud")->get() == 11);
  static_assert(map.at("m5oAAUp9")->get() == 22);
  static_assert(!map.contains("m5oAAUp0"));
  REQUIRE(map.at("EDCr6Mud")->get() == 11);
  REQUIRE(map.at("m5oAAUp9")->get() == 22);
  REQUIRE_FALSE(map.contains("m5oAAUp0"));
  auto const found = map.find("m5oAAUp9");
  REQUIRE(found != map.end());
  auto const [key, value] = *found;
  REQUIRE(key == "m5oAAUp9");
  REQUIRE(value == 22);
}

TEST_CASE("frozen_map multi-word CRC32C collision keys are separated by seed", "[frozen_map]") {
  // CRC32C(seed=0) が一致する 16 バイト（2 ワード）の同長キー。
  // 旧補助ハッシュは 2 ワード目が 1 ワード目の差分を打ち消し、全シードで衝突していた
  constexpr std::string_view k1 = "\xaa\xe8\xdd\x7b\x42\x41\x41\x41\x41\x41\x94\x96\x65\x19\x01\x40";
  constexpr std::string_view k2 = "\x54\x93\x88\x26\x43\x41\x41\x41\x41\x41\x40\x41\x10\xc4\xff\x3f";
  constexpr std::string_view k1_miss = "\xaa\xe8\xdd\x7b\x42\x41\x41\x41\x41\x41\x94\x96\x65\x19\x01\x41";
  static_assert(k1.size() == 16 && k2.size() == 16);
  static_assert(crc32c_seed0(k1) == crc32c_seed0(k2));

  for (auto const seed : {0u, 1u, 0x12345678u, 0xFFFFFFFFu}) {
    REQUIRE(detail::hash_impl(k1, seed) != detail::hash_impl(k2, seed));
  }

  using Map = frozen_map<int, "\xaa\xe8\xdd\x7b\x42\x41\x41\x41\x41\x41\x94\x96\x65\x19\x01\x40"_fs, "\x54\x93\x88\x26\x43\x41\x41\x41\x41\x41\x40\x41\x10\xc4\xff\x3f"_fs>;
  constexpr auto map = Map{std::array<int, 2>{11, 22}};
  static_assert(map.at(k1)->get() == 11);
  static_assert(map.at(k2)->get() == 22);
  static_assert(!map.contains(k1_miss));
  REQUIRE(map.at(k1)->get() == 11);
  REQUIRE(map.at(k2)->get() == 22);
  REQUIRE_FALSE(map.contains(k1_miss));
  auto const found = map.find(k2);
  REQUIRE(found != map.end());
  auto const [key, value] = *found;
  REQUIRE(key == k2);
  REQUIRE(value == 22);
}
