/**
 * @file test/smoke_no_exceptions.cpp
 * @brief 例外なし既定の検証。
 *
 * -fno-exceptions 付きでビルドされる（Catch2 は例外を要するため素の main を使用）。
 * 全モジュール（数値変換・コンテナ・正規表現・フォーマット・json）が例外なしで
 * コンパイル・評価・実行できることを確認する。
 */
#include "deprecated_warning_guard.hpp"
#include "frozenchars.hpp"
#include "frozenchars/json/compress.hpp"
#include "frozenchars/json/crush.hpp"

#include <array>
#include <cassert>
#include <string>
#include <system_error>

#if (defined(__unix__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__) && !defined(__wasi__)
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace frozenchars::literals;

// ---- concat ----
constexpr auto HELLO_WORLD = "hello"_fs + " "_fs + "world"_fs;
static_assert(HELLO_WORLD.sv() == "hello world");

// ---- FROZENCHARS_CONSTEVAL_FAIL を含むモジュールが例外なしでコンパイル・評価できる ----
static_assert(*frozenchars::parse_number<int>("42"_fs) == 42);
static_assert(!frozenchars::parse_number<int>("abc"_fs).has_value());
static_assert(frozenchars::parse_number<int>("abc"_fs).error() == std::errc::invalid_argument);
static_assert(frozenchars::hex_decode("41"_fs).sv() == "A");
constexpr frozenchars::frozen_map<int, "a"_fs, "b"_fs> MAP{std::array<int, 2>{1, 2}};
static_assert(MAP.at("b")->get() == 2);
static_assert(!MAP.at("z").has_value());
static_assert(frozenchars::frozen_regex<"(a|b)c">::keys().size() == 2);
static_assert(frozenchars::frozen_format<"{}-{}"_fs>(1, "x").sv() == "1-x");
FROZENCHARS_TEST_DEPRECATED_PUSH
static_assert(frozenchars::json::compress<R"({"a":[1,2]})"_fs>().size() > 0);
FROZENCHARS_TEST_DEPRECATED_POP
static_assert(frozenchars::json::validate_json(R"({"a":1})"));
static_assert(!frozenchars::json::validate_json("{bad}"));

int main() {
  auto v = frozenchars::parse_number<int>("123"_fs);
  assert(v && *v == 123);
  auto const bad = frozenchars::parse_number<int>("xyz"_fs);
  assert(!bad && bad.error() == std::errc::invalid_argument);
  auto const hit = MAP.at("a");
  auto const miss = MAP.at("nope");
  assert(hit && hit->get() == 1);
  assert(!miss && miss.error() == std::errc::invalid_argument);
  assert(frozenchars::json::validate_json("[1,2,3]"));
  assert(!frozenchars::json::validate_json("nope"));

#if (defined(__unix__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__) && !defined(__wasi__)
  int fds[2] = {-1, -1};
  if (pipe(fds) != 0) {
    return 1;
  }
  auto const pid = fork();
  if (pid < 0) {
    return 1;
  }
  if (pid == 0) {
    close(fds[0]);
    if (dup2(fds[1], STDERR_FILENO) < 0) {
      std::_Exit(2);
    }
    close(fds[1]);
    std::signal(SIGABRT, SIG_DFL);
    frozenchars::frozen_map<std::string, "a"_fs, "b"_fs> m{"only-one"};
    (void)m;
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
  if (waitpid(pid, &status, 0) != pid || !WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
    return 1;
  }
  if (output.find("frozenchars: precondition failed: frozen_map size mismatch") == std::string::npos) {
    return 1;
  }
#endif
  return 0;
}
