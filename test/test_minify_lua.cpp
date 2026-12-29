/// @file test_minify_lua.cpp
/// @brief Lua/Luau minify の統合テスト

#include "catch2/catch_all.hpp"

#include "frozenchars/ops.hpp"
#include "frozenchars/minify.hpp"

using frozenchars::minify_lua;
using frozenchars::minify_lua_opt;
using namespace frozenchars::literals;
namespace fops = frozenchars::ops;

// ═════════════════════════════════════════════════════════════════════════════
// Lua/Luau minify — コンパイル時検証（static_assert）
// ═════════════════════════════════════════════════════════════════════════════

namespace {

// 1. 行コメント除去
static_assert(minify_lua("local x = 1 -- c\nlocal y = 2").sv() == "local x=1 local y=2");

// 2. 長括弧コメント L0
static_assert(minify_lua("--[[ block ]]local x = 1").sv() == "local x=1");

// 3. 長括弧コメント L2
static_assert(minify_lua("--[==[ nested ]] ]==]local x").sv() == "local x");

// 4. 長文字列内の -- は保持
static_assert(minify_lua("s = [[ -- not a comment ]]").sv() == "s=[[ -- not a comment ]]");

// 5. 長文字列 L1: 分離された ]=] を認識
static_assert(minify_lua("s=[=[ a ]=]").sv() == "s=[=[ a ]=]");

// 6. 短文字列内の --
static_assert(minify_lua("s = '-- not a comment'").sv() == "s='-- not a comment'");

// 7. トークン境界（ident-ident）で空白を保持
static_assert(minify_lua("local x").sv() == "local x");

// 8. 不要な空白の除去
static_assert(minify_lua("local   x   =   1").sv() == "local x=1");

// 9. 空行の除去（改行は単一空白に畳まれる）
static_assert(minify_lua("a\n\n\nb").sv() == "a b");

// 10. keep_directives で --!strict を保持
static_assert(minify_lua("--!strict\nlocal x = 1", minify_lua_opt::keep_directives).sv() ==
              "--!strict\nlocal x=1");

// 11. none では --!strict も削除
static_assert(minify_lua("--!strict\nlocal x").sv() == "local x");

// 12. テーブル索引内の長括弧文字列は '[' と分離する
static_assert(minify_lua("local x = t[ [[key]] ]").sv() == "local x=t[ [[key]]]");

// 13. ドット連結のトークン融合を防ぐ
static_assert(minify_lua("return 1. .. \"a\"").sv() == "return 1. ..\"a\"");
static_assert(minify_lua("return a .. ...").sv() == "return a.. ...");
static_assert(minify_lua("return 0xA .. \"a\"").sv() == "return 0xA ..\"a\"");
static_assert(minify_lua("return 0x.A .. \"a\"").sv() == "return 0x.A ..\"a\"");
static_assert(minify_lua("return 0xFF_AA .. \"a\"").sv() == "return 0xFF_AA ..\"a\"");
static_assert(minify_lua("return 0x1p+2 .. \"a\"").sv() == "return 0x1p+2 ..\"a\"");

// 14. Luau バッククォート補間文字列（内容・エスケープ・補間を保持）
static_assert(minify_lua("local s = `hello   world -- not comment`").sv() == "local s=`hello   world -- not comment`");
static_assert(minify_lua(R"(local s = `a \` b { 1 + 2 }`)").sv() == R"(local s=`a \` b { 1 + 2 }`)");
static_assert(minify_lua("local s = `a {`b`} c`").sv() == "local s=`a {`b`} c`");
static_assert(minify_lua("local s = `a {\"{\"} b` local x = 1").sv() == "local s=`a {\"{\"} b` local x=1");
static_assert(minify_lua("local s = `a {`b {c}`} d`").sv() == "local s=`a {`b {c}`} d`");
static_assert(minify_lua(R"(local s = `a { `it's` } b` local x = 1)").sv() == R"(local s=`a { `it's` } b` local x=1)");
static_assert(minify_lua(R"(local s = `a { `}` } b` local x = 1)").sv() == R"(local s=`a { `}` } b` local x=1)");

// 15. CRLF のディレクティブ行は裸の '\r' を残さない
static_assert(minify_lua("--!strict\r\nlocal x = 1", minify_lua_opt::keep_directives).sv() == "--!strict\nlocal x=1");

} // namespace

