#include "catch2/catch_all.hpp"
#include "frozenchars/ops.hpp"

/** @brief 複数行文字列の整形・トリミング・コメント除去・結合処理のテスト */

using namespace frozenchars;
using namespace frozenchars::literals;

TEST_CASE("remove_leading_spaces") {
  auto constexpr src = "  line1\n    line2\n  line3"_fs;
  auto constexpr res = remove_leading_spaces(src, 2);
  static_assert(res.sv() == "line1\n  line2\nline3");
  REQUIRE(res.sv() == "line1\n  line2\nline3");

  // Test n=0 (should remove all spaces)
  auto constexpr res_all = remove_leading_spaces(src, 0);
  static_assert(res_all.sv() == "line1\nline2\nline3");
  REQUIRE(res_all.sv() == "line1\nline2\nline3");

  // Pipe adaptor
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::remove_leading_spaces(2);
  static_assert(res_pipe.sv() == "line1\n  line2\nline3");
  REQUIRE(res_pipe.sv() == "line1\n  line2\nline3");

  auto constexpr res_pipe_all = src | fops::remove_leading_spaces;
  static_assert(res_pipe_all.sv() == "line1\nline2\nline3");
  REQUIRE(res_pipe_all.sv() == "line1\nline2\nline3");
}

TEST_CASE("remove_comment_lines") {
  auto constexpr src = "line1\n##comment\nline2\n;comment2\nline3"_fs;

  // 文字列での指定 (##)
  auto constexpr res1 = remove_comment_lines(src, "##");
  static_assert(res1.sv() == "line1\nline2\n;comment2\nline3");
  REQUIRE(res1.sv() == "line1\nline2\n;comment2\nline3");

  // 文字での指定 (;)
  auto constexpr res2 = remove_comment_lines(src, ";");
  static_assert(res2.sv() == "line1\n##comment\nline2\nline3");
  REQUIRE(res2.sv() == "line1\n##comment\nline2\nline3");

  // Pipe adaptor
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::remove_comment_lines("##");
  static_assert(res_pipe.sv() == "line1\nline2\n;comment2\nline3");
  REQUIRE(res_pipe.sv() == "line1\nline2\n;comment2\nline3");
}

TEST_CASE("remove_comments") {
  auto constexpr src = "code1 # comment\ncode2    ## long comment\ncode3;comment\ncode4"_fs;

  // # 以降を削除（直前の空白は残す）
  auto constexpr res1 = remove_comments(src, "#");
  static_assert(res1.sv() == "code1 \ncode2    \ncode3;comment\ncode4");
  REQUIRE(res1.sv() == "code1 \ncode2    \ncode3;comment\ncode4");

  // ## 以降を削除（直前の空白は残す）
  auto constexpr res2 = remove_comments(src, "##");
  static_assert(res2.sv() == "code1 # comment\ncode2    \ncode3;comment\ncode4");
  REQUIRE(res2.sv() == "code1 # comment\ncode2    \ncode3;comment\ncode4");

  // ; 以降を削除 (直前に空白なし)
  auto constexpr res3 = remove_comments(src, ";");
  static_assert(res3.sv() == "code1 # comment\ncode2    ## long comment\ncode3\ncode4");
  REQUIRE(res3.sv() == "code1 # comment\ncode2    ## long comment\ncode3\ncode4");

  // Pipe adaptor
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::remove_comments("##");
  static_assert(res_pipe.sv() == "code1 # comment\ncode2    \ncode3;comment\ncode4");
  REQUIRE(res_pipe.sv() == "code1 # comment\ncode2    \ncode3;comment\ncode4");

  auto constexpr res_clean = src | fops::remove_comments("#") | fops::remove_trailing_spaces;
  static_assert(res_clean.sv() == "code1\ncode2\ncode3;comment\ncode4");
  REQUIRE(res_clean.sv() == "code1\ncode2\ncode3;comment\ncode4");
}

TEST_CASE("remove_trailing_spaces") {
  auto constexpr src = "line1  \nline2\t \nline3 "_fs;
  // remove_trailing_spaces は末尾の半角スペースのみを削除し、タブは保持する
  auto constexpr res = remove_trailing_spaces(src);
  static_assert(res.sv() == "line1\nline2\t\nline3");
  REQUIRE(res.sv() == "line1\nline2\t\nline3");

  auto constexpr res_one = remove_trailing_spaces(src, 1);
  static_assert(res_one.sv() == "line1 \nline2\t\nline3");
  REQUIRE(res_one.sv() == "line1 \nline2\t\nline3");

  auto constexpr src_no_newline = "line1  "_fs;
  auto constexpr res_no_newline = remove_trailing_spaces(src_no_newline);
  static_assert(res_no_newline.sv() == "line1");
  REQUIRE(res_no_newline.sv() == "line1");

  auto constexpr src_last_blank = "line1\n  "_fs;
  auto constexpr res_last_blank = remove_trailing_spaces(src_last_blank);
  static_assert(res_last_blank.sv() == "line1\n");
  REQUIRE(res_last_blank.sv() == "line1\n");

  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::remove_trailing_spaces;
  static_assert(res_pipe.sv() == "line1\nline2\t\nline3");
  REQUIRE(res_pipe.sv() == "line1\nline2\t\nline3");

  auto constexpr res_pipe_one = src | fops::remove_trailing_spaces(1);
  static_assert(res_pipe_one.sv() == "line1 \nline2\t\nline3");
  REQUIRE(res_pipe_one.sv() == "line1 \nline2\t\nline3");
}

