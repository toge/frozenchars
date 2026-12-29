#include "catch2/catch_all.hpp"
#include "frozenchars/ops.hpp"

/** @brief prefix_lines / postfix_lines / surround_lines による行囲み処理のテスト */

using namespace frozenchars;
using namespace frozenchars::literals;

TEST_CASE("prefix_lines") {
  auto constexpr src = "line1\nline2\n"_fs;
  auto constexpr res = prefix_lines(src, "> "_fs);
  static_assert(res.sv() == "> line1\n> line2\n");
  REQUIRE(res.sv() == "> line1\n> line2\n");

  // 空行も含める
  auto constexpr src_with_empty = "line1\n\nline2"_fs;
  auto constexpr res_with_empty = prefix_lines(src_with_empty, "#"_fs);
  static_assert(res_with_empty.sv() == "#line1\n#\n#line2");
  REQUIRE(res_with_empty.sv() == "#line1\n#\n#line2");

  // パイプアダプタ版
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::prefix_lines("> "_fs);
  static_assert(res_pipe.sv() == "> line1\n> line2\n");
  REQUIRE(res_pipe.sv() == "> line1\n> line2\n");

  // 文字列リテラル版
  auto constexpr res_pipe_literal = src | fops::prefix_lines("> ");
  static_assert(res_pipe_literal.sv() == "> line1\n> line2\n");
  REQUIRE(res_pipe_literal.sv() == "> line1\n> line2\n");
}

TEST_CASE("postfix_lines") {
  auto constexpr src = "line1\nline2\n"_fs;
  auto constexpr res = postfix_lines(src, " <"_fs);
  static_assert(res.sv() == "line1 <\nline2 <\n");
  REQUIRE(res.sv() == "line1 <\nline2 <\n");

  // 空行も含める
  auto constexpr src_with_empty = "line1\n\nline2"_fs;
  auto constexpr res_with_empty = postfix_lines(src_with_empty, "#"_fs);
  static_assert(res_with_empty.sv() == "line1#\n#\nline2#");
  REQUIRE(res_with_empty.sv() == "line1#\n#\nline2#");

  // パイプアダプタ版
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::postfix_lines(" <"_fs);
  static_assert(res_pipe.sv() == "line1 <\nline2 <\n");
  REQUIRE(res_pipe.sv() == "line1 <\nline2 <\n");

  // 文字列リテラル版
  auto constexpr res_pipe_literal = src | fops::postfix_lines(" <");
  static_assert(res_pipe_literal.sv() == "line1 <\nline2 <\n");
  REQUIRE(res_pipe_literal.sv() == "line1 <\nline2 <\n");
}

TEST_CASE("surround_lines") {
  auto constexpr src = "line1\nline2\n"_fs;

  // 2引数版
  auto constexpr res1 = surround_lines(src, "[ "_fs, " ]"_fs);
  static_assert(res1.sv() == "[ line1 ]\n[ line2 ]\n");
  REQUIRE(res1.sv() == "[ line1 ]\n[ line2 ]\n");

  // 1引数版（前後に同じ文字列）
  auto constexpr res2 = surround_lines(src, "*"_fs);
  static_assert(res2.sv() == "*line1*\n*line2*\n");
  REQUIRE(res2.sv() == "*line1*\n*line2*\n");

  // 空行も含める
  auto constexpr src_with_empty = "line1\n\nline2"_fs;
  auto constexpr res_with_empty = surround_lines(src_with_empty, "\""_fs);
  static_assert(res_with_empty.sv() == "\"line1\"\n\"\"\n\"line2\"");
  REQUIRE(res_with_empty.sv() == "\"line1\"\n\"\"\n\"line2\"");

  // パイプアダプタ版
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe1 = src | fops::surround_lines("[ "_fs, " ]"_fs);
  static_assert(res_pipe1.sv() == "[ line1 ]\n[ line2 ]\n");
  REQUIRE(res_pipe1.sv() == "[ line1 ]\n[ line2 ]\n");

  auto constexpr res_pipe2 = src | fops::surround_lines("*"_fs);
  static_assert(res_pipe2.sv() == "*line1*\n*line2*\n");
  REQUIRE(res_pipe2.sv() == "*line1*\n*line2*\n");

  // 文字列リテラル版
  auto constexpr res_pipe_literal1 = src | fops::surround_lines("[ ", " ]");
  static_assert(res_pipe_literal1.sv() == "[ line1 ]\n[ line2 ]\n");
  REQUIRE(res_pipe_literal1.sv() == "[ line1 ]\n[ line2 ]\n");

  auto constexpr res_pipe_literal2 = src | fops::surround_lines("*");
  static_assert(res_pipe_literal2.sv() == "*line1*\n*line2*\n");
  REQUIRE(res_pipe_literal2.sv() == "*line1*\n*line2*\n");
}