// ═════════════════════════════════════════════════════════════════════════════
// 実行時検証（TEST_CASE）
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_lua - コメント・空白の除去", "[minifier]")
{
  SECTION("行コメント除去")
  {
    auto constexpr result = minify_lua("local x = 1 -- c\nlocal y = 2");
    static_assert(result.sv() == "local x=1 local y=2");
    REQUIRE(result.sv() == "local x=1 local y=2");
  }

  SECTION("長括弧コメント L0")
  {
    auto constexpr result = minify_lua("--[[ block ]]local x = 1");
    REQUIRE(result.sv() == "local x=1");
  }

  SECTION("長括弧コメント L2")
  {
    auto constexpr result = minify_lua("--[==[ nested ]] ]==]local x");
    REQUIRE(result.sv() == "local x");
  }

  SECTION("長文字列内の -- は保持")
  {
    auto constexpr result = minify_lua("s = [[ -- not a comment ]]");
    REQUIRE(result.sv() == "s=[[ -- not a comment ]]");
  }

  SECTION("短文字列内の -- は保持")
  {
    auto constexpr result = minify_lua("s = '-- not a comment'");
    REQUIRE(result.sv() == "s='-- not a comment'");
  }

  SECTION("不要な空白の除去")
  {
    auto constexpr result = minify_lua("local   x   =   1");
    REQUIRE(result.sv() == "local x=1");
  }

  SECTION("空行の除去")
  {
    auto constexpr result = minify_lua("a\n\n\nb");
    REQUIRE(result.sv() == "a b");
  }
}

TEST_CASE("minify_lua - keep_directives オプション", "[minifier]")
{
  SECTION("ディレクティブを保持")
  {
    auto constexpr result = minify_lua("--!strict\nlocal x = 1",
                                       minify_lua_opt::keep_directives);
    REQUIRE(result.sv() == "--!strict\nlocal x=1");
  }

  SECTION("デフォルトではディレクティブも削除")
  {
    auto constexpr result = minify_lua("--!strict\nlocal x");
    REQUIRE(result.sv() == "local x");
  }
}

TEST_CASE("minify_lua - セミコロン除去", "[minifier]")
{
  // EOF 直前のセミコロンは除去
  SECTION("末尾セミコロン")
  {
    auto constexpr result = minify_lua("local x = 1;");
    REQUIRE(result.sv() == "local x=1");
  }

  // '}' 直前のセミコロンは除去
  SECTION("ブロック末尾セミコロン")
  {
    auto constexpr result = minify_lua("do local x = 1; end");
    REQUIRE(result.sv() == "do local x=1;end");
  }

  // 文脈で必要なセミコロンは保持
  SECTION("識別子間のセミコロン")
  {
    auto constexpr result = minify_lua("x = 1; y = 2");
    REQUIRE(result.sv() == "x=1;y=2");
  }

  // コメント経由で '}' が続く場合は除去
  SECTION("コメント経由ブロック末尾")
  {
    auto constexpr result = minify_lua("do local x = 1; -- c\nend");
    REQUIRE(result.sv() == "do local x=1;end");
  }
}

TEST_CASE("minify_lua - ops パイプ演算子", "[minifier]")
{
  SECTION("FrozenString からパイプ")
  {
    auto constexpr result = "local x = 1 -- c\nlocal y = 2"_fs
      | fops::minify_lua;
    static_assert(result.sv() == "local x=1 local y=2");
    REQUIRE(result.sv() == "local x=1 local y=2");
  }

  SECTION("オプション付きパイプ")
  {
    auto constexpr result = "--!strict\nlocal x = 1"_fs
      | fops::minify_lua(minify_lua_opt::keep_directives);
    REQUIRE(result.sv() == "--!strict\nlocal x=1");
  }
}

// バッファ末尾はゼロ埋めされ、size() は実長を返す
namespace {
template <std::size_t N>
constexpr bool buffer_trailing_zero(frozenchars::FrozenString<N> const& s) {
  for (std::size_t i = s.size(); i + 1 < N; ++i) {
    if (s.buffer[i] != '\0') {
      return false;
    }
  }
  return true;
}
} // namespace

TEST_CASE("minify_lua - size() は実長を返しバッファ末尾はゼロ", "[minifier][regression]")
{
  auto constexpr c = "local x = 1 -- c\nlocal y = 2"_fs | fops::minify_lua;
  static_assert(c.size() == 19); // "local x=1 local y=2"
  static_assert(c.size() < c.buffer.size());
  static_assert(buffer_trailing_zero(c));
  REQUIRE(c.size() == 19);
  REQUIRE(buffer_trailing_zero(c));
}

TEST_CASE("minify_lua - トークン融合を防ぐ空白は維持する", "[minifier]")
{
  // `- -` を詰めると `--` コメントになってしまう
  static_assert(minify_lua("x = a - -b").sv() == "x=a- -b");
  // 数値直後の `..` を詰めると不正な数値リテラル `1..y` になる
  static_assert(minify_lua("x = 1 .. y").sv() == "x=1 ..y");
  static_assert(minify_lua("x = a .. b").sv() == "x=a..b");
  REQUIRE(minify_lua("x = a - -b").sv() == "x=a- -b");
}