TEST_CASE("remove_range_comments") {
  auto constexpr src = "a /* block\ncomment */ b /* c */ d"_fs;

  auto constexpr res = remove_range_comments(src, "/*", "*/");
  static_assert(res.sv() == "a  b  d");
  REQUIRE(res.sv() == "a  b  d");

  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::remove_range_comments("/*", "*/");
  static_assert(res_pipe.sv() == "a  b  d");
  REQUIRE(res_pipe.sv() == "a  b  d");
}

TEST_CASE("remove_range_comments with empty sequences") {
  auto constexpr src = "a /* block\ncomment */ b /* c */ d"_fs;

  // 開始・終了シーケンスが空の場合は何も削除しない
  auto constexpr both_empty = remove_range_comments(src, "", "");
  static_assert(both_empty.sv() == src.sv());
  REQUIRE(both_empty.sv() == src.sv());

  auto constexpr start_empty = remove_range_comments(src, "", "*/");
  static_assert(start_empty.sv() == src.sv());
  REQUIRE(start_empty.sv() == src.sv());

  auto constexpr end_empty = remove_range_comments(src, "/*", "");
  static_assert(end_empty.sv() == src.sv());
  REQUIRE(end_empty.sv() == src.sv());

  auto constexpr empty_input = remove_range_comments(""_fs, "", "");
  static_assert(empty_input.sv() == "");
  REQUIRE(empty_input.sv() == "");
}

TEST_CASE("join_lines") {
  auto constexpr src = "line1\nline2 \n line3\nline4"_fs;

  // デフォルト (sep="")
  auto constexpr res = join_lines(src);
  static_assert(res.sv() == "line1line2  line3line4");
  REQUIRE(res.sv() == "line1line2  line3line4");

  // セパレータ指定 (" ")
  auto constexpr res_space = join_lines(src, " ");
  static_assert(res_space.sv() == "line1 line2   line3 line4");
  REQUIRE(res_space.sv() == "line1 line2   line3 line4");

  // セパレータ指定 (",")
  auto constexpr res_comma = join_lines(src, ",");
  static_assert(res_comma.sv() == "line1,line2 , line3,line4");
  REQUIRE(res_comma.sv() == "line1,line2 , line3,line4");

  auto constexpr src2 = "line1\n"_fs;
  auto constexpr res2 = join_lines(src2);
  static_assert(res2.sv() == "line1");
  REQUIRE(res2.sv() == "line1");

  auto constexpr src3 = "line1\n\n"_fs;
  auto constexpr res3 = join_lines(src3);
  static_assert(res3.sv() == "line1");
  REQUIRE(res3.sv() == "line1");

  // Pipe adaptor
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::join_lines;
  static_assert(res_pipe.sv() == "line1line2  line3line4");
  REQUIRE(res_pipe.sv() == "line1line2  line3line4");

  auto constexpr res_pipe_sep = src | fops::join_lines(" ");
  static_assert(res_pipe_sep.sv() == "line1 line2   line3 line4");
  REQUIRE(res_pipe_sep.sv() == "line1 line2   line3 line4");
}

TEST_CASE("join_lines NTTP version") {
  using namespace frozenchars::literals;
  namespace fops = frozenchars::ops;

#if !defined(_MSC_VER)
  // 基本動作
  auto constexpr r1 = frozenchars::join_lines<", "_fs>("line1\nline2\nline3"_fs);
  static_assert(r1.sv() == "line1, line2, line3");
  REQUIRE(r1.sv() == "line1, line2, line3");

  // 末尾改行あり
  auto constexpr r2 = frozenchars::join_lines<" | "_fs>("a\nb\n"_fs);
  static_assert(r2.sv() == "a | b");
  REQUIRE(r2.sv() == "a | b");

  // 空文字列
  auto constexpr r3 = frozenchars::join_lines<","_fs>(""_fs);
  static_assert(r3.sv() == "");
  REQUIRE(r3.sv() == "");

  // 1行のみ
  auto constexpr r4 = frozenchars::join_lines<","_fs>("only"_fs);
  static_assert(r4.sv() == "only");
  REQUIRE(r4.sv() == "only");

  // パイプ演算子
  auto constexpr r5 = "line1\nline2"_fs | fops::join_lines_nttp<" :: "_fs>;
  static_assert(r5.sv() == "line1 :: line2");
  REQUIRE(r5.sv() == "line1 :: line2");

  // 正確なバッファサイズ版
  auto constexpr r6 = frozenchars::join_lines<"a\nb\nc"_fs, " | "_fs>();
  static_assert(r6.sv() == "a | b | c");
  static_assert(r6.length == 9uz);
  static_assert(sizeof(r6.buffer) == 10uz);
#endif
}

TEST_CASE("trim_trailing_spaces") {
  auto constexpr src = "line1  \nline2\t\nline3 "_fs;
  auto constexpr res = trim_trailing_spaces(src);
  static_assert(res.sv() == "line1\nline2\nline3");
  REQUIRE(res.sv() == "line1\nline2\nline3");

  // Pipe adaptor
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::trim_trailing_spaces;
  static_assert(res_pipe.sv() == "line1\nline2\nline3");
  REQUIRE(res_pipe.sv() == "line1\nline2\nline3");
}

TEST_CASE("remove_empty_lines") {
  auto constexpr src = "line1\n\nline2\n\n\nline3\n"_fs;
  auto constexpr res = remove_empty_lines(src);
  static_assert(res.sv() == "line1\nline2\nline3\n");
  REQUIRE(res.sv() == "line1\nline2\nline3\n");

  // Pipe adaptor
  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::remove_empty_lines;
  static_assert(res_pipe.sv() == "line1\nline2\nline3\n");
  REQUIRE(res_pipe.sv() == "line1\nline2\nline3\n");
}

TEST_CASE("remove_leading_empty_lines") {
  auto constexpr src = "\n\n\nline1\n\nline2\n"_fs;

  auto constexpr res_all = remove_leading_empty_lines(src);
  static_assert(res_all.sv() == "line1\n\nline2\n");
  REQUIRE(res_all.sv() == "line1\n\nline2\n");

  auto constexpr res_two = remove_leading_empty_lines(src, 2);
  static_assert(res_two.sv() == "\nline1\n\nline2\n");
  REQUIRE(res_two.sv() == "\nline1\n\nline2\n");

  namespace fops = frozenchars::ops;
  auto constexpr res_pipe_all = src | fops::remove_leading_empty_lines;
  static_assert(res_pipe_all.sv() == "line1\n\nline2\n");
  REQUIRE(res_pipe_all.sv() == "line1\n\nline2\n");

  auto constexpr res_pipe_two = src | fops::remove_leading_empty_lines(2);
  static_assert(res_pipe_two.sv() == "\nline1\n\nline2\n");
  REQUIRE(res_pipe_two.sv() == "\nline1\n\nline2\n");
}

TEST_CASE("remove_trailing_empty_lines") {
  auto constexpr src = "line1\n\nline2\n\n\n"_fs;

  auto constexpr res_all = remove_trailing_empty_lines(src);
  static_assert(res_all.sv() == "line1\n\nline2\n");
  REQUIRE(res_all.sv() == "line1\n\nline2\n");

  auto constexpr res_one = remove_trailing_empty_lines(src, 1);
  static_assert(res_one.sv() == "line1\n\nline2\n\n");
  REQUIRE(res_one.sv() == "line1\n\nline2\n\n");

  namespace fops = frozenchars::ops;
  auto constexpr res_pipe_all = src | fops::remove_trailing_empty_lines;
  static_assert(res_pipe_all.sv() == "line1\n\nline2\n");
  REQUIRE(res_pipe_all.sv() == "line1\n\nline2\n");

  auto constexpr res_pipe_one = src | fops::remove_trailing_empty_lines(1);
  static_assert(res_pipe_one.sv() == "line1\n\nline2\n\n");
  REQUIRE(res_pipe_one.sv() == "line1\n\nline2\n\n");
}

TEST_CASE("collapse_empty_lines") {
  auto constexpr src = "\n\nline1\n\n\nline2\n\n\n\nline3\n\n"_fs;

  auto constexpr res = collapse_empty_lines(src);
  static_assert(res.sv() == "\nline1\n\nline2\n\nline3\n\n");
  REQUIRE(res.sv() == "\nline1\n\nline2\n\nline3\n\n");

  namespace fops = frozenchars::ops;
  auto constexpr res_pipe = src | fops::collapse_empty_lines;
  static_assert(res_pipe.sv() == "\nline1\n\nline2\n\nline3\n\n");
  REQUIRE(res_pipe.sv() == "\nline1\n\nline2\n\nline3\n\n");
}