TEST_CASE("minify_lua - issue #171 回帰テスト", "[minifier][regression]") {
  SECTION("テーブル索引内の長括弧文字列") {
    REQUIRE(minify_lua("local x = t[ [[key]] ]").sv() == "local x=t[ [[key]]]");
    REQUIRE(minify_lua("local x = t[ [=[key]=] ]").sv() == "local x=t[ [=[key]=]]");
  }

  SECTION("ドット連結のトークン融合を防ぐ") {
    REQUIRE(minify_lua("return 1. .. \"a\"").sv() == "return 1. ..\"a\"");
    REQUIRE(minify_lua("return a .. ...").sv() == "return a.. ...");
    REQUIRE(minify_lua("return 0xA .. \"a\"").sv() == "return 0xA ..\"a\"");
    REQUIRE(minify_lua("return 0xff .. \"a\"").sv() == "return 0xff ..\"a\"");
    REQUIRE(minify_lua("return 0x.A .. \"a\"").sv() == "return 0x.A ..\"a\"");
    REQUIRE(minify_lua("return 0xFF_AA .. \"a\"").sv() == "return 0xFF_AA ..\"a\"");
    REQUIRE(minify_lua("return 0x1p+2 .. \"a\"").sv() == "return 0x1p+2 ..\"a\"");
    REQUIRE(minify_lua("x = a .. b").sv() == "x=a..b");
  }

  SECTION("Luau バッククォート補間文字列") {
    REQUIRE(minify_lua("local s = `hello   world -- not comment`").sv() == "local s=`hello   world -- not comment`");
    REQUIRE(minify_lua(R"(local s = `a \` b { 1 + 2 }`)").sv() == R"(local s=`a \` b { 1 + 2 }`)");
    REQUIRE(minify_lua("local s = `a {`b`} c`").sv() == "local s=`a {`b`} c`");
    REQUIRE(minify_lua("local s = `a {\"{\"} b` local x = 1").sv() == "local s=`a {\"{\"} b` local x=1");
    REQUIRE(minify_lua(R"(local s = `a { `it's` } b` local x = 1)").sv() == R"(local s=`a { `it's` } b` local x=1)");
    REQUIRE(minify_lua(R"(local s = `a { `}` } b` local x = 1)").sv() == R"(local s=`a { `}` } b` local x=1)");
  }

  SECTION("補間式内の長括弧とコメント") {
    REQUIRE(minify_lua("local s = `{ [=[`}]=] } x` local y = 1").sv() == "local s=`{ [=[`}]=] } x` local y=1");
    REQUIRE(minify_lua("local s = `{ -- `}\n 1 } x` local y = 1").sv() == "local s=`{ -- `}\n 1 } x` local y=1");
    REQUIRE(minify_lua("local s = `{ --[=[`}]=] 1 } x` local y = 1").sv() == "local s=`{ --[=[`}]=] 1 } x` local y=1");
    REQUIRE(minify_lua("local s = `{ [==[`}]`]==] } x` local y = 1").sv() == "local s=`{ [==[`}]`]==] } x` local y=1");
    REQUIRE(minify_lua("local s = `{ f([=[`}]=]) } x` local y = 1").sv() == "local s=`{ f([=[`}]=]) } x` local y=1");
  }

  SECTION("CRLF ディレクティブ") {
    REQUIRE(minify_lua("--!strict\r\nlocal x = 1", minify_lua_opt::keep_directives).sv() == "--!strict\nlocal x=1");
    REQUIRE(minify_lua("--!strict\r\nlocal x = 1").sv() == "local x=1");
  }
}

TEST_CASE("minify_lua - issue #258 回帰テスト", "[minifier][regression]") {
  SECTION("補間式内の未閉じ長括弧コメントは EOF まで verbatim") {
    auto constexpr result = minify_lua("local s = `{ --[[ unclosed\n} x` local y = 1");
    static_assert(result.sv() == "local s=`{ --[[ unclosed\n} x` local y = 1");
    REQUIRE(result.sv() == "local s=`{ --[[ unclosed\n} x` local y = 1");
  }

  SECTION("補間式内の未閉じ長括弧文字列は EOF まで verbatim") {
    auto constexpr result = minify_lua("local s = `{ [==[ unclosed ]=]\n} x` local y = 1");
    static_assert(result.sv() == "local s=`{ [==[ unclosed ]=]\n} x` local y = 1");
    REQUIRE(result.sv() == "local s=`{ [==[ unclosed ]=]\n} x` local y = 1");
  }

  SECTION("閉じた長括弧は従来どおり補間式の解析を継続する") {
    auto constexpr comment = minify_lua("local s = `{ --[=[`}]=] 1 } x` local y = 1");
    static_assert(comment.sv() == "local s=`{ --[=[`}]=] 1 } x` local y=1");
    REQUIRE(comment.sv() == "local s=`{ --[=[`}]=] 1 } x` local y=1");
    auto constexpr str = minify_lua("local s = `{ [==[`}]`]==] } x` local y = 1");
    static_assert(str.sv() == "local s=`{ [==[`}]`]==] } x` local y=1");
    REQUIRE(str.sv() == "local s=`{ [==[`}]`]==] } x` local y=1");
  }
}
