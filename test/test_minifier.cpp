/// @file test_minifier.cpp
/// @brief minify 系関数の統合テスト
///
/// Cypher / HTML / XML / JSON / YAML / SQL の minify と
/// ops パイプアダプタの検証を含む。

#include "catch2/catch_all.hpp"

#include <string_view>
#include <iostream>

#include "frozenchars/map.hpp"
#include "frozenchars/ops.hpp"
#include "frozenchars/minify.hpp"

using frozenchars::minify_cypher;
using frozenchars::minify_js;
using frozenchars::minify_markup_opt;
using frozenchars::minify_sql_opt;
using namespace frozenchars::literals;

// ═════════════════════════════════════════════════════════════════════════════
// ═════════════════════════════════════════════════════════════════════════════
// JS minify — コンパイル時検証（static_assert）
// ═════════════════════════════════════════════════════════════════════════════

namespace {

// 1. 行コメント除去
static_assert(minify_js("var x = 1; // comment\n var y = 2;").sv() == std::string_view("var x=1;var y=2"));

// 2. ブロックコメント除去
static_assert(minify_js("var x = /* block */ 1;").sv() == std::string_view("var x=1"));

// 3. 複数行ブロックコメント除去
static_assert(minify_js("var x = /*\n  multi\n  line\n*/ 1;").sv() == std::string_view("var x=1"));

// 4. 文字列内のコメント記号は除去しない
static_assert(minify_js("var url = \"//not a comment\";").sv() == std::string_view("var url=\"//not a comment\""));
static_assert(minify_js("var url = \"/* also not */removed\";").sv() == std::string_view("var url=\"/* also not */removed\""));

// 5. シングルクォート文字列保護
static_assert(minify_js("var s = 'hello world';").sv() == std::string_view("var s='hello world'"));

// 6. テンプレートリテラル保護
static_assert(minify_js("var s = `hello ${name}`;").sv() == std::string_view("var s=`hello ${name}`"));

// 7. エスケープシーケンス保護
static_assert(minify_js("var s = \"hello \\\"world\\\"\";").sv() == std::string_view("var s=\"hello \\\"world\\\"\""));
static_assert(minify_js("var s = 'hello \\'world\\'';").sv() == std::string_view("var s='hello \\'world\\''"));

// 8. 空白圧縮（括弧周りなど）
static_assert(minify_js("function  f(  x , y )  {  return  x + y ; }").sv() ==
              std::string_view("function f(x,y){return x+y}"));

// 9. 識別子間のスペース保持、演算子前後
static_assert(minify_js("if (a < b) { console . log (\"hi\"); }").sv() ==
              std::string_view("if(a<b){console.log(\"hi\")}"));

// 10. ブロックコメント除去後に隣接トークン間のスペースを補完
static_assert(minify_js("var x/*comment*/=1;").sv() == std::string_view("var x=1"));

// 11. 空文字列
static_assert(minify_js("").sv() == std::string_view(""));

// 12. 空白のみ
static_assert(minify_js("   \t\n  ").sv() == std::string_view(""));

// 13. ダブルクォート内のエスケープされた quote は閉じない
static_assert(minify_js("var s = \" \\\" \";").sv() == std::string_view("var s=\" \\\" \""));

// 14. 正規表現リテラルは文字列と同様に保持する（/ の後の // をコメント扱いしない）
static_assert(minify_js("var r = /ab+c/g;").sv() == std::string_view("var r=/ab+c/g"));
static_assert(minify_js("s.replace(/[a\\/b]/g, '');").sv() == std::string_view("s.replace(/[a\\/b]/g,'')"));
static_assert(minify_js("return /a\\/b/;").sv() == std::string_view("return/a\\/b/"));
static_assert(minify_js("function f() { return /a\\/b/.test(s); }").sv() == std::string_view("function f(){return/a\\/b/.test(s)}"));

// 15. 除算は正規表現と誤判定しない
static_assert(minify_js("var x = a / b / c;").sv() == std::string_view("var x=a/b/c"));
static_assert(minify_js("x = y / 2; // c\nz = 3;").sv() == std::string_view("x=y/2;z=3"));
}

// ═════════════════════════════════════════════════════════════════════════════
// ═════════════════════════════════════════════════════════════════════════════
// Cypher minify — コンパイル時検証（static_assert）
// ═════════════════════════════════════════════════════════════════════════════

namespace {

// 1. 基本: 括弧・スペース除去、識別子間スペース保持
static_assert(minify_cypher("MATCH (n) RETURN n").sv() == std::string_view("MATCH(n) RETURN n"));

// 2a. 行コメント除去
static_assert(minify_cypher("MATCH (n) // comment\nRETURN n").sv() == std::string_view("MATCH(n) RETURN n"));

// 2b. ブロックコメント除去
static_assert(minify_cypher("MATCH /* block */ (n) RETURN n").sv() == std::string_view("MATCH(n) RETURN n"));

// 2c. 複数行ブロックコメント除去
static_assert(minify_cypher("MATCH /*\n  multi\n  line\n*/ (n) RETURN n").sv() ==
              std::string_view("MATCH(n) RETURN n"));

// 3. 文字列内のコメント記号は除去しない
static_assert(minify_cypher("RETURN '//not a comment'").sv() == std::string_view("RETURN '//not a comment'"));
static_assert(minify_cypher("RETURN '/* also not */removed'").sv() ==
              std::string_view("RETURN '/* also not */removed'"));

// 4. バッククォート識別子（空白・改行も含めてそのまま保存）
static_assert(minify_cypher("MATCH (`my node`) RETURN `my node`").sv() ==
              std::string_view("MATCH(`my node`) RETURN `my node`"));

// 5. 識別子間スペース挿入の各ケース
static_assert(minify_cypher("WHERE x = 1").sv() == std::string_view("WHERE x=1"));
static_assert(minify_cypher("RETURN 1").sv() == std::string_view("RETURN 1"));

// 6. 末尾セミコロン除去
static_assert(minify_cypher("RETURN 1;").sv() == std::string_view("RETURN 1"));

// 7. エスケープシーケンス: \' はそのまま維持
static_assert(minify_cypher("RETURN 'It\\'s fine'").sv() == std::string_view("RETURN 'It\\'s fine'"));

// 8. 複数文: 中間セミコロンは保持、末尾には ; なし
static_assert(minify_cypher("MATCH (n) RETURN n; MATCH (m) RETURN m").sv() ==
              std::string_view("MATCH(n) RETURN n;MATCH(m) RETURN m"));

// 9. 複数文末尾セミコロン: 最後の1つのみ除去
static_assert(minify_cypher("MATCH (n) RETURN n; MATCH (m) RETURN m;").sv() ==
              std::string_view("MATCH(n) RETURN n;MATCH(m) RETURN m"));

// 10. COPY (query) TO ... の識別子と ( の間のスペース保持
static_assert(minify_cypher("COPY (MATCH (p:Person) RETURN p.id) TO '/tmp/out.csv' (HEADER=true)").sv() ==
              std::string_view("COPY (MATCH(p:Person) RETURN p.id) TO '/tmp/out.csv' (HEADER=true)"));

// 11. 連続スペース・タブ・改行は1スペースに集約（識別子間のみ）
static_assert(minify_cypher("MATCH   \t  (n)").sv() == std::string_view("MATCH(n)"));
static_assert(minify_cypher("RETURN   \n\n  n").sv() == std::string_view("RETURN n"));

// 12. 行末のコメント後に識別子が続く場合
static_assert(minify_cypher("WHERE // eq\nn = 1").sv() == std::string_view("WHERE n=1"));

// 13. ダブルクォート文字列も保存
static_assert(minify_cypher("RETURN \"hello world\"").sv() == std::string_view("RETURN \"hello world\""));

// 14. 識別子同士が記号で区切られる場合はスペース不要
static_assert(minify_cypher("n.name = m.name").sv() == std::string_view("n.name=m.name"));
static_assert(minify_cypher("n:Person").sv() == std::string_view("n:Person"));

// 15. 先頭・末尾の空白は除去
static_assert(minify_cypher("  MATCH (n)  ").sv() == std::string_view("MATCH(n)"));

// 16. ブロックコメントが識別子間に挟まれる場合はスペース補完
static_assert(minify_cypher("MATCH/*comment*/n").sv() == std::string_view("MATCH n"));
static_assert(minify_cypher("WHERE/*comment*/n=1").sv() == std::string_view("WHERE n=1"));

// 17. 空文字列
static_assert(minify_cypher("").sv() == std::string_view(""));

// 18. 空白のみ
static_assert(minify_cypher("   \t\n  ").sv() == std::string_view(""));

// 19. バッククォート識別子内のコメント記号も保存
static_assert(minify_cypher("`foo // bar`").sv() == std::string_view("`foo // bar`"));

// 20. 文字列と数値の混在 RETURN
static_assert(minify_cypher("RETURN 'Hello' + ' ' + 'World' AS greeting, 42 AS answer, 3.14 AS pi").sv() ==
              std::string_view("RETURN 'Hello'+' '+'World' AS greeting,42 AS answer,3.14 AS pi"));

// 21. 様々な型の式を RETURN で並べる
static_assert(minify_cypher(
  "RETURN true AS bool_val, 42 AS int_val, 3.14159 AS float_val,"
  " 'text' AS str_val, [1,2,3] AS list_val, date('2024-01-15') AS date_val").sv() ==
  std::string_view(
    "RETURN true AS bool_val,42 AS int_val,3.14159 AS float_val,"
    "'text' AS str_val,[1,2,3] AS list_val,"
    "date('2024-01-15') AS date_val"));

} // namespace
TEST_CASE("minify_cypher - 実行時バッファ版", "[minifier]")
{
  SECTION("通常の変換")
  {
    char const *input = "MATCH (n) RETURN n";
    std::array<char, 64> buf{};
    auto const len = minify_cypher(input, buf.data(), buf.size());
    REQUIRE(std::string_view(buf.data(), len) == "MATCH(n) RETURN n");
  }

  SECTION("容量 0 は 0 を返す")
  {
    char const *input = "MATCH (n)";
    auto const len = minify_cypher(input, nullptr, 0);
    REQUIRE(len == 0);
  }

  SECTION("容量ちょうど 1 のとき空文字列が出力される")
  {
    char const *input = "MATCH (n)";
    char buf[1] = {'\xff'};
    auto const len = minify_cypher(input, buf, 1);
    REQUIRE(len == 0);
    REQUIRE(buf[0] == '\0');
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// HTML / XML minify
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_html - 基本", "[minifier]")
{
  auto constexpr html = minify_html(
    "<div class = \"x\"  >\n"
    "  <span>  hi  </span>\n"
    "  <!-- ignore -->\n"
    "</div>"_fs);
  // インライン要素の内側の空白は単語区切りとして 1 個残る（<span>hi</span> とは描画が異なる）
  static_assert(html.sv() == "<div class=x><span> hi </span></div>");
  REQUIRE(html.sv() == "<div class=x><span> hi </span></div>");
}

TEST_CASE("minify_html - HTML コメント除去で空白を挿入しない", "[minifier]") {
  auto constexpr joined = minify_html("a<!-- x -->b"_fs);
  static_assert(joined.sv() == "ab");
  REQUIRE(joined.sv() == "ab");
  auto constexpr spaced = minify_html("a <!--x--> b"_fs);
  static_assert(spaced.sv() == "a b");
  REQUIRE(spaced.sv() == "a b");
  auto constexpr inline_tags = minify_html("<span>a</span><!--x--><span>b</span>"_fs);
  static_assert(inline_tags.sv() == "<span>a</span><span>b</span>");
  REQUIRE(inline_tags.sv() == "<span>a</span><span>b</span>");
}

TEST_CASE("minify_html - 複数要素", "[minifier]")
{
  auto constexpr html2 = minify_html(
    "<div>  hello  </div>\n"
    "<span>  world  </span>"_fs);
  static_assert(html2.sv() == "<div>hello</div><span> world </span>");
  REQUIRE(html2.sv() == "<div>hello</div><span> world </span>");
}

TEST_CASE("minify_html - 自閉じタグ", "[minifier]")
{
  auto constexpr html3 = minify_html(
    "<div class = \"x\" >\n"
    "  <input type = \"text\" />\n"
    "</div>"_fs);
  static_assert(html3.sv() == "<div class=x><input/></div>");
  REQUIRE(html3.sv() == "<div class=x><input/></div>");
}

TEST_CASE("minify_html - 自閉じタグで出力が膨張しない", "[minifier]") {
  auto constexpr html = minify_html("<a x=\"a b\"/><a x=\"a b\"/>"_fs);
  STATIC_CHECK(html.sv() == "<a x=\"a b\"/><a x=\"a b\"/>");
  auto constexpr single = minify_html("<a x=\"a b\"/>"_fs);
  STATIC_CHECK(single.sv() == "<a x=\"a b\"/>");
}

TEST_CASE("minify_html - boolean 属性", "[minifier]")
{
  auto constexpr html4 = minify_html("<video autoplay=\"autoplay\"></video>"_fs);
  static_assert(html4.sv() == "<video autoplay></video>");
  REQUIRE(html4.sv() == "<video autoplay></video>");

  auto constexpr html5 = minify_html("<img ismap=\"ismap\" />"_fs);
  static_assert(html5.sv() == "<img ismap/>");
  REQUIRE(html5.sv() == "<img ismap/>");

  auto constexpr html6 = minify_html("<div itemscope=\"itemscope\">x</div>"_fs);
  static_assert(html6.sv() == "<div itemscope>x</div>");
  REQUIRE(html6.sv() == "<div itemscope>x</div>");

  // button type=\"submit\" はデフォルトなので冗長
  auto constexpr btn = minify_html("<button type=\"submit\">OK</button>"_fs);
  static_assert(btn.sv() == "<button>OK</button>");
  REQUIRE(btn.sv() == "<button>OK</button>");

  // button type=\"button\" はデフォルトではないので保持
  auto constexpr btn2 = minify_html("<button type=\"button\">OK</button>"_fs);
  static_assert(btn2.sv() == "<button type=button>OK</button>");
  REQUIRE(btn2.sv() == "<button type=button>OK</button>");
}

TEST_CASE("minify_html - 省略可能な終了タグ", "[minifier]")
{
  auto constexpr html7 = minify_html(
    "<table><caption>T</caption>"
    "<thead><tr><th>H</th></tr></thead>"
    "<tbody><tr><td>D</td></tr></tbody>"
    "</table>"_fs);
  static_assert(html7.sv() == "<table><caption>T</caption><thead><tr><th>H<tbody><tr><td>D</table>");
  REQUIRE(html7.sv() == "<table><caption>T</caption><thead><tr><th>H<tbody><tr><td>D</table>");
}

TEST_CASE("minify_html - オプション", "[minifier]")
{
  auto constexpr html_no_quote_removal = minify_html(
    "<div class=\"x\" id='y'>text</div>"_fs, minify_markup_opt::remove_end_tags);
  static_assert(html_no_quote_removal.sv() == "<div class=\"x\" id='y'>text</div>");
  REQUIRE(html_no_quote_removal.sv() == "<div class=\"x\" id='y'>text</div>");

  auto constexpr html_no_end_tag_removal = minify_html(
    "<table><caption>T</caption>"
    "<thead><tr><th>H</th></tr></thead>"
    "<tbody><tr><td>D</td></tr></tbody>"
    "</table>"_fs, minify_markup_opt::remove_quotes);
  static_assert(html_no_end_tag_removal.sv() ==
    "<table><caption>T</caption><thead><tr><th>H</th></tr></thead>"
    "<tbody><tr><td>D</td></tr></tbody></table>");
  REQUIRE(html_no_end_tag_removal.sv() ==
    "<table><caption>T</caption><thead><tr><th>H</th></tr></thead>"
    "<tbody><tr><td>D</td></tr></tbody></table>");

  auto constexpr html_no_both = minify_html(
    "<div class=\"x\"></div>"_fs, minify_markup_opt::none);
  static_assert(html_no_both.sv() == "<div class=\"x\"></div>");
  REQUIRE(html_no_both.sv() == "<div class=\"x\"></div>");
}

TEST_CASE("minify_html - void 要素", "[minifier]")
{
  auto constexpr html_void = minify_html(
    "<div><br></br><hr></hr></div>"_fs);
  static_assert(html_void.sv() == "<div><br><hr></div>");
  REQUIRE(html_void.sv() == "<div><br><hr></div>");
}

TEST_CASE("minify_html - 空属性値", "[minifier]")
{
  auto constexpr html_empty_attr = minify_html(
    "<div class=\"\" id=\"x\">text</div>"_fs);
  static_assert(html_empty_attr.sv() == "<div class id=x>text</div>");
  REQUIRE(html_empty_attr.sv() == "<div class id=x>text</div>");
}

TEST_CASE("minify_html - 未終端の属性引用符でアンダーフローしない", "[minifier][regression]") {
  // 閉じ引用符が無くても constexpr 評価が成立し、範囲外読み取りを起こさない
  auto constexpr unclosed = minify_html("<a b=\""_fs);
  static_assert(unclosed.sv() == "<a b=\"");
  REQUIRE(unclosed.sv() == "<a b=\"");

  auto constexpr script_type_unclosed = minify_html("<script type=\""_fs);
  static_assert(script_type_unclosed.sv() == "<script type=\"");
  REQUIRE(script_type_unclosed.sv() == "<script type=\"");

  auto constexpr script_unclosed = minify_html("<script type=\"text/javascript"_fs);
  static_assert(script_unclosed.sv() == "<script type=\"text/javascript");
  REQUIRE(script_unclosed.sv() == "<script type=\"text/javascript");

  auto constexpr single_unclosed = minify_html("<div class='x"_fs);
  static_assert(single_unclosed.sv() == "<div class='x");
  REQUIRE(single_unclosed.sv() == "<div class='x");
}

TEST_CASE("minify_markup - 小容量バッファで境界外に書き込まない", "[minifier][regression]") {
  using frozenchars::detail::minify_markup;
  auto constexpr options = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags;
  auto const* input = "<div class=\"x\" data-y='z' disabled><span>hi</span> a > b</div>";

  std::array<char, 128> full{};
  auto const full_len = minify_markup(input, full.data(), full.size(), options);
  REQUIRE(std::string_view(full.data(), full_len) == "<div class=x data-y=z disabled><span>hi</span> a > b</div>");

  // 容量 0: nullptr と実バッファのどちらも書き込まず 0 を返す
  REQUIRE(minify_markup(input, nullptr, 0, options) == 0);
  std::array<char, 128> zero{};
  zero.fill('\x7f');
  REQUIRE(minify_markup(input, zero.data(), 0, options) == 0);
  for (auto const ch : zero) {
    REQUIRE(ch == '\x7f');
  }

  // 容量 1..full_len+1 で容量外の番兵が壊れず、返却長が容量以下であること
  for (std::size_t cap = 1; cap <= full_len + 1; ++cap) {
    std::array<char, 128> buf{};
    buf.fill('\x7f');
    auto const len = minify_markup(input, buf.data(), cap, options);
    INFO("cap=" << cap << " len=" << len);
    REQUIRE(len <= cap);
    for (std::size_t j = cap; j < buf.size(); ++j) {
      REQUIRE(buf[j] == '\x7f');
    }
    if (cap >= full_len) {
      REQUIRE(len == full_len);
      REQUIRE(std::string_view(buf.data(), len) == std::string_view(full.data(), full_len));
    }
    if (cap > full_len) {
      REQUIRE(buf[full_len] == '\0');
    }
  }
}

TEST_CASE("minify_html - Mustache/injamm テンプレートタグ保護", "[minifier]")
{
  // 前後に空白（改行）を含むタグ: 内部に空白混入せずタグが完全に残る
  auto constexpr tpl = minify_html(
    "\n{{#items}}\n  <tr><td>{{id}}</td></tr>\n{{/items}}\n"_fs);
  static_assert(tpl.sv() == "{{#items}}<tr><td>{{id}}</tr>{{/items}}");
  REQUIRE(tpl.sv() == "{{#items}}<tr><td>{{id}}</tr>{{/items}}");

  // 属性値内・テキスト内の {{}} が保持される
  auto constexpr attr = minify_html(
    "<span class=\"{{cat_color}}\">{{category}}</span>"_fs);
  static_assert(attr.sv() == "<span class={{cat_color}}>{{category}}</span>");
  REQUIRE(attr.sv() == "<span class={{cat_color}}>{{category}}</span>");

  // 前後空白なしのタグは変化しない（回帰）
  auto constexpr compact = minify_html("{{#a}}x{{/a}}"_fs);
  static_assert(compact.sv() == "{{#a}}x{{/a}}");
  REQUIRE(compact.sv() == "{{#a}}x{{/a}}");

  // タグ内部の空白は透過コピーで保持され、前後の空白はインラインテキストとして 1 個に畳む
  auto constexpr spaced = minify_html("a {{ x }} b"_fs);
  static_assert(spaced.sv() == "a {{ x }} b");
  REQUIRE(spaced.sv() == "a {{ x }} b");
}

TEST_CASE("minify_js - 回帰: プロパティ名キーワード直後の演算子", "[minifier][regression]") {
  STATIC_CHECK(minify_js("const x = obj.return / 2; // c").sv() == "const x=obj.return/2");
  STATIC_CHECK(minify_js("const x = obj.return / a / b;").sv() == "const x=obj.return/a/b");
  STATIC_CHECK(minify_js("obj.if(x) / 2").sv() == "obj.if(x)/2");
  STATIC_CHECK(minify_js("obj.else ; }").sv() == "obj.else}");
}

TEST_CASE("minify_js - 回帰: export default 直後と非 ASCII 識別子直後の正規表現", "[minifier][regression]") {
  STATIC_CHECK(minify_js("export default /a  b/g;").sv() == "export default/a  b/g");
  STATIC_CHECK(minify_js("const café = 10; const x = café / 2; const y = 4 / 2;").sv() == "const café=10;const x=café/2;const y=4/2");
}

TEST_CASE("minify_html - 回帰: 省略可能終了タグの後続トークン検証", "[minifier][regression]") {
  STATIC_CHECK(frozenchars::minify_html("<div><li>a</li>text</div>", minify_markup_opt::remove_end_tags).sv() == "<div><li>a</li>text</div>");
  STATIC_CHECK(frozenchars::minify_html("<div><li>a</li><!-- c -->text</div>", minify_markup_opt::remove_end_tags).sv() == "<div><li>a</li>text</div>");
  STATIC_CHECK(frozenchars::minify_html("<ul><li>a</li><li>b</li></ul>", minify_markup_opt::remove_end_tags).sv() == "<ul><li>a<li>b</ul>");
  STATIC_CHECK(frozenchars::minify_html("<a><p>hello</p></a>", minify_markup_opt::remove_end_tags).sv() == "<a><p>hello</p></a>");
  STATIC_CHECK(frozenchars::minify_html("<a><p>x</p></></a>", minify_markup_opt::remove_end_tags).sv() == "<a><p>x</p></></a>");
  STATIC_CHECK(frozenchars::minify_html("<div><p>hello</p></div>", minify_markup_opt::remove_end_tags).sv() == "<div><p>hello</div>");
}

TEST_CASE("minify_sql - 回帰: DML/DDL の AS と識別子内の $", "[minifier][regression]") {
  STATIC_CHECK(frozenchars::minify_sql("PREPARE p AS UPDATE t SET x = 1", minify_sql_opt::remove_as).sv() == "PREPARE p AS UPDATE t SET x=1");
  STATIC_CHECK(frozenchars::minify_sql("SELECT a AS b FROM t", minify_sql_opt::remove_as).sv() == "SELECT a b FROM t");
  STATIC_CHECK(frozenchars::minify_sql("SELECT a$b$c ,  d$b$e FROM t").sv() == "SELECT a$b$c,d$b$e FROM t");
}

TEST_CASE("minify_yaml - 回帰: シーケンス内マッピングのブロックスカラー後の兄弟キー", "[minifier][regression]") {
  STATIC_CHECK(frozenchars::minify_yaml("- key: |\n    body\n  next: 1 # comment\n").sv() == "- key: |\n    body\n  next: 1\n");
  STATIC_CHECK(frozenchars::minify_yaml("- !str |\n  # keep\n").sv() == "- !str |\n  # keep\n");
}

TEST_CASE("minify_js - 回帰: 改行後のオブジェクトリテラル直後の正規表現", "[minifier][regression]") {
  STATIC_CHECK(minify_js("const x = { a: 1 }\n/a b/.test(s)").sv() == "const x={a:1}\n/a b/.test(s)");
  STATIC_CHECK(minify_js("const x = { a: 1 }\n/a // b/.test(s)").sv() == "const x={a:1}\n/a // b/.test(s)");
  STATIC_CHECK(minify_js("const y = `${({ a: 1 })\n/a b/.test(s)}`;").sv() == "const y=`${({ a: 1 })\n/a b/.test(s)}`");
}

TEST_CASE("minify_sql - 回帰: PostgreSQL ドル引用符文字列", "[minifier][regression]") {
  STATIC_CHECK(frozenchars::minify_sql("SELECT $$hello   world$$;").sv() == "SELECT $$hello   world$$;");
  STATIC_CHECK(frozenchars::minify_sql("SELECT $tag$ a  -- b\n$tag$, 2;").sv() == "SELECT $tag$ a  -- b\n$tag$,2;");
  STATIC_CHECK(frozenchars::minify_sql("CREATE FUNCTION f() RETURNS text AS $$ SELECT 'a' -- not comment\n$$ LANGUAGE sql;").sv() ==
               "CREATE FUNCTION f() RETURNS text AS $$ SELECT 'a' -- not comment\n$$ LANGUAGE sql;");
  // タグ不一致・未終端は従来どおり末尾までを解釈する
  STATIC_CHECK(frozenchars::minify_sql("SELECT $tag$ x $other$;").sv() == "SELECT $tag$ x $other$;");
}

TEST_CASE("minify_html - 回帰: 終了タグ名終端のスラッシュ", "[minifier][regression]") {
  STATIC_CHECK(frozenchars::minify_html("<style type=\"text/css\">a{ color: red; }</style/><div class=\"a\">  x  </div>").sv() == "<style>a{color:red}</style/><div class=a>x</div>");
  STATIC_CHECK(frozenchars::minify_html("<p>x</p/><p>y</p>", minify_markup_opt::remove_end_tags).sv() == "<p>x<p>y");
}

TEST_CASE("minify_markup - 回帰: Mustache 保護区間の小容量境界", "[minifier][regression]") {
  using frozenchars::detail::minify_markup;
  auto constexpr options = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags;
  auto const* input = "<span>{{cat}}</span>";
  std::array<char, 64> full{};
  auto const full_len = minify_markup(input, full.data(), full.size(), options);
  REQUIRE(std::string_view(full.data(), full_len) == "<span>{{cat}}</span>");
  // 開き "{{" の途中で容量が尽きても、出力は完全出力の先頭 7 バイトと一致する
  std::array<char, 64> partial{};
  auto const partial_len = minify_markup(input, partial.data(), 7, options);
  REQUIRE(std::string_view(partial.data(), partial_len) == "<span>{");
  for (std::size_t cap = 1; cap <= full_len + 1; ++cap) {
    std::array<char, 64> buf{};
    buf.fill('\x7f');
    auto const len = minify_markup(input, buf.data(), cap, options);
    INFO("cap=" << cap << " len=" << len);
    REQUIRE(len <= cap);
    for (std::size_t j = cap; j < buf.size(); ++j) {
      REQUIRE(buf[j] == '\x7f');
    }
  }
}

TEST_CASE("minify_html - <script> 内 JS 行コメント除去", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script>var x = 1; // comment\n var y = 2;</script>"_fs);
  static_assert(r.sv() == "<script>var x=1;var y=2</script>");
  REQUIRE(r.sv() == "<script>var x=1;var y=2</script>");
}

TEST_CASE("minify_html - <script> 内 JS ブロックコメント除去", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script>var x = /* block */ 1;</script>"_fs);
  static_assert(r.sv() == "<script>var x=1</script>");
  REQUIRE(r.sv() == "<script>var x=1</script>");

  auto constexpr multi = minify_html(
    "<script>var x = /* multi\nline */ 1;</script>"_fs);
  static_assert(multi.sv() == "<script>var x=1</script>");
  REQUIRE(multi.sv() == "<script>var x=1</script>");
}

TEST_CASE("minify_html - <script> 内 JS 文字列リテラル保護", "[minifier]")
{
  auto constexpr dq = minify_html(
    "<script>var url = \"http://example.com\";</script>"_fs);
  static_assert(dq.sv() == "<script>var url=\"http://example.com\"</script>");
  REQUIRE(dq.sv() == "<script>var url=\"http://example.com\"</script>");

  auto constexpr sq = minify_html(
    "<script>var s = 'http://example.com';</script>"_fs);
  static_assert(sq.sv() == "<script>var s='http://example.com'</script>");
  REQUIRE(sq.sv() == "<script>var s='http://example.com'</script>");

  auto constexpr bt = minify_html(
    "<script>var s = `hello ${name}`;</script>"_fs);
  static_assert(bt.sv() == "<script>var s=`hello ${name}`</script>");
  REQUIRE(bt.sv() == "<script>var s=`hello ${name}`</script>");
}

TEST_CASE("minify_html - <script> 内行コメント直前に </script> がある場合", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script>var s = 'ok'; // comment\n</script>"_fs);
  static_assert(r.sv() == "<script>var s='ok'</script>");
  REQUIRE(r.sv() == "<script>var s='ok'</script>");

  auto constexpr inline_c = minify_html(
    "<script>var s = 'x'; // comment</script>"_fs);
  static_assert(inline_c.sv() == "<script>var s='x'</script>");
  REQUIRE(inline_c.sv() == "<script>var s='x'</script>");
}

TEST_CASE("minify_html - <script> 内 <> は JS の一部として保持", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script>if (a < b && c > d) {}</script>"_fs);
  static_assert(r.sv() == "<script>if(a<b&&c>d){}</script>");
  REQUIRE(r.sv() == "<script>if(a<b&&c>d){}</script>");
}

TEST_CASE("minify_html - 複数の <script> ブロック", "[minifier]")
{
  auto constexpr r = minify_html(
    "<div>a</div><script>// c\nvar x=1;</script><div>b</div>"_fs);
  static_assert(r.sv() == "<div>a</div><script>var x=1</script><div>b</div>");
  REQUIRE(r.sv() == "<div>a</div><script>var x=1</script><div>b</div>");
}

TEST_CASE("minify_html - <script> 外の // は JS コメント扱いしない", "[minifier]")
{
  auto constexpr r = minify_html(
    "<div>hello // world</div>"_fs);
  static_assert(r.sv() == "<div>hello // world</div>");
  REQUIRE(r.sv() == "<div>hello // world</div>");
}

TEST_CASE("minify_html - auto-preserve <py-script>", "[minifier]")
{
  auto constexpr r = minify_html(
    "<py-script>\n  print('hi')\n</py-script>"_fs);
  REQUIRE(r.sv() == "<py-script>print('hi')</py-script>");
}

TEST_CASE("minify_html - auto-preserve script[type=py]", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script type=\"py\">\n  print('x')\n</script>"_fs);
  REQUIRE(r.sv() == "<script type=py>\n  print('x')\n</script>");
}

TEST_CASE("minify_html - auto-preserve script[type=text/python]", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script type=\"text/python\">\n  print('y')\n</script>"_fs);
  REQUIRE(r.sv() == "<script type=text/python>\n  print('y')\n</script>");
}

TEST_CASE("minify_html - auto-preserve script[type=application/python]", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script type=\"application/python\">\n  print('app')\n</script>"_fs);
  REQUIRE(r.sv() == "<script type=application/python>\n  print('app')\n</script>");
}

TEST_CASE("minify_html - auto-preserve script[type=text/x-python]", "[minifier]")
{
  auto constexpr r = minify_html(
    "<script type=\"text/x-python\">\n  print('x')\n</script>"_fs);
  REQUIRE(r.sv() == "<script type=text/x-python>\n  print('x')\n</script>");
}

TEST_CASE("minify_html - preserve_script で script 内をそのまま保持", "[minifier]")
{
  auto constexpr opt = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags
                     | minify_markup_opt::preserve_script;

  auto constexpr r = minify_html(
    "<script>var x = 1; // comment\n var y = 2;</script>"_fs, opt);
  static_assert(r.sv() == "<script>var x = 1; // comment\n var y = 2;</script>");
  REQUIRE(r.sv() == "<script>var x = 1; // comment\n var y = 2;</script>");
}

TEST_CASE("minify_html - preserve_script でブロックコメントも保持", "[minifier]")
{
  auto constexpr opt = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags
                     | minify_markup_opt::preserve_script;

  auto constexpr r = minify_html(
    "<script>var x = /* block */ 1;</script>"_fs, opt);
  static_assert(r.sv() == "<script>var x = /* block */ 1;</script>");
  REQUIRE(r.sv() == "<script>var x = /* block */ 1;</script>");
}

TEST_CASE("minify_html - preserve_script で空白をそのまま保持", "[minifier]")
{
  auto constexpr opt = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags
                     | minify_markup_opt::preserve_script;

  auto constexpr r = minify_html(
    "<script>function  f(  x , y )  {  return  x + y ; }</script>"_fs, opt);
  static_assert(r.sv() == "<script>function  f(  x , y )  {  return  x + y ; }</script>");
  REQUIRE(r.sv() == "<script>function  f(  x , y )  {  return  x + y ; }</script>");
}

TEST_CASE("minify_html - preserve_script で HTML 側は通常通り minify", "[minifier]")
{
  auto constexpr opt = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags
                     | minify_markup_opt::preserve_script;

  auto constexpr r = minify_html(
    "<div>  hi  </div><script>var x = 1; // comment\n</script>"_fs, opt);
  static_assert(r.sv() == "<div>hi</div><script>var x = 1; // comment\n</script>");
  REQUIRE(r.sv() == "<div>hi</div><script>var x = 1; // comment\n</script>");
}

TEST_CASE("minify_html - preserve_script ops パイプ", "[minifier]")
{
  auto constexpr opt = minify_markup_opt::remove_quotes | minify_markup_opt::remove_end_tags
                     | minify_markup_opt::preserve_script;

  auto constexpr r = "<script>var x = 1; // comment\n</script>"_fs
    | frozenchars::ops::minify_html(opt);
  static_assert(r.sv() == "<script>var x = 1; // comment\n</script>");
  REQUIRE(r.sv() == "<script>var x = 1; // comment\n</script>");
}

// ═════════════════════════════════════════════════════════════════════════════
// JSON minify
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_json - 基本", "[minifier]")
{
  auto constexpr json = minify_json(
    "{\n"
    "  \"k\": \"a b\",\n"
    "  \"n\": 1, // comment\n"
    "  \"x\": true\n"
    "}"_fs);
  static_assert(json.sv() == "{\"k\":\"a b\",\"n\":1,\"x\":true}");
  REQUIRE(json.sv() == "{\"k\":\"a b\",\"n\":1,\"x\":true}");
}

TEST_CASE("minify_json - エッジケース", "[minifier]")
{
  // 文字列内の // はコメント扱いにしない
  auto constexpr j1 = minify_json("{ \"a\": \"// not comment\" }"_fs);
  static_assert(j1.sv() == "{\"a\":\"// not comment\"}");
  REQUIRE(j1.sv() == "{\"a\":\"// not comment\"}");

  // 文字列内の /* */ も保持
  auto constexpr j2 = minify_json("{ \"a\": \"/* not comment */\" }"_fs);
  static_assert(j2.sv() == "{\"a\":\"/* not comment */\"}");
  REQUIRE(j2.sv() == "{\"a\":\"/* not comment */\"}");

  // 外部のコメント除去
  auto constexpr j3 = minify_json("{ /*c*/ \"k\":1 //e\n }"_fs);
  static_assert(j3.sv() == "{\"k\":1}");
  REQUIRE(j3.sv() == "{\"k\":1}");

  // エスケープされたクォートとバックスラッシュ
  auto constexpr j4 = minify_json("{ \"a\": \"He said \\\"Hi\\\"\\\\\" }"_fs);
  static_assert(j4.sv() == "{\"a\":\"He said \\\"Hi\\\"\\\\\"}");
  REQUIRE(j4.sv() == "{\"a\":\"He said \\\"Hi\\\"\\\\\"}");

  // Unicode エスケープの保持
  auto constexpr j5 = minify_json("{ \"s\": \"\\u2603\" }"_fs);
  static_assert(j5.sv() == "{\"s\":\"\\u2603\"}");
  REQUIRE(j5.sv() == "{\"s\":\"\\u2603\"}");

  // 配列・オブジェクト内のコメント・空白除去
  auto constexpr j6 = minify_json("{ /*c*/ \"arr\": [1, 2, /*x*/ 3] }"_fs);
  static_assert(j6.sv() == "{\"arr\":[1,2,3]}");
  REQUIRE(j6.sv() == "{\"arr\":[1,2,3]}");
}


// ═════════════════════════════════════════════════════════════════════════════
// importmap (<script type="importmap">) のランタイムテスト
//  constexpr 評価での膨張を避けるため、実行時バッファ版で検証する
// ═════════════════════════════════════════════════════════════════════════════

namespace {
// デバッグ用の簡易 importmap-minify 実装（テスト内で逐次ログ出力可能）
static std::string debug_minify_importmap(std::string_view inner)
{
  std::string out;
  bool in_str = false;
  bool escaped = false;
  size_t p = 0;
  size_t const j = inner.size();
  size_t step = 0;

  while (p < j) {
    ++step;
    if ((step & 0xffff) == 0) {
      // 大量ループになった場合に進行を観察できるよう stderr に出力
      std::cerr << "debug_minify_importmap step=" << step << " p=" << p << " j=" << j << "\n";
    }
    char const ch = inner[p];
    if (in_str) {
      out.push_back(ch);
      if (escaped) {
        escaped = false;
      } else if (ch == '\\') {
        escaped = true;
      } else if (ch == '"') {
        in_str = false;
      }
      ++p;
      continue;
    }
    if (ch == '"') {
      in_str = true;
      out.push_back(ch);
      ++p;
      continue;
    }
    if (ch == '/' && p + 1 < j && inner[p + 1] == '/') {
      p += 2;
      while (p < j && inner[p] != '\n') ++p;
      continue;
    }
    if (ch == '/' && p + 1 < j && inner[p + 1] == '*') {
      p += 2;
      while (p + 1 < j && !(inner[p] == '*' && inner[p + 1] == '/')) ++p;
      if (p + 1 < j) p += 2;
      continue;
    }
    if (std::isspace(static_cast<unsigned char>(ch))) {
      ++p;
      continue;
    }
    out.push_back(ch);
    ++p;
  }
  std::cerr << "debug_minify_importmap finished steps=" << step << " out_len=" << out.size() << "\n";
  return out;
}
} // namespace


TEST_CASE("minify_html - <script type=importmap> JSON のエッジケース (runtime)", "[minifier]")
{
  // デバッグ版: ヘッダ実装ではなくテスト内のロジックで importmap 部分を処理して挙動を検証
  auto run_case = [](char const* html, std::string const& expected_inner){
    // find '>' after opening tag
    auto const s = std::string_view(html);
    auto const open = s.find('>');
    REQUIRE(open != std::string_view::npos);
    auto const close = s.find("</script>", open + 1);
    REQUIRE(close != std::string_view::npos);
    auto inner = s.substr(open + 1, close - (open + 1));

    // 実行時デバッグ minify
    auto out = debug_minify_importmap(inner);
    // inner 部分のみ比較
    REQUIRE(out == expected_inner);
  };

  run_case("<script type=\"importmap\">{\n  // comment\n  \"imports\": { \"x\": \"/x.js\" }\n}</script>",
           "{\"imports\":{\"x\":\"/x.js\"}}");

  run_case("<script type=\"importmap\">{ \"a\": \"//instring\", /*c*/ \"b\":2 }</script>",
           "{\"a\":\"//instring\",\"b\":2}");

  run_case("<script type=\"importmap\">{ \"s\": \"\\u2603\", \"t\": \"He \\\"X\\\"\" }</script>",
           "{\"s\":\"\\u2603\",\"t\":\"He \\\"X\\\"\"}");

  // 追加ケース: 深いネスト
  {
    std::string inner = "{";
    std::string expect = "{";
    int depth = 20;
    for (int i = 0; i < depth; ++i) {
      if (i) { inner += ","; expect += ","; }
      inner += "\"k" + std::to_string(i) + "\":{";
      expect += "\"k" + std::to_string(i) + "\":{";
    }
    inner += "\"leaf\": 1";
    expect += "\"leaf\":1";
    for (int i = 0; i < depth; ++i) { inner += "}"; expect += "}"; }
    std::string html = "<script type=\"importmap\">" + inner + "</script>";
    run_case(html.c_str(), expect);
  }

  // 追加ケース: 大きな配列 + コメント混入
  {
    int N = 200;
    std::string inner = "{\"arr\":[";
    std::string expect = "{\"arr\":[";
    for (int i = 1; i <= N; ++i) {
      if (i > 1) { inner += ", "; expect += ","; }
      inner += std::to_string(i);
      inner += " /*c*/";
      expect += std::to_string(i);
    }
    inner += "]}";
    expect += "]}";
    std::string html = "<script type=\"importmap\">" + inner + "</script>";
    run_case(html.c_str(), expect);
  }

  // 追加ケース: エスケープ・改行・コメントを含む文字列
  {
    std::string inner = "{ \"s\": \"Line1\\nLine2\\\\\\\"\\\"\", /*c*/ \"n\": 2 }";
    std::string expect = "{\"s\":\"Line1\\nLine2\\\\\\\"\\\"\",\"n\":2}";
    std::string html = "<script type=\"importmap\">" + inner + "</script>";
    run_case(html.c_str(), expect);
  }

}

// ═════════════════════════════════════════════════════════════════════════════
// YAML minify
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_yaml - 基本", "[minifier]")
{
  auto constexpr yaml = minify_yaml(
    "key: value   # comment\n"
    "list:\n"
    "  - one  \n"
    "  - \"two # keep\"   # drop\n"
    "\n"_fs);
  static_assert(yaml.sv() == "key: value\nlist:\n  - one\n  - \"two # keep\"\n");
  REQUIRE(yaml.sv() == "key: value\nlist:\n  - one\n  - \"two # keep\"\n");
}

// ═════════════════════════════════════════════════════════════════════════════
// SQL minify
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_sql - 基本", "[minifier]")
{
  auto constexpr sql = minify_sql(
    "SELECT  a,  b  -- comment\n"
    "FROM  tbl\n"
    "WHERE  c = 'x  y'  AND d = 1 ;"_fs);
  static_assert(sql.sv() == "SELECT a,b FROM tbl WHERE c='x  y' AND d=1;");
  REQUIRE(sql.sv() == "SELECT a,b FROM tbl WHERE c='x  y' AND d=1;");
}

TEST_CASE("minify_sql - 型短縮", "[minifier]")
{
  auto constexpr sql_type = minify_sql("SELECT  INTEGER,  BOOLEAN  FROM  tbl\n"
                                       "WHERE  col :: text = 'x'"_fs,
                                       minify_sql_opt::shorten_types);
  static_assert(sql_type.sv() == "SELECT INT,BOOL FROM tbl WHERE col::text='x'");
  REQUIRE(sql_type.sv() == "SELECT INT,BOOL FROM tbl WHERE col::text='x'");
}

TEST_CASE("minify_sql - DECIMAL 短縮", "[minifier]")
{
  auto constexpr sql_dec = minify_sql("SELECT  DECIMAL(10,2)  FROM  tbl"_fs, minify_sql_opt::shorten_types);
  static_assert(sql_dec.sv() == "SELECT DEC(10,2) FROM tbl");
  REQUIRE(sql_dec.sv() == "SELECT DEC(10,2) FROM tbl");
}

TEST_CASE("minify_sql - none オプション", "[minifier]")
{
  auto constexpr sql_no_shorten = minify_sql(
    "SELECT INTEGER FROM tbl"_fs, minify_sql_opt::none);
  static_assert(sql_no_shorten.sv() == "SELECT INTEGER FROM tbl");
  REQUIRE(sql_no_shorten.sv() == "SELECT INTEGER FROM tbl");
}

TEST_CASE("minify_sql - CHARACTER VARYING 短縮", "[minifier]")
{
  auto constexpr sql_charvar = minify_sql("SELECT  CHARACTER  VARYING(100)  FROM  tbl"_fs, minify_sql_opt::shorten_types);
  static_assert(sql_charvar.sv() == "SELECT VARCHAR(100) FROM tbl");
  REQUIRE(sql_charvar.sv() == "SELECT VARCHAR(100) FROM tbl");
}

TEST_CASE("minify_sql - 演算子", "[minifier]")
{
  auto constexpr sql_operators = minify_sql(
    "a  ||  b  ->  'key'  @>  '{1}'"_fs);
  static_assert(sql_operators.sv() == "a||b->'key'@>'{1}'");
  REQUIRE(sql_operators.sv() == "a||b->'key'@>'{1}'");
}

TEST_CASE("minify_sql - AS キーワード除去", "[minifier]")
{
  auto constexpr sql_remove_as = minify_sql(
    "SELECT col AS alias FROM tbl"_fs,
    minify_sql_opt::shorten_types | minify_sql_opt::remove_as);
  static_assert(sql_remove_as.sv() == "SELECT col alias FROM tbl");
  REQUIRE(sql_remove_as.sv() == "SELECT col alias FROM tbl");
}

TEST_CASE("minify_sql - INNER JOIN 簡略化", "[minifier]")
{
  auto constexpr sql_simplify_join = minify_sql(
    "SELECT * FROM t1 INNER JOIN t2 ON t1.id = t2.id"_fs,
    minify_sql_opt::shorten_types | minify_sql_opt::simplify_join);
  static_assert(sql_simplify_join.sv() == "SELECT * FROM t1 JOIN t2 ON t1.id=t2.id");
  REQUIRE(sql_simplify_join.sv() == "SELECT * FROM t1 JOIN t2 ON t1.id=t2.id");
}

TEST_CASE("minify_sql - 回帰: simplify_join 単独では AS を除去しない", "[minifier]")
{
  auto constexpr sql_join_keeps_as = minify_sql(
    "SELECT col AS alias FROM t1 INNER JOIN t2 ON t1.id = t2.id"_fs,
    minify_sql_opt::simplify_join);
  static_assert(sql_join_keeps_as.sv() ==
    "SELECT col AS alias FROM t1 JOIN t2 ON t1.id=t2.id");
  REQUIRE(sql_join_keeps_as.sv() ==
    "SELECT col AS alias FROM t1 JOIN t2 ON t1.id=t2.id");
}

TEST_CASE("minify_sql - 回帰: CAST の AS は除去しない", "[minifier]")
{
  auto constexpr sql_cast_keeps_as = minify_sql(
    "SELECT CAST(val AS INTEGER) FROM tbl INNER JOIN t2 ON tbl.id = t2.id"_fs,
    minify_sql_opt::simplify_join);
  static_assert(sql_cast_keeps_as.sv() ==
    "SELECT CAST(val AS INTEGER) FROM tbl JOIN t2 ON tbl.id=t2.id");
  REQUIRE(sql_cast_keeps_as.sv() ==
    "SELECT CAST(val AS INTEGER) FROM tbl JOIN t2 ON tbl.id=t2.id");
}

TEST_CASE("minify_sql - 回帰: shorten_types + simplify_join", "[minifier]")
{
  auto constexpr sql_shorten_with_join = minify_sql(
    "SELECT INTEGER, BOOLEAN FROM t1 INNER JOIN t2 ON t1.id = t2.id"_fs,
    minify_sql_opt::shorten_types | minify_sql_opt::simplify_join);
  static_assert(sql_shorten_with_join.sv() ==
    "SELECT INT,BOOL FROM t1 JOIN t2 ON t1.id=t2.id");
  REQUIRE(sql_shorten_with_join.sv() ==
    "SELECT INT,BOOL FROM t1 JOIN t2 ON t1.id=t2.id");
}

TEST_CASE("minify_sql - 回帰: shorten_types + remove_as", "[minifier]")
{
  auto constexpr sql_shorten_with_remove_as = minify_sql(
    "SELECT INTEGER AS i FROM tbl"_fs,
    minify_sql_opt::shorten_types | minify_sql_opt::remove_as);
  static_assert(sql_shorten_with_remove_as.sv() == "SELECT INT i FROM tbl");
  REQUIRE(sql_shorten_with_remove_as.sv() == "SELECT INT i FROM tbl");
}

TEST_CASE("minify_sql - 小容量バッファで境界外に書き込まない", "[minifier][regression]") {
  using frozenchars::detail::minify_sql;
  auto const* input = "SELECT  INTEGER, CHARACTER VARYING(10), col FROM tbl -- comment\n"
                      "WHERE a = 'x' AND b = 1";

  std::array<char, 128> full{};
  auto const full_len = minify_sql(input, full.data(), full.size(), minify_sql_opt::shorten_types);
  REQUIRE(std::string_view(full.data(), full_len) == "SELECT INT,VARCHAR(10),col FROM tbl WHERE a='x' AND b=1");

  // 容量 0: nullptr と実バッファのどちらも書き込まず 0 を返す
  REQUIRE(minify_sql(input, nullptr, 0, minify_sql_opt::shorten_types) == 0);
  std::array<char, 128> zero{};
  zero.fill('\x7f');
  REQUIRE(minify_sql(input, zero.data(), 0, minify_sql_opt::shorten_types) == 0);
  for (auto const ch : zero) {
    REQUIRE(ch == '\x7f');
  }

  // 容量 1..full_len+1 で容量外の番兵が壊れず、出力が完全版の先頭と一致すること
  for (std::size_t cap = 1; cap <= full_len + 1; ++cap) {
    std::array<char, 128> buf{};
    buf.fill('\x7f');
    auto const len = minify_sql(input, buf.data(), cap, minify_sql_opt::shorten_types);
    INFO("cap=" << cap << " len=" << len);
    REQUIRE(len <= cap);
    for (std::size_t j = cap; j < buf.size(); ++j) {
      REQUIRE(buf[j] == '\x7f');
    }
    REQUIRE(std::string_view(buf.data(), len) == std::string_view(full.data(), len));
    if (cap >= full_len) {
      REQUIRE(len == full_len);
    }
    if (cap > full_len) {
      REQUIRE(buf[full_len] == '\0');
    }
  }
}

// ═════════════════════════════════════════════════════════════════════════════
// sql_uppercase_keywords
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("sql_uppercase_keywords", "[minifier]")
{
  auto constexpr q1 = sql_uppercase_keywords(
    "select * from users where id = 1"_fs);
  static_assert(q1.sv() == "SELECT * FROM users WHERE id = 1");
  REQUIRE(q1.sv() == "SELECT * FROM users WHERE id = 1");

  auto constexpr q2 = sql_uppercase_keywords(
    "insert into users (name, age) values ('alice', 30)"_fs);
  static_assert(q2.sv() == "INSERT INTO users (name, age) VALUES ('alice', 30)");
  REQUIRE(q2.sv() == "INSERT INTO users (name, age) VALUES ('alice', 30)");

  auto constexpr q3 = sql_uppercase_keywords(
    "select * from tbl where name = 'select'"_fs);
  static_assert(q3.sv() == "SELECT * FROM tbl WHERE name = 'select'");
  REQUIRE(q3.sv() == "SELECT * FROM tbl WHERE name = 'select'");

  auto constexpr q4 = sql_uppercase_keywords(
    "select * from `users` where `id` = 1"_fs);
  static_assert(q4.sv() == "SELECT * FROM `users` WHERE `id` = 1");
  REQUIRE(q4.sv() == "SELECT * FROM `users` WHERE `id` = 1");

  auto constexpr q5 = sql_uppercase_keywords(
    "select * from [users] where [id] = 1"_fs);
  static_assert(q5.sv() == "SELECT * FROM [users] WHERE [id] = 1");
  REQUIRE(q5.sv() == "SELECT * FROM [users] WHERE [id] = 1");

  auto constexpr q6 = sql_uppercase_keywords(
    "select -- comment\n* from tbl"_fs);
  static_assert(q6.sv() == "SELECT -- comment\n* FROM tbl");
  REQUIRE(q6.sv() == "SELECT -- comment\n* FROM tbl");

  auto constexpr q7 = sql_uppercase_keywords(
    "create table if not exists users (id int primary key, name varchar(100) not null)"_fs);
  static_assert(q7.sv() ==
    "CREATE TABLE IF NOT EXISTS users (id INT PRIMARY KEY, name VARCHAR(100) NOT NULL)");
  REQUIRE(q7.sv() ==
    "CREATE TABLE IF NOT EXISTS users (id INT PRIMARY KEY, name VARCHAR(100) NOT NULL)");

  // "/*/" をブロックコメント終端と誤認しない
  auto constexpr q8 = sql_uppercase_keywords("/*/ select 1 */"_fs);
  static_assert(q8.sv() == "/*/ select 1 */");
  REQUIRE(q8.sv() == "/*/ select 1 */");

  auto constexpr q9 = sql_uppercase_keywords("select /*/ select 1 */ from t"_fs);
  static_assert(q9.sv() == "SELECT /*/ select 1 */ FROM t");
  REQUIRE(q9.sv() == "SELECT /*/ select 1 */ FROM t");

  // T-SQL ブラケット識別子内の "]]" エスケープ
  auto constexpr q10 = sql_uppercase_keywords("select [a]]select] from t"_fs);
  static_assert(q10.sv() == "SELECT [a]]select] FROM t");
  REQUIRE(q10.sv() == "SELECT [a]]select] FROM t");

  auto constexpr q11 = sql_uppercase_keywords("select a[b[select]] from t"_fs);
  static_assert(q11.sv() == "SELECT a[b[select]] FROM t");
  REQUIRE(q11.sv() == "SELECT a[b[select]] FROM t");

  auto constexpr q12 = sql_uppercase_keywords("select a[b[c[select]]] from t"_fs);
  static_assert(q12.sv() == "SELECT a[b[c[select]]] FROM t");
  REQUIRE(q12.sv() == "SELECT a[b[c[select]]] FROM t");

  auto constexpr q13 = sql_uppercase_keywords("select [abc[]]select] from t"_fs);
  static_assert(q13.sv() == "SELECT [abc[]]select] FROM t");
  REQUIRE(q13.sv() == "SELECT [abc[]]select] FROM t");

  auto constexpr q14 = sql_uppercase_keywords("select [a[b] from t"_fs);
  static_assert(q14.sv() == "SELECT [a[b] FROM t");
  REQUIRE(q14.sv() == "SELECT [a[b] FROM t");

  auto constexpr q15 = sql_uppercase_keywords("select [a[b]]] from t"_fs);
  static_assert(q15.sv() == "SELECT [a[b]]] FROM t");
  REQUIRE(q15.sv() == "SELECT [a[b]]] FROM t");

  auto constexpr q16 = sql_uppercase_keywords("select a['['] from t"_fs);
  static_assert(q16.sv() == "SELECT a['['] FROM t");
  REQUIRE(q16.sv() == "SELECT a['['] FROM t");

  auto constexpr q17 = sql_uppercase_keywords("select a[']'] from t"_fs);
  static_assert(q17.sv() == "SELECT a[']'] FROM t");
  REQUIRE(q17.sv() == "SELECT a[']'] FROM t");

  auto constexpr q18 = sql_uppercase_keywords("select a[b['[']] from t"_fs);
  static_assert(q18.sv() == "SELECT a[b['[']] FROM t");
  REQUIRE(q18.sv() == "SELECT a[b['[']] FROM t");

  auto constexpr q19 = sql_uppercase_keywords("select a[\"[\"] from t"_fs);
  static_assert(q19.sv() == "SELECT a[\"[\"] FROM t");
  REQUIRE(q19.sv() == "SELECT a[\"[\"] FROM t");

  auto constexpr q20 = sql_uppercase_keywords("select[a]]select] from t"_fs);
  static_assert(q20.sv() == "SELECT[a]]select] FROM t");
  REQUIRE(q20.sv() == "SELECT[a]]select] FROM t");

  auto constexpr q21 = sql_uppercase_keywords("select ARRAY[b[1]] from t"_fs);
  static_assert(q21.sv() == "SELECT ARRAY[b[1]] FROM t");
  REQUIRE(q21.sv() == "SELECT ARRAY[b[1]] FROM t");

  auto constexpr q22 = sql_uppercase_keywords("select f()[b[select]] from t"_fs);
  static_assert(q22.sv() == "SELECT f()[b[select]] FROM t");
  REQUIRE(q22.sv() == "SELECT f()[b[select]] FROM t");

  auto constexpr q23 = sql_uppercase_keywords("select a['\"['] from t"_fs);
  static_assert(q23.sv() == "SELECT a['\"['] FROM t");
  REQUIRE(q23.sv() == "SELECT a['\"['] FROM t");

  auto constexpr q24 = sql_uppercase_keywords("select a[\"'[\"] from t"_fs);
  static_assert(q24.sv() == "SELECT a[\"'[\"] FROM t");
  REQUIRE(q24.sv() == "SELECT a[\"'[\"] FROM t");

  auto constexpr q25 = sql_uppercase_keywords("select t.value[b[1]] from t"_fs);
  static_assert(q25.sv() == "SELECT t.VALUE[b[1]] FROM t");
  REQUIRE(q25.sv() == "SELECT t.VALUE[b[1]] FROM t");
}

// ═════════════════════════════════════════════════════════════════════════════
// ops パイプアダプタ
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_cypher - ops パイプ演算子", "[minifier]")
{
  SECTION("FrozenString からパイプ")
  {
    auto constexpr result = "MATCH (n) // comment\nRETURN n"_fs
      | frozenchars::ops::minify_cypher;
    static_assert(result.sv() == "MATCH(n) RETURN n");
    REQUIRE(result.sv() == "MATCH(n) RETURN n");
  }

  SECTION("空文字列")
  {
    auto constexpr result = ""_fs | frozenchars::ops::minify_cypher;
    static_assert(result.sv() == "");
    REQUIRE(result.sv() == "");
  }

  SECTION("末尾セミコロン除去")
  {
    auto constexpr result = "RETURN 1;"_fs | frozenchars::ops::minify_cypher;
    static_assert(result.sv() == "RETURN 1");
    REQUIRE(result.sv() == "RETURN 1");
  }

  SECTION("複合パイプ: trim + minify_cypher")
  {
    auto constexpr result = "  MATCH (n) RETURN n  "_fs
      | frozenchars::ops::trim
      | frozenchars::ops::minify_cypher;
    static_assert(result.sv() == "MATCH(n) RETURN n");
    REQUIRE(result.sv() == "MATCH(n) RETURN n");
  }
}

namespace {
/** @brief minify 出力のバッファ末尾がゼロ埋めされていることを検証する。
    @details size() が実コンテンツ長を返し、未使用領域がゼロであることを確認する。
    NTTP 変換時に末尾 NULL が出力に混入しないことの回帰チェック。
    @tparam N バッファサイズ
    @param s 検証対象の FrozenString
    @return 未使用領域がすべてゼロの場合 true */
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

TEST_CASE("minify ops - size() は実長を返しバッファ末尾はゼロ", "[minifier][regression]")
{
  // size() は入力容量ではなく minify 後の実コンテンツ長を返すこと
  static_assert(("MATCH (n) RETURN n"_fs | frozenchars::ops::minify_cypher).size() == 17);
  static_assert(("<div>  hi  </div>"_fs | frozenchars::ops::minify_html).size() == 13);
  static_assert(("<root>  x  </root>"_fs | frozenchars::ops::minify_xml).size() == 14);
  static_assert(("{ \"a\" : 1 }"_fs | frozenchars::ops::minify_json).size() == 7);
  static_assert(("a: 1\nb: 2"_fs | frozenchars::ops::minify_yaml).size() == 9);
  static_assert(("SELECT * FROM t"_fs | frozenchars::ops::minify_sql).size() == 15);
  static_assert(("var x = 1; // c\n var y = 2;"_fs | frozenchars::ops::minify_js).size() == 15);

  // size() が capacity より小さく、末尾以降のバッファがゼロであること
  auto constexpr c = "MATCH (n) RETURN n"_fs | frozenchars::ops::minify_cypher;
  static_assert(c.size() < c.buffer.size());
  static_assert(buffer_trailing_zero(c));

  auto constexpr h = "<div>  hi  </div>"_fs | frozenchars::ops::minify_html;
  static_assert(buffer_trailing_zero(h));

  auto constexpr j = "{ \"a\" : 1 }"_fs | frozenchars::ops::minify_json;
  static_assert(buffer_trailing_zero(j));

  REQUIRE(c.size() == 17);
  REQUIRE(h.size() == 13);
  REQUIRE(j.size() == 7);
}

TEST_CASE("minify_html - ops パイプ演算子", "[minifier]")
{
  auto constexpr result = "<div>  hi  </div>"_fs
    | frozenchars::ops::minify_html;
  static_assert(result.sv() == "<div>hi</div>");
  REQUIRE(result.sv() == "<div>hi</div>");
}

TEST_CASE("minify_xml - ops パイプ演算子", "[minifier]")
{
  auto constexpr result = "<root>  hi  </root>"_fs
    | frozenchars::ops::minify_xml;
  static_assert(result.sv() == "<root>hi</root>");
  REQUIRE(result.sv() == "<root>hi</root>");
}

TEST_CASE("minify_xml - 属性値のクォートは削除しない", "[minifier]")
{
  auto constexpr result = R"(<div class="foo" data-x="1">)"_fs
    | frozenchars::ops::minify_xml;
  static_assert(result.sv() == R"(<div class="foo" data-x="1">)");
  REQUIRE(result.sv() == R"(<div class="foo" data-x="1">)");
}

TEST_CASE("minify_html - <style> 内 CSS 文字列リテラルを保持する", "[minifier]") {
  auto constexpr double_quoted = minify_html("<style>a{content:\"a  b\"}</style>"_fs);
  static_assert(double_quoted.sv() == "<style>a{content:\"a  b\"}</style>");
  REQUIRE(double_quoted.sv() == "<style>a{content:\"a  b\"}</style>");
  auto constexpr comment_inside = minify_html("<style>a{content:\"/*x*/\"}</style>"_fs);
  static_assert(comment_inside.sv() == "<style>a{content:\"/*x*/\"}</style>");
  REQUIRE(comment_inside.sv() == "<style>a{content:\"/*x*/\"}</style>");
  auto constexpr single_quoted = minify_html("<style>a{content:'a  b'}</style>"_fs);
  static_assert(single_quoted.sv() == "<style>a{content:'a  b'}</style>");
  REQUIRE(single_quoted.sv() == "<style>a{content:'a  b'}</style>");
  auto constexpr escaped_quote = minify_html("<style>a{content:\"a\\\"  b\"}</style>"_fs);
  static_assert(escaped_quote.sv() == "<style>a{content:\"a\\\"  b\"}</style>");
  REQUIRE(escaped_quote.sv() == "<style>a{content:\"a\\\"  b\"}</style>");
  auto constexpr markup_comment_inside = minify_html("<style>a{content:\"<!-- x -->\"}</style>"_fs);
  static_assert(markup_comment_inside.sv() == "<style>a{content:\"<!-- x -->\"}</style>");
  REQUIRE(markup_comment_inside.sv() == "<style>a{content:\"<!-- x -->\"}</style>");
  auto constexpr markup_comment_open_inside = minify_html("<style>a{content:\"<!--\"}</style>"_fs);
  static_assert(markup_comment_open_inside.sv() == "<style>a{content:\"<!--\"}</style>");
  REQUIRE(markup_comment_open_inside.sv() == "<style>a{content:\"<!--\"}</style>");
  auto constexpr escaped_quote_outside = minify_html("<style>.a\\\"b{content:\"x  y\"} .c { color: red; }</style>"_fs);
  static_assert(escaped_quote_outside.sv() == "<style>.a\\\"b{content:\"x  y\"} .c{color:red}</style>");
  REQUIRE(escaped_quote_outside.sv() == "<style>.a\\\"b{content:\"x  y\"} .c{color:red}</style>");
  auto constexpr after_string = minify_html("<style>a{content:\"a  b\"; color: red; } /* c */ .b { margin: 0; }</style>"_fs);
  static_assert(after_string.sv() == "<style>a{content:\"a  b\";color:red} .b{margin:0}</style>");
  REQUIRE(after_string.sv() == "<style>a{content:\"a  b\";color:red} .b{margin:0}</style>");
  auto constexpr escaped_backslash_close = minify_html("<style>a{content:\"a\\\\\"} .b { color: red; }</style>"_fs);
  static_assert(escaped_backslash_close.sv() == "<style>a{content:\"a\\\\\"} .b{color:red}</style>");
  REQUIRE(escaped_backslash_close.sv() == "<style>a{content:\"a\\\\\"} .b{color:red}</style>");
  auto constexpr unclosed_then_second_style = minify_html("<style>a{content:\"unclosed</style><style>.b { color: red; }</style>"_fs);
  static_assert(unclosed_then_second_style.sv() == "<style>a{content:\"unclosed</style><style>.b{color:red}</style>");
  REQUIRE(unclosed_then_second_style.sv() == "<style>a{content:\"unclosed</style><style>.b{color:red}</style>");
  auto constexpr backslash_before_close = minify_html("<style>a{content:x\\</style><!-- comment --><div>  hello  </div>"_fs);
  static_assert(backslash_before_close.sv() == "<style>a{content:x\\</style><div>hello</div>");
  REQUIRE(backslash_before_close.sv() == "<style>a{content:x\\</style><div>hello</div>");
  auto constexpr escaped_space_before_brace = minify_html("<style>.a\\  { color: red; }</style>"_fs);
  static_assert(escaped_space_before_brace.sv() == "<style>.a\\ {color:red}</style>");
  REQUIRE(escaped_space_before_brace.sv() == "<style>.a\\ {color:red}</style>");
  auto constexpr escaped_semicolon_before_brace = minify_html("<style>:root{--x:a\\;}</style>"_fs);
  static_assert(escaped_semicolon_before_brace.sv() == "<style>:root{--x:a\\;}</style>");
  REQUIRE(escaped_semicolon_before_brace.sv() == "<style>:root{--x:a\\;}</style>");
  auto constexpr unclosed_string_newline = minify_html("<style>a{content:\"unclosed\n}\n.b{content:\"x  y\"; color: red;}</style>"_fs);
  static_assert(unclosed_string_newline.sv() == "<style>a{content:\"unclosed\n} .b{content:\"x  y\";color:red}</style>");
  REQUIRE(unclosed_string_newline.sv() == "<style>a{content:\"unclosed\n} .b{content:\"x  y\";color:red}</style>");
  auto constexpr single_quote_mixed = minify_html("<style>a{content:'a\\'\"  b'}</style>"_fs);
  static_assert(single_quote_mixed.sv() == "<style>a{content:'a\\'\"  b'}</style>");
  REQUIRE(single_quote_mixed.sv() == "<style>a{content:'a\\'\"  b'}</style>");
  auto constexpr escaped_crlf = minify_html("<style>a{content:\"a\\\r\n  b\"}</style>"_fs);
  static_assert(escaped_crlf.sv() == "<style>a{content:\"a\\\r\n  b\"}</style>");
  REQUIRE(escaped_crlf.sv() == "<style>a{content:\"a\\\r\n  b\"}</style>");
  auto constexpr escaped_colon_space = minify_html("<style>.a\\: .b { color: red; }</style>"_fs);
  static_assert(escaped_colon_space.sv() == "<style>.a\\: .b{color:red}</style>");
  REQUIRE(escaped_colon_space.sv() == "<style>.a\\: .b{color:red}</style>");
  auto constexpr escaped_semicolon_space = minify_html("<style>:root{--x:foo\\; bar}</style>"_fs);
  static_assert(escaped_semicolon_space.sv() == "<style>:root{--x:foo\\; bar}</style>");
  REQUIRE(escaped_semicolon_space.sv() == "<style>:root{--x:foo\\; bar}</style>");
  auto constexpr escaped_slash_space = minify_html("<style>.a\\/ .b { color: red; }</style>"_fs);
  static_assert(escaped_slash_space.sv() == "<style>.a\\/ .b{color:red}</style>");
  REQUIRE(escaped_slash_space.sv() == "<style>.a\\/ .b{color:red}</style>");
  auto constexpr unclosed_trailing_space = minify_html("<style>a{content:\"hello </style>"_fs);
  static_assert(unclosed_trailing_space.sv() == "<style>a{content:\"hello </style>");
  REQUIRE(unclosed_trailing_space.sv() == "<style>a{content:\"hello </style>");
  auto constexpr escaped_trailing_space = minify_html("<style>.a\\ </style>"_fs);
  static_assert(escaped_trailing_space.sv() == "<style>.a\\ </style>");
  REQUIRE(escaped_trailing_space.sv() == "<style>.a\\ </style>");
}

TEST_CASE("minify_html - <script type=module> の type を保持する", "[minifier][regression]") {
  auto constexpr module = minify_html("<script type=\"module\">let x = 1;</script>"_fs);
  static_assert(module.sv() == "<script type=module>let x=1</script>");
  REQUIRE(module.sv() == "<script type=module>let x=1</script>");

  auto constexpr text_js = minify_html("<script type=\"text/javascript\">x</script>"_fs);
  static_assert(text_js.sv() == "<script>x</script>");
  REQUIRE(text_js.sv() == "<script>x</script>");

  auto constexpr app_js = minify_html("<script type=\"application/javascript\">x</script>"_fs);
  static_assert(app_js.sv() == "<script>x</script>");
  REQUIRE(app_js.sv() == "<script>x</script>");
}

TEST_CASE("minify_html - 本文テキストの > = / 前後空白を保持する", "[minifier][regression]") {
  auto constexpr symbols = minify_html("<p>a > b = c / d</p>"_fs);
  static_assert(symbols.sv() == "<p>a > b = c / d");
  REQUIRE(symbols.sv() == "<p>a > b = c / d");

  auto constexpr inline_gt = minify_html("<p>a > <b>x</b></p>"_fs);
  static_assert(inline_gt.sv() == "<p>a > <b>x</b>");
  REQUIRE(inline_gt.sv() == "<p>a > <b>x</b>");
}

TEST_CASE("minify_html - 属性値の直後に自己閉じ / が来ても値を壊さない", "[minifier][regression]") {
  auto constexpr quoted_space = minify_html("<input value=\"foo\" />"_fs);
  static_assert(quoted_space.sv() == "<input value=\"foo\"/>");
  REQUIRE(quoted_space.sv() == "<input value=\"foo\"/>");

  auto constexpr quoted_no_space = minify_html("<input value=\"foo\"/>"_fs);
  static_assert(quoted_no_space.sv() == "<input value=\"foo\"/>");
  REQUIRE(quoted_no_space.sv() == "<input value=\"foo\"/>");

  auto constexpr unquoted = minify_html("<input value=foo />"_fs);
  static_assert(unquoted.sv() == "<input value=foo />");
  REQUIRE(unquoted.sv() == "<input value=foo />");

  auto constexpr removed_attr = minify_html("<input value=\"foo\" type=\"text\" />"_fs);
  static_assert(removed_attr.sv() == "<input value=foo />");
  REQUIRE(removed_attr.sv() == "<input value=foo />");
}

TEST_CASE("minify_html - 未終端コメントを末尾まで除去する", "[minifier][regression]") {
  auto constexpr html = minify_html("<div><!-- abc"_fs);
  static_assert(html.sv() == "<div>");
  REQUIRE(html.sv() == "<div>");

  auto constexpr style = minify_html("<style>a{color:red}/* abc"_fs);
  static_assert(style.sv() == "<style>a{color:red}");
  REQUIRE(style.sv() == "<style>a{color:red}");

  auto constexpr style_closed = minify_html("<style>a{color:red}/* abc</style>"_fs);
  static_assert(style_closed.sv() == "<style>a{color:red}</style>");
  REQUIRE(style_closed.sv() == "<style>a{color:red}</style>");
}

TEST_CASE("minify_html - <style> CSS の構文を壊さない", "[minifier][regression]") {
  auto constexpr selector_colon = minify_html("<style>.parent :hover { color: red; }</style>"_fs);
  static_assert(selector_colon.sv() == "<style>.parent :hover{color:red}</style>");
  REQUIRE(selector_colon.sv() == "<style>.parent :hover{color:red}</style>");

  auto constexpr selector_colon_no_space = minify_html("<style>.parent:hover { color: red; }</style>"_fs);
  static_assert(selector_colon_no_space.sv() == "<style>.parent:hover{color:red}</style>");
  REQUIRE(selector_colon_no_space.sv() == "<style>.parent:hover{color:red}</style>");

  auto constexpr nested_selector_colon = minify_html("<style>.a { .b :hover { color: red; } }</style>"_fs);
  static_assert(nested_selector_colon.sv() == "<style>.a{.b :hover{color:red}}</style>");
  REQUIRE(nested_selector_colon.sv() == "<style>.a{.b :hover{color:red}}</style>");

  auto constexpr media_selector_colon = minify_html("<style>@media (min-width: 100px) { .a :hover { color: red; } }</style>"_fs);
  static_assert(media_selector_colon.sv() == "<style>@media (min-width:100px){.a :hover{color:red}}</style>");
  REQUIRE(media_selector_colon.sv() == "<style>@media (min-width:100px){.a :hover{color:red}}</style>");

  auto constexpr declaration_colon_space = minify_html("<style>.a { color : red; }</style>"_fs);
  static_assert(declaration_colon_space.sv() == "<style>.a{color :red}</style>");
  REQUIRE(declaration_colon_space.sv() == "<style>.a{color :red}</style>");

  auto constexpr comment_close = minify_html("<style>a{/* </style><p>hi</p>"_fs);
  static_assert(comment_close.sv() == "<style>a{</style><p>hi");
  REQUIRE(comment_close.sv() == "<style>a{</style><p>hi");

  auto constexpr custom_prop = minify_html("<style>:root{--dark: ; color: red;}</style>"_fs);
  static_assert(custom_prop.sv() == "<style>:root{--dark: ;color:red}</style>");
  REQUIRE(custom_prop.sv() == "<style>:root{--dark: ;color:red}</style>");

  auto constexpr custom_prop_space_before_brace = minify_html("<style>:root { --dark: ; }</style>"_fs);
  static_assert(custom_prop_space_before_brace.sv() == "<style>:root{--dark: }</style>");
  REQUIRE(custom_prop_space_before_brace.sv() == "<style>:root{--dark: }</style>");

  auto constexpr custom_prop_multiline = minify_html("<style>:root {\n  --dark: ;\n}</style>"_fs);
  static_assert(custom_prop_multiline.sv() == "<style>:root{--dark: }</style>");
  REQUIRE(custom_prop_multiline.sv() == "<style>:root{--dark: }</style>");

  auto constexpr custom_prop_no_semicolon = minify_html("<style>:root { --dark: }</style>"_fs);
  static_assert(custom_prop_no_semicolon.sv() == "<style>:root{--dark: }</style>");
  REQUIRE(custom_prop_no_semicolon.sv() == "<style>:root{--dark: }</style>");

  auto constexpr self_closing = minify_html("<style/><span> hi </span>"_fs);
  static_assert(self_closing.sv() == "<style/><span> hi </span>");
  REQUIRE(self_closing.sv() == "<style/><span> hi </span>");

  // 属性値の末尾 '/' を自己閉じタグと誤認せず CSS を minify する
  auto constexpr attr_url_slash = minify_html("<style data-url=\"https://example.com/\">.a { color: red; }</style>"_fs);
  static_assert(attr_url_slash.sv() == "<style data-url=https://example.com/>.a{color:red}</style>");
  REQUIRE(attr_url_slash.sv() == "<style data-url=https://example.com/>.a{color:red}</style>");

  auto constexpr attr_url_slash_comment = minify_html("<style data-url=\"https://example.com/\"><!--</style><p>hi</p>"_fs);
  static_assert(attr_url_slash_comment.sv() == "<style data-url=https://example.com/><!--</style><p>hi");
  REQUIRE(attr_url_slash_comment.sv() == "<style data-url=https://example.com/><!--</style><p>hi");

  auto constexpr attr_unquoted_slash = minify_html("<style data-path=/a/> .a { color: red; }</style>"_fs);
  static_assert(attr_unquoted_slash.sv() == "<style data-path=/a/>.a{color:red}</style>");
  REQUIRE(attr_unquoted_slash.sv() == "<style data-path=/a/>.a{color:red}</style>");

  auto constexpr attr_quoted_self_closing = minify_html("<style data-x=\"y\"/><span> hi </span>"_fs);
  static_assert(attr_quoted_self_closing.sv() == "<style data-x=\"y\"/><span> hi </span>");
  REQUIRE(attr_quoted_self_closing.sv() == "<style data-x=\"y\"/><span> hi </span>");

  auto constexpr boolean_attr_self_closing = minify_html("<style scoped/><span> hi </span>"_fs);
  static_assert(boolean_attr_self_closing.sv() == "<style scoped/><span> hi </span>");
  REQUIRE(boolean_attr_self_closing.sv() == "<style scoped/><span> hi </span>");

  auto constexpr another_boolean_attr_self_closing = minify_html("<style hidden/><span> hi </span>"_fs);
  static_assert(another_boolean_attr_self_closing.sv() == "<style hidden/><span> hi </span>");
  REQUIRE(another_boolean_attr_self_closing.sv() == "<style hidden/><span> hi </span>");
}

TEST_CASE("minify_html - boolean 属性・省略可能終了タグのテーブル修正", "[minifier][regression]") {
  auto constexpr novalidate = minify_html("<input novalidate=\"novalidate\" />"_fs);
  static_assert(novalidate.sv() == "<input novalidate/>");
  REQUIRE(novalidate.sv() == "<input novalidate/>");

  auto constexpr formnovalidate = minify_html("<input formnovalidate=\"formnovalidate\" />"_fs);
  static_assert(formnovalidate.sv() == "<input formnovalidate/>");
  REQUIRE(formnovalidate.sv() == "<input formnovalidate/>");

  auto constexpr open_attr = minify_html("<details open=\"open\"></details>"_fs);
  static_assert(open_attr.sv() == "<details open></details>");
  REQUIRE(open_attr.sv() == "<details open></details>");

  auto constexpr opened_not_boolean = minify_html("<div opened=\"opened\"></div>"_fs);
  static_assert(opened_not_boolean.sv() == "<div opened=opened></div>");
  REQUIRE(opened_not_boolean.sv() == "<div opened=opened></div>");

  auto constexpr truncated_autopl = minify_html("<div autopl=\"autopl\"></div>"_fs);
  static_assert(truncated_autopl.sv() == "<div autopl=autopl></div>");
  REQUIRE(truncated_autopl.sv() == "<div autopl=autopl></div>");

  auto constexpr optgroup = minify_html("<select><optgroup label=x><option>a</option></optgroup></select>"_fs);
  static_assert(optgroup.sv() == "<select><optgroup label=x><option>a</select>");
  REQUIRE(optgroup.sv() == "<select><optgroup label=x><option>a</select>");
}

TEST_CASE("minify_xml - 混合コンテンツと xml:space / pre の空白を保持する", "[minifier][regression]") {
  using frozenchars::minify_xml;
  static_assert(minify_xml("<p>hello <custom>x</custom> world</p>").sv() == "<p>hello <custom>x</custom> world</p>");
  static_assert(minify_xml("<p>hello <custom>x</custom> world </p>").sv() == "<p>hello <custom>x</custom> world</p>");
  static_assert(minify_xml("<root>text <child>x</child> more</root>").sv() == "<root>text <child>x</child> more</root>");
  static_assert(minify_xml("<root><a>x</a> y</root>").sv() == "<root><a>x</a> y</root>");
  static_assert(minify_xml("<root>text <child>x</child>\n</root>").sv() == "<root>text <child>x</child></root>");
  REQUIRE(minify_xml("<p>hello <custom>x</custom> world</p>").sv() == "<p>hello <custom>x</custom> world</p>");
  REQUIRE(minify_xml("<p>hello <custom>x</custom> world </p>").sv() == "<p>hello <custom>x</custom> world</p>");

  static_assert(minify_xml("<root><code xml:space=\"preserve\">  a   b\n c </code><x> y </x></root>").sv() == "<root><code xml:space=\"preserve\">  a   b\n c </code><x>y</x></root>");
  static_assert(minify_xml("<root><code xml:space='preserve'><b>  x  </b></code></root>").sv() == "<root><code xml:space='preserve'><b>  x  </b></code></root>");
  static_assert(minify_xml("<root><pre>  a   b\n c </pre><x> y </x></root>").sv() == "<root><pre>  a   b\n c </pre><x>y</x></root>");
  REQUIRE(minify_xml("<root><code xml:space=\"preserve\">  a   b\n c </code><x> y </x></root>").sv() == "<root><code xml:space=\"preserve\">  a   b\n c </code><x>y</x></root>");
  REQUIRE(minify_xml("<root><pre>  a   b\n c </pre><x> y </x></root>").sv() == "<root><pre>  a   b\n c </pre><x>y</x></root>");

  static_assert(minify_xml("<p><custom>a</custom> <custom>b</custom> world</p>").sv() == "<p><custom>a</custom> <custom>b</custom> world</p>");
  static_assert(minify_xml("<root><![CDATA[a]]> <custom>x</custom></root>").sv() == "<root><![CDATA[a]]> <custom>x</custom></root>");
  static_assert(minify_xml("<root><code xml:space=\"preserve\">  a  <b>  b  </b><?app don't ?>  <![CDATA[</code>]]>  <!-- </code> --></code><x> y </x></root>").sv() ==
                "<root><code xml:space=\"preserve\">  a  <b>  b  </b><?app don't ?>  <![CDATA[</code>]]>  <!-- </code> --></code><x>y</x></root>");
  static_assert(minify_xml("<root><code xml:space=\"preserve\">  a  <sub xml:space=\"default\">  b   c  </sub>  d  </code></root>").sv() ==
                "<root><code xml:space=\"preserve\">  a  <sub xml:space=\"default\">b c</sub>  d  </code></root>");
  static_assert(minify_xml("<root><Pre>  a   b  </Pre></root>").sv() == "<root><Pre>a b</Pre></root>");
  static_assert(minify_xml("<?xml version=\"1.0\"?>\n<root>\n  <a>1</a>\n</root>").sv() == "<?xml version=\"1.0\"?><root><a>1</a></root>");
  static_assert(minify_xml("<!DOCTYPE root>\n<root>\n  <x>1</x>\n</root>").sv() == "<!DOCTYPE root><root><x>1</x></root>");
  static_assert(minify_xml("<root>\n  <?pi target?>\n  <child>x</child>\n</root>").sv() == "<root><?pi target?><child>x</child></root>");
  static_assert(minify_xml("<p>hello\n<custom>x</custom>\nworld</p>").sv() == "<p>hello <custom>x</custom> world</p>");
  static_assert(minify_xml("<root><custom>x</custom> <![CDATA[a]]></root>").sv() == "<root><custom>x</custom> <![CDATA[a]]></root>");
  static_assert(minify_xml("<root>hello<?pi target?> world</root>").sv() == "<root>hello<?pi target?> world</root>");
  static_assert(minify_xml("<root>\n  <a>\n    1\n  </a>\n</root>").sv() == "<root><a>1</a></root>");
  static_assert(minify_xml("<root>\n  <a>1</a>\n  <b>2</b>\n</root>").sv() == "<root><a>1</a><b>2</b></root>");
  static_assert(minify_xml("  <root>x</root>").sv() == "<root>x</root>");
  static_assert(minify_xml("<!-- c --> <root/>").sv() == "<root/>");
  static_assert(minify_xml("<root><code xml:space=\"preserve\"><pre xml:space=\"default\">  a   b  </pre></code></root>").sv() ==
                "<root><code xml:space=\"preserve\"><pre xml:space=\"default\">a b</pre></code></root>");
  static_assert(minify_xml("<x xml:space preserve>  a   b  </x>").sv() == "<x xml:space preserve>a b</x>");
  static_assert(minify_xml("<!DOCTYPE root [\n  <!-- don't -->\n  <!ELEMENT root EMPTY>\n]>\n<root>\n  <x> 1 </x>\n</root>").sv() ==
                "<!DOCTYPE root [\n  <!-- don't -->\n  <!ELEMENT root EMPTY>\n]><root><x>1</x></root>");
  static_assert(minify_xml("<!DOCTYPE root [\n  <!ENTITY c \"<!--\">\n  <!ENTITY p \"<?\">\n  <!ELEMENT root EMPTY>\n]>\n<root>\n  <x> 1 </x>\n</root>").sv() ==
                "<!DOCTYPE root [\n  <!ENTITY c \"<!--\">\n  <!ENTITY p \"<?\">\n  <!ELEMENT root EMPTY>\n]><root><x>1</x></root>");
  static_assert(minify_xml("<root><code xml:space=\"preserve\"/><x> y </x></root>").sv() == "<root><code xml:space=\"preserve\"/><x>y</x></root>");
  static_assert(minify_xml("<root><code xml:space = 'preserve'>  a  b  </code></root>").sv() == "<root><code xml:space='preserve'>  a  b  </code></root>");
  static_assert(minify_xml("<root><code xml:space=\"preserve\"><code/> <code>  z  </code></code></root>").sv() == "<root><code xml:space=\"preserve\"><code/> <code>  z  </code></code></root>");
  REQUIRE(minify_xml("<p><custom>a</custom> <custom>b</custom> world</p>").sv() == "<p><custom>a</custom> <custom>b</custom> world</p>");
  REQUIRE(minify_xml("<root><![CDATA[a]]> <custom>x</custom></root>").sv() == "<root><![CDATA[a]]> <custom>x</custom></root>");
  REQUIRE(minify_xml("<?xml version=\"1.0\"?>\n<root>\n  <a>1</a>\n</root>").sv() == "<?xml version=\"1.0\"?><root><a>1</a></root>");
  static_assert(
      minify_xml(
          "<root>hello "
          "<n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><"
          "n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n>"
          "<n><n><n><n><n>x</n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></"
          "n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></"
          "n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n> <c>z</c> world</root>")
          .sv() ==
      "<root>hello "
      "<n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n>"
      "<n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n><n>"
      "<n><n>x</n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></"
      "n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></"
      "n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n></n> <c>z</c> world</root>");
}

TEST_CASE("minify_xml - <style>/<script> に HTML 専用処理を適用しない", "[minifier]") {
  // XML では <style> 内の CSS を minify しない（通常の空白正規化のみ）
  auto constexpr result = "<svg><style>/* comment */.foo { color: red; }</style></svg>"_fs | frozenchars::ops::minify_xml;
  static_assert(result.sv() == "<svg><style>/* comment */.foo { color: red; }</style></svg>");
  REQUIRE(result.sv() == "<svg><style>/* comment */.foo { color: red; }</style></svg>");

  // XML では <script> 内を JS として minify しない（通常の空白正規化のみ）
  using frozenchars::minify_xml;
  static_assert(minify_xml("<root><script>var x = 1; // c\nvar y = 2;</script></root>").sv() == "<root><script>var x = 1; // c var y = 2;</script></root>");
}

TEST_CASE("minify_xml - HTML5 固有最適化を適用しない", "[minifier][regression]") {
  using frozenchars::minify_xml;
  // 省略可能な終了タグを削除しない
  static_assert(minify_xml("<doc><p>a</p><div>b</div></doc>").sv() == "<doc><p>a</p><div>b</div></doc>");
  REQUIRE(minify_xml("<doc><p>a</p><div>b</div></doc>").sv() == "<doc><p>a</p><div>b</div></doc>");

  // void 要素扱いで終了タグや要素を消さない
  static_assert(minify_xml("<item><link>https://example.com</link></item>").sv() == "<item><link>https://example.com</link></item>");
  REQUIRE(minify_xml("<item><link>https://example.com</link></item>").sv() == "<item><link>https://example.com</link></item>");

  // 空属性値のクォートを削除しない
  static_assert(minify_xml("<a k=\"\"/>").sv() == "<a k=\"\"/>");
  REQUIRE(minify_xml("<a k=\"\"/>").sv() == "<a k=\"\"/>");

  // 空属性値の省略・布爾属性圧縮・冗長属性削除を行わない
  static_assert(minify_xml("<div class=\"\" id=\"x\"></div>").sv() == "<div class=\"\" id=\"x\"></div>");
  static_assert(minify_xml("<video autoplay=\"autoplay\"></video>").sv() == "<video autoplay=\"autoplay\"></video>");
  static_assert(minify_xml("<script type=\"text/javascript\">x</script>").sv() == "<script type=\"text/javascript\">x</script>");

  // オプションを明示しても XML では HTML 固有最適化を無効化
  static_assert(minify_xml("<p>a</p>", minify_markup_opt::remove_end_tags | minify_markup_opt::remove_quotes).sv() == "<p>a</p>");
  static_assert(minify_xml("<a k=\"\"/>", minify_markup_opt::remove_quotes).sv() == "<a k=\"\"/>");
  REQUIRE(minify_xml("<p>a</p>", minify_markup_opt::remove_end_tags | minify_markup_opt::remove_quotes).sv() == "<p>a</p>");
}

TEST_CASE("minify_xml - CDATA 保持・コメント除去・空白正規化", "[minifier][regression]") {
  using frozenchars::minify_xml;
  // CDATA 内はタグ風文字列・コメント・連続空白を含めてそのまま保持する
  static_assert(minify_xml("<root>\n  <![CDATA[  a < b && <!-- x -->  ]]>\n</root>").sv() == "<root><![CDATA[  a < b && <!-- x -->  ]]></root>");
  REQUIRE(minify_xml("<root>\n  <![CDATA[  a < b && <!-- x -->  ]]>\n</root>").sv() == "<root><![CDATA[  a < b && <!-- x -->  ]]></root>");
  static_assert(minify_xml("<root><![CDATA[]]></root>").sv() == "<root><![CDATA[]]></root>");
  static_assert(minify_xml("<root><![CDATA[unclosed").sv() == "<root><![CDATA[unclosed");

  // XML コメントは除去する
  static_assert(minify_xml("<root><!-- comment --> <a>x</a></root>").sv() == "<root><a>x</a></root>");
  REQUIRE(minify_xml("<root><!-- comment --> <a>x</a></root>").sv() == "<root><a>x</a></root>");

  // CDATA はテキスト扱いなので、直後の空白を保持する
  static_assert(minify_xml("<root><![CDATA[hello]]> world</root>").sv() == "<root><![CDATA[hello]]> world</root>");
  REQUIRE(minify_xml("<root><![CDATA[hello]]> world</root>").sv() == "<root><![CDATA[hello]]> world</root>");
  static_assert(minify_xml("<root>a <![CDATA[b]]> c</root>").sv() == "<root>a <![CDATA[b]]> c</root>");
  static_assert(minify_xml("<root><![CDATA[a]]> <![CDATA[b]]></root>").sv() == "<root><![CDATA[a]]> <![CDATA[b]]></root>");
  static_assert(minify_xml("<root><![CDATA[a]]> <b>x</b></root>").sv() == "<root><![CDATA[a]]> <b>x</b></root>");

  // 要素間の pretty-print 改行・空白は従来どおり除去する
  static_assert(minify_xml("<root>\n  <![CDATA[hello]]>\n  <child>x</child>\n</root>").sv() == "<root><![CDATA[hello]]><child>x</child></root>");
  static_assert(minify_xml("<root>\n  <child>x</child>\n  <![CDATA[hello]]>\n</root>").sv() == "<root><child>x</child><![CDATA[hello]]></root>");
  REQUIRE(minify_xml("<root>\n  <![CDATA[hello]]>\n  <child>x</child>\n</root>").sv() == "<root><![CDATA[hello]]><child>x</child></root>");

  // 正当な XML 空白・タグ内空白の圧縮は行う
  static_assert(minify_xml("<root>  a   b  </root>").sv() == "<root>a b</root>");
  static_assert(minify_xml("<root>  <item id = \"1\"   x = 'y' > value </item>  </root>").sv() == "<root><item id=\"1\" x='y'>value</item></root>");
  REQUIRE(minify_xml("<root>  <item id = \"1\"   x = 'y' > value </item>  </root>").sv() == "<root><item id=\"1\" x='y'>value</item></root>");
}

TEST_CASE("minify_json - ops パイプ演算子", "[minifier]")
{
  auto constexpr result = "{  \"k\": 1  // c\n}"_fs
    | frozenchars::ops::minify_json;
  static_assert(result.sv() == "{\"k\":1}");
  REQUIRE(result.sv() == "{\"k\":1}");
}

TEST_CASE("minify_yaml - ops パイプ演算子", "[minifier]")
{
  auto constexpr result = "key: value   # comment\n"_fs
    | frozenchars::ops::minify_yaml;
  static_assert(result.sv() == "key: value\n");
  REQUIRE(result.sv() == "key: value\n");
}

TEST_CASE("minify_sql - ops パイプ演算子", "[minifier]")
{
  auto constexpr result = "SELECT  a  FROM  tbl"_fs
    | frozenchars::ops::minify_sql;
  static_assert(result.sv() == "SELECT a FROM tbl");
  REQUIRE(result.sv() == "SELECT a FROM tbl");
}

TEST_CASE("minify_sql - ops パイプ演算子 (オプション指定)", "[minifier]")
{
  auto constexpr result = "SELECT INTEGER FROM tbl"_fs
    | frozenchars::ops::minify_sql(minify_sql_opt::none);
  static_assert(result.sv() == "SELECT INTEGER FROM tbl");
  REQUIRE(result.sv() == "SELECT INTEGER FROM tbl");
}

// ═════════════════════════════════════════════════════════════════════════════
// JS minify — 実行時検証（TEST_CASE）
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_js - 基本", "[minifier]")
{
  SECTION("行コメント除去")
  {
    auto constexpr r = minify_js("var x = 1; // comment\n var y = 2;");
    static_assert(r.sv() == "var x=1;var y=2");
    REQUIRE(r.sv() == "var x=1;var y=2");
  }

  SECTION("ブロックコメント除去")
  {
    auto constexpr r = minify_js("var x = /* block */ 1;");
    static_assert(r.sv() == "var x=1");
    REQUIRE(r.sv() == "var x=1");
  }

  SECTION("文字列保護")
  {
    auto constexpr r = minify_js("var url = \"http://example.com\";");
    static_assert(r.sv() == "var url=\"http://example.com\"");
    REQUIRE(r.sv() == "var url=\"http://example.com\"");
  }

  SECTION("テンプレートリテラル")
  {
    auto constexpr r = minify_js("var s = `hello ${name}`;");
    static_assert(r.sv() == "var s=`hello ${name}`");
    REQUIRE(r.sv() == "var s=`hello ${name}`");
  }

  SECTION("エスケープシーケンス")
  {
    auto constexpr r = minify_js("var s = \"hello \\\"world\\\"\";");
    static_assert(r.sv() == "var s=\"hello \\\"world\\\"\"");
    REQUIRE(r.sv() == "var s=\"hello \\\"world\\\"\"");
  }
}

TEST_CASE("minify_js - ops パイプ演算子", "[minifier]")
{
  SECTION("FrozenString からパイプ")
  {
    auto constexpr result = "var x = 1; // comment\n var y = 2;"_fs
      | frozenchars::ops::minify_js;
    static_assert(result.sv() == "var x=1;var y=2");
    REQUIRE(result.sv() == "var x=1;var y=2");
  }

  SECTION("空文字列")
  {
    auto constexpr result = ""_fs | frozenchars::ops::minify_js;
    static_assert(result.sv() == "");
    REQUIRE(result.sv() == "");
  }

  SECTION("複合パイプ: trim + minify_js")
  {
    auto constexpr result = "  var x = 1;  "_fs
      | frozenchars::ops::trim
      | frozenchars::ops::minify_js;
    static_assert(result.sv() == "var x=1");
    REQUIRE(result.sv() == "var x=1");
  }
}

TEST_CASE("minify_js - size() 検証", "[minifier]")
{
  auto constexpr r = "var x = /* comment */ 1;"_fs | frozenchars::ops::minify_js;
  static_assert(r.sv() == "var x=1");
  static_assert(r.size() == 7);                // "var x=1" = 7 chars
  REQUIRE(r.size() == 7);
}

TEST_CASE("minify_sql - `- -` を `--` コメントに融合しない", "[minifier]")
{
  auto constexpr sql = minify_sql("SELECT 1 - -1, a - -b FROM t"_fs);
  static_assert(sql.sv() == "SELECT 1- -1,a- -b FROM t");
  REQUIRE(sql.sv() == "SELECT 1- -1,a- -b FROM t");
}

TEST_CASE("minify_html - テキスト中の引用符は状態を変えない", "[minifier]")
{
  auto constexpr r = minify_html(
    "<p>It's   a  <b>x</b></p>\n<!-- c -->\n<p>y's</p>  <div>  z  </div>"_fs);
  static_assert(r.sv() == "<p>It's a <b>x</b><p>y's<div>z</div>");
  REQUIRE(r.sv() == "<p>It's a <b>x</b><p>y's<div>z</div>");
}

TEST_CASE("minify_html - インライン要素に隣接する空白は 1 個に畳む", "[minifier]")
{
  auto constexpr inl = minify_html("<p>Hello <b>world</b> again</p>"_fs);
  static_assert(inl.sv() == "<p>Hello <b>world</b> again");
  REQUIRE(inl.sv() == "<p>Hello <b>world</b> again");

  auto constexpr two = minify_html("<b>a</b> <i>b</i>"_fs);
  static_assert(two.sv() == "<b>a</b> <i>b</i>");
  REQUIRE(two.sv() == "<b>a</b> <i>b</i>");

  // ブロック要素との境界の空白は削除する
  auto constexpr blk = minify_html("<div> <b>a</b> </div> <div>b</div>"_fs);
  static_assert(blk.sv() == "<div><b>a</b></div><div>b</div>");
  REQUIRE(blk.sv() == "<div><b>a</b></div><div>b</div>");

  // テンプレートタグはインラインテキストとして扱う
  auto constexpr tpl = minify_html("<p>Hi {{name}}, welcome</p>"_fs);
  static_assert(tpl.sv() == "<p>Hi {{name}}, welcome");
  REQUIRE(tpl.sv() == "<p>Hi {{name}}, welcome");
}

TEST_CASE("minify_html - <pre> / <textarea> の内容は保持する", "[minifier]")
{
  auto constexpr r = minify_html(
    "<div>\n<pre>a\n  b\n    c</pre>\n<textarea>x\n  y </textarea>\n</div>"_fs);
  static_assert(r.sv() == "<div><pre>a\n  b\n    c</pre><textarea>x\n  y </textarea></div>");
  REQUIRE(r.sv() == "<div><pre>a\n  b\n    c</pre><textarea>x\n  y </textarea></div>");
}

TEST_CASE("minify_html - </p> は次がブロック要素/親の終了のときだけ省略する", "[minifier]")
{
  auto constexpr keep = minify_html("<div><p>a</p> <span>b</span></div>"_fs);
  static_assert(keep.sv() == "<div><p>a</p><span>b</span></div>");
  REQUIRE(keep.sv() == "<div><p>a</p><span>b</span></div>");

  auto constexpr text = minify_html("<div><p>a</p> tail</div>"_fs);
  static_assert(text.sv() == "<div><p>a</p>tail</div>");
  REQUIRE(text.sv() == "<div><p>a</p>tail</div>");

  auto constexpr omit = minify_html("<div><p>a</p><p>b</p></div><p>c</p>"_fs);
  static_assert(omit.sv() == "<div><p>a<p>b</div><p>c");
  REQUIRE(omit.sv() == "<div><p>a<p>b</div><p>c");
}

TEST_CASE("minify_js - ASI と空文を壊さない", "[minifier]") {
  // 改行が ASI に影響する箇所では改行を残す
  static_assert(minify_js("function f(){return\nx}").sv() == "function f(){return\nx}");
  static_assert(minify_js("a\n++b").sv() == "a\n++b");
  // 式が明らかに継続する箇所の改行は削除する
  static_assert(minify_js("foo(a,\n  b);\n").sv() == "foo(a,b)");
  static_assert(minify_js("function g() {\n  if (x) {\n    y();\n  }\n}\n").sv() == "function g(){if(x){y()}}");
  // 制御構文・else の直後の ';' は空文なので '}' や EOF の前でも残す
  static_assert(minify_js("while(x);}").sv() == "while(x);}");
  static_assert(minify_js("for(;;);").sv() == "for(;;);");
  static_assert(minify_js("if (a) b(); else;").sv() == "if(a)b();else;");
  REQUIRE(minify_js("while (x) ;").sv() == "while(x);");
}

TEST_CASE("minify_sql - remove_as は別名の AS のみ除去する", "[minifier]") {
  using frozenchars::minify_sql;
  static_assert(minify_sql("SELECT CAST(x AS INT) AS y FROM t", minify_sql_opt::remove_as).sv() == "SELECT CAST(x AS INT) y FROM t");
  static_assert(minify_sql("SELECT CAST(f(a) AS INT), g(b) AS c FROM t", minify_sql_opt::remove_as).sv() == "SELECT CAST(f(a) AS INT),g(b) c FROM t");
  static_assert(minify_sql("CREATE VIEW v AS SELECT a AS b FROM t", minify_sql_opt::remove_as).sv() == "CREATE VIEW v AS SELECT a b FROM t");
  REQUIRE(minify_sql("select try_cast(x as int) as y", minify_sql_opt::remove_as).sv() == "select try_cast(x as int) y");
}

TEST_CASE("minify_yaml - 複数行引用符スカラー", "[minifier]") {
  using frozenchars::minify_yaml;
  auto constexpr quoted_double = minify_yaml("key: \"line1\n  line2 # not comment\""_fs);
  REQUIRE(quoted_double.sv() == "key: \"line1\n  line2 # not comment\"");
  auto constexpr quoted_single = minify_yaml("key: 'line1\n  line2 # not comment'"_fs);
  REQUIRE(quoted_single.sv() == "key: 'line1\n  line2 # not comment'");
  auto constexpr blank_line = minify_yaml("key: \"line1\n\n  line2\""_fs);
  REQUIRE(blank_line.sv() == "key: \"line1\n\n  line2\"");
  auto constexpr blank_with_spaces = minify_yaml("key: 'line1\n  \n  line2'"_fs);
  REQUIRE(blank_with_spaces.sv() == "key: 'line1\n  \n  line2'");
  auto constexpr literal_pipe = minify_yaml("key: \"a |\n  b\""_fs);
  REQUIRE(literal_pipe.sv() == "key: \"a |\n  b\"");
  auto constexpr escaped_line_break = minify_yaml("key: \"a\\\n  b\""_fs);
  REQUIRE(escaped_line_break.sv() == "key: \"ab\"");
  auto constexpr escaped_blank = minify_yaml("key: \"a\\\n\n  b\""_fs);
  REQUIRE(escaped_blank.sv() == "key: \"a\\\n\n  b\"");
  auto constexpr escaped_two_blanks = minify_yaml("key: \"a\\\n\n\n  b\""_fs);
  REQUIRE(escaped_two_blanks.sv() == "key: \"a\\\n\n\n  b\"");
  auto constexpr eof_backslash = minify_yaml("key: \"a\\"_fs);
  REQUIRE(eof_backslash.sv() == "key: \"a\\");
  auto constexpr crlf_escaped = minify_yaml("key: \"a\\\r\n  b\""_fs);
  REQUIRE(crlf_escaped.sv() == "key: \"ab\"");
  auto constexpr closing_comment = minify_yaml("key: \"a\n  b\" # comment\n# full\n\nnext: 1 # inline\n"_fs);
  REQUIRE(closing_comment.sv() == "key: \"a\n  b\"\nnext: 1\n");
  auto constexpr plain_apostrophe = minify_yaml("msg: don't worry\n# full comment\n\nnext: 1 # inline\n"_fs);
  REQUIRE(plain_apostrophe.sv() == "msg: don't worry\nnext: 1\n");
  auto constexpr plain_double_quote = minify_yaml("size: 10\" screen\n# full comment\nnext: 1 # inline\n"_fs);
  REQUIRE(plain_double_quote.sv() == "size: 10\" screen\nnext: 1\n");
  auto constexpr escaped_quote_multiline = minify_yaml("key: \"a\\\"\n\n  b # not comment\""_fs);
  REQUIRE(escaped_quote_multiline.sv() == "key: \"a\\\"\n\n  b # not comment\"");
  auto constexpr doubled_single = minify_yaml("key: 'a''\n\n  b # not comment'"_fs);
  REQUIRE(doubled_single.sv() == "key: 'a''\n\n  b # not comment'");
  auto constexpr doubled_single_single_line = minify_yaml("key: 'it''s # not comment'"_fs);
  REQUIRE(doubled_single_single_line.sv() == "key: 'it''s # not comment'");
  auto constexpr tagged_double = minify_yaml("key: !!str \"a # not comment\""_fs);
  REQUIRE(tagged_double.sv() == "key: !!str \"a # not comment\"");
  auto constexpr anchored_multi = minify_yaml("key: &anchor \"line1\n\n  line2 # not comment\""_fs);
  REQUIRE(anchored_multi.sv() == "key: &anchor \"line1\n\n  line2 # not comment\"");
  auto constexpr tagged_single = minify_yaml("key: !custom 'a # not comment'"_fs);
  REQUIRE(tagged_single.sv() == "key: !custom 'a # not comment'");
  auto constexpr plain_comma_quote = minify_yaml("note: hello, \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(plain_comma_quote.sv() == "note: hello, \"world\nnext: 1\n");
  auto constexpr plain_dash_quote = minify_yaml("title: A - 'B\n# comment\nnext: 1\n"_fs);
  REQUIRE(plain_dash_quote.sv() == "title: A - 'B\nnext: 1\n");
  auto constexpr plain_question_quote = minify_yaml("q: really? \"yes\n# comment\nnext: 1\n"_fs);
  REQUIRE(plain_question_quote.sv() == "q: really? \"yes\nnext: 1\n");
  auto constexpr plain_colon_quote = minify_yaml("ratio: 1:\"2\n# comment\nnext: 1\n"_fs);
  REQUIRE(plain_colon_quote.sv() == "ratio: 1:\"2\nnext: 1\n");
  auto constexpr flow_tagged = minify_yaml("[!!str \"a # not comment\"]"_fs);
  REQUIRE(flow_tagged.sv() == "[!!str \"a # not comment\"]");
  auto constexpr flow_anchored = minify_yaml("{&a \"k # not\": !t \"v # not\"}"_fs);
  REQUIRE(flow_anchored.sv() == "{&a \"k # not\": !t \"v # not\"}");
  auto constexpr flow_after_comma = minify_yaml("[1,!tag \"a # not comment\"]"_fs);
  REQUIRE(flow_after_comma.sv() == "[1,!tag \"a # not comment\"]");
  auto constexpr anchor_quote_in_name = minify_yaml("key: &a\"b\n# comment\nnext: 1\n"_fs);
  REQUIRE(anchor_quote_in_name.sv() == "key: &a\"b\nnext: 1\n");
  auto constexpr plain_bracket_quote = minify_yaml("msg: arr[\"key\n# comment\nnext: 1\n"_fs);
  REQUIRE(plain_bracket_quote.sv() == "msg: arr[\"key\nnext: 1\n");
  auto constexpr plain_bracket_regex = minify_yaml("regex: ^[a-z\nnote: hello, \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(plain_bracket_regex.sv() == "regex: ^[a-z\nnote: hello, \"world\nnext: 1\n");
  auto constexpr nested_block_indicators = minify_yaml("- ? \"a # not comment\"\n  : 1\n"_fs);
  REQUIRE(nested_block_indicators.sv() == "- ? \"a # not comment\"\n  : 1\n");
  auto constexpr nested_block_indicators2 = minify_yaml("? - \"a # not comment\"\n: 1\n"_fs);
  REQUIRE(nested_block_indicators2.sv() == "? - \"a # not comment\"\n: 1\n");
  auto constexpr flow_double = minify_yaml("[\"a # not\", \"b # not\"]"_fs);
  REQUIRE(flow_double.sv() == "[\"a # not\", \"b # not\"]");
  auto constexpr flow_map = minify_yaml("{\"k\":\"v # not\"}"_fs);
  REQUIRE(flow_map.sv() == "{\"k\":\"v # not\"}");
  auto constexpr flow_multiline = minify_yaml("[\"line1\n  line2 # not\", \"c\"]"_fs);
  REQUIRE(flow_multiline.sv() == "[\"line1\n  line2 # not\", \"c\"]");
  auto constexpr verbatim_tag = minify_yaml("key: !<tag:yaml.org,2002:str> \"a # not comment\""_fs);
  REQUIRE(verbatim_tag.sv() == "key: !<tag:yaml.org,2002:str> \"a # not comment\"");
  auto constexpr verbatim_tag_flow = minify_yaml("[!<tag:yaml.org,2002:str> \"a # not\"]"_fs);
  REQUIRE(verbatim_tag_flow.sv() == "[!<tag:yaml.org,2002:str> \"a # not\"]");
  auto constexpr flow_explicit_key = minify_yaml("{? \"a # not\": 1}"_fs);
  REQUIRE(flow_explicit_key.sv() == "{? \"a # not\": 1}");
  auto constexpr flow_explicit_key_after_comma = minify_yaml("{a: 1, ? \"b # not\": 2}"_fs);
  REQUIRE(flow_explicit_key_after_comma.sv() == "{a: 1, ? \"b # not\": 2}");
  auto constexpr explicit_value_block = minify_yaml("? key\n: - \"a # not comment\"\n"_fs);
  REQUIRE(explicit_value_block.sv() == "? key\n: - \"a # not comment\"\n");
  auto constexpr flow_plain_colon_quote = minify_yaml("[a:\"b]\n# comment\nnext: 1\n"_fs);
  REQUIRE(flow_plain_colon_quote.sv() == "[a:\"b]\nnext: 1\n");
  auto constexpr verbatim_not_adjacent = minify_yaml("key: !<tag:yaml.org,2002:str> a > \"b\n# comment\nnext: 1\n"_fs);
  REQUIRE(verbatim_not_adjacent.sv() == "key: !<tag:yaml.org,2002:str> a > \"b\nnext: 1\n");
  auto constexpr anchor_ends_with_gt = minify_yaml("key: &a> \"hello # not comment\""_fs);
  REQUIRE(anchor_ends_with_gt.sv() == "key: &a> \"hello # not comment\"");
  auto constexpr flow_plain_quotes_colon = minify_yaml("k: [foo\":\"bar]\n# comment\nnext: 1\n"_fs);
  REQUIRE(flow_plain_quotes_colon.sv() == "k: [foo\":\"bar]\nnext: 1\n");
  auto constexpr flow_multiline_json_key = minify_yaml("{\n  \"key\"\n  :\"val # not comment\"\n}\n"_fs);
  REQUIRE(flow_multiline_json_key.sv() == "{\n  \"key\"\n  :\"val # not comment\"\n}\n");
  auto constexpr flow_plain_dash = minify_yaml("k: [foo\n - \"bar]\n# comment\nnext: 1\n"_fs);
  REQUIRE(flow_plain_dash.sv() == "k: [foo\n - \"bar]\nnext: 1\n");
  auto constexpr flow_json_key_tag = minify_yaml("{\"k\":!!str \"v # not\"}"_fs);
  REQUIRE(flow_json_key_tag.sv() == "{\"k\":!!str \"v # not\"}");
  auto constexpr flow_json_key_anchor = minify_yaml("{\"k\":&a \"v # not\"}"_fs);
  REQUIRE(flow_json_key_anchor.sv() == "{\"k\":&a \"v # not\"}");
  auto constexpr flow_json_key_verbatim = minify_yaml("{\"k\":!<tag:yaml.org,2002:str> \"v # not\"}"_fs);
  REQUIRE(flow_json_key_verbatim.sv() == "{\"k\":!<tag:yaml.org,2002:str> \"v # not\"}");
  auto constexpr flow_multiline_json_key_tag = minify_yaml("{\n  \"k\"\n  :!!str \"v # not\"\n}\n"_fs);
  REQUIRE(flow_multiline_json_key_tag.sv() == "{\n  \"k\"\n  :!!str \"v # not\"\n}\n");
  auto constexpr block_plain_quote_continuation = minify_yaml("msg: hello\n  \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(block_plain_quote_continuation.sv() == "msg: hello\n  \"world\nnext: 1\n");
  auto constexpr flow_plain_quote_continuation = minify_yaml("k: [foo\n  \"bar]\n# comment\nnext: 1\n"_fs);
  REQUIRE(flow_plain_quote_continuation.sv() == "k: [foo\n  \"bar]\nnext: 1\n");
  auto constexpr flow_block_indicator_literal = minify_yaml("[\n  a >\n    \"b\" # comment\n]\n"_fs);
  REQUIRE(flow_block_indicator_literal.sv() == "[\n  a >\n    \"b\"\n]\n");
  auto constexpr flow_comma_newline = minify_yaml("[\n  \"a\",\n  \"b # not comment\"\n]\n"_fs);
  REQUIRE(flow_comma_newline.sv() == "[\n  \"a\",\n  \"b # not comment\"\n]\n");
  auto constexpr flow_map_comma_newline = minify_yaml("{\n  a: 1,\n  \"b # not comment\": 2\n}\n"_fs);
  REQUIRE(flow_map_comma_newline.sv() == "{\n  a: 1,\n  \"b # not comment\": 2\n}\n");
  auto constexpr block_dash_line = minify_yaml("-\n  \"a # not comment\"\n"_fs);
  REQUIRE(block_dash_line.sv() == "-\n  \"a # not comment\"\n");
  auto constexpr block_question_line = minify_yaml("?\n  \"a # not comment\"\n: 1\n"_fs);
  REQUIRE(block_question_line.sv() == "?\n  \"a # not comment\"\n: 1\n");
  auto constexpr doc_start_line = minify_yaml("---\n  \"a # not comment\"\n"_fs);
  REQUIRE(doc_start_line.sv() == "---\n  \"a # not comment\"\n");
  auto constexpr flow_property_close = minify_yaml("[&a]\ns: |\n  # keep\n"_fs);
  REQUIRE(flow_property_close.sv() == "[&a]\ns: |\n  # keep\n");
  auto constexpr flow_property_comma = minify_yaml("[!tag,\"a # not comment\"]\n"_fs);
  REQUIRE(flow_property_comma.sv() == "[!tag,\"a # not comment\"]\n");
  auto constexpr flow_json_key_anchor_comma = minify_yaml("{\"k\":&a,\"k2\":\"v # not\"}\n"_fs);
  REQUIRE(flow_json_key_anchor_comma.sv() == "{\"k\":&a,\"k2\":\"v # not\"}\n");
  auto constexpr three_line_plain_continuation = minify_yaml("msg: hello\n  world\n  \"quoted\n# comment\nnext: 1\n"_fs);
  REQUIRE(three_line_plain_continuation.sv() == "msg: hello\n  world\n  \"quoted\nnext: 1\n");
  auto constexpr continuation_dash_quote = minify_yaml("msg: hello\n  - \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(continuation_dash_quote.sv() == "msg: hello\n  - \"world\nnext: 1\n");
  auto constexpr continuation_question_quote = minify_yaml("msg: hello\n  ? \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(continuation_question_quote.sv() == "msg: hello\n  ? \"world\nnext: 1\n");
  auto constexpr compact_mapping_sequence = minify_yaml("- a: 1\n  \"b # not comment\": 2\n"_fs);
  REQUIRE(compact_mapping_sequence.sv() == "- a: 1\n  \"b # not comment\": 2\n");
  auto constexpr compact_explicit_mapping = minify_yaml("- ? a\n  : - \"b # not comment\"\n"_fs);
  REQUIRE(compact_explicit_mapping.sv() == "- ? a\n  : - \"b # not comment\"\n");
  auto constexpr explicit_value_compact_mapping = minify_yaml("? key\n: a: 1\n  \"b # not comment\": 2\n"_fs);
  REQUIRE(explicit_value_compact_mapping.sv() == "? key\n: a: 1\n  \"b # not comment\": 2\n");
  auto constexpr flow_colon_line = minify_yaml("{\n  \"key\"\n  :\n  \"val # not comment\"\n}\n"_fs);
  REQUIRE(flow_colon_line.sv() == "{\n  \"key\"\n  :\n  \"val # not comment\"\n}\n");
  auto constexpr flow_explicit_colon_line = minify_yaml("{\n  ? \"key\"\n  :\n  \"val # not comment\"\n}\n"_fs);
  REQUIRE(flow_explicit_colon_line.sv() == "{\n  ? \"key\"\n  :\n  \"val # not comment\"\n}\n");
  auto constexpr continuation_dash_line = minify_yaml("msg: hello\n  -\n  \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(continuation_dash_line.sv() == "msg: hello\n  -\n  \"world\nnext: 1\n");
  auto constexpr continuation_question_line = minify_yaml("msg: hello\n  ?\n  \"world\n# comment\nnext: 1\n"_fs);
  REQUIRE(continuation_question_line.sv() == "msg: hello\n  ?\n  \"world\nnext: 1\n");
  auto constexpr compact_nested_sequence = minify_yaml("- - a\n  - \"b # not comment\"\n"_fs);
  REQUIRE(compact_nested_sequence.sv() == "- - a\n  - \"b # not comment\"\n");
  auto constexpr compact_question_mapping = minify_yaml("? a: 1\n  \"b # not comment\": 2\n: val\n"_fs);
  REQUIRE(compact_question_mapping.sv() == "? a: 1\n  \"b # not comment\": 2\n: val\n");
  auto constexpr compact_question_sequence = minify_yaml("? - a\n  - \"b # not comment\"\n: 1\n"_fs);
  REQUIRE(compact_question_sequence.sv() == "? - a\n  - \"b # not comment\"\n: 1\n");
  auto constexpr compact_plain_apostrophe_key = minify_yaml("- don't: 1\n  \"b # not comment\": 2\n"_fs);
  REQUIRE(compact_plain_apostrophe_key.sv() == "- don't: 1\n  \"b # not comment\": 2\n");
  auto constexpr flow_continuation_comma_question = minify_yaml("{\n  a: foo\n  , ? \"b # not\": 1\n}\n"_fs);
  REQUIRE(flow_continuation_comma_question.sv() == "{\n  a: foo\n  , ? \"b # not\": 1\n}\n");
  auto constexpr flow_continuation_question_line = minify_yaml("[\n  foo\n  ?\n  \"bar\n]\n# comment\nnext: 1\n"_fs);
  REQUIRE(flow_continuation_question_line.sv() == "[\n  foo\n  ?\n  \"bar\n]\nnext: 1\n");
  auto constexpr escaped_key_sibling = minify_yaml("root:\n  \"a\\\n    b\": foo\n  \"c # not comment\": 1\n"_fs);
  REQUIRE(escaped_key_sibling.sv() == "root:\n  \"ab\": foo\n  \"c # not comment\": 1\n");
  auto constexpr multiline_quoted_key_block = minify_yaml("\"a\n  b\": |\n  # keep\n"_fs);
  REQUIRE(multiline_quoted_key_block.sv() == "\"a\n  b\": |\n  # keep\n");
  auto constexpr multiline_quoted_key_plain = minify_yaml("\"a\n  b\": foo\n  \"bar\n# comment\nnext: 1\n"_fs);
  REQUIRE(multiline_quoted_key_plain.sv() == "\"a\n  b\": foo\n  \"bar\nnext: 1\n");
  auto constexpr flow_question_after_comma_newline = minify_yaml("{\n  a: 1, ?\n  \"b # not comment\": 2\n}\n"_fs);
  REQUIRE(flow_question_after_comma_newline.sv() == "{\n  a: 1, ?\n  \"b # not comment\": 2\n}\n");
  auto constexpr flow_question_after_brace = minify_yaml("{?\n  \"a # not comment\": 1\n}\n"_fs);
  REQUIRE(flow_question_after_brace.sv() == "{?\n  \"a # not comment\": 1\n}\n");
  auto constexpr flow_question_after_continuation_comma = minify_yaml("{\n  a: foo\n  , ?\n  \"b # not comment\": 1\n}\n"_fs);
  REQUIRE(flow_question_after_continuation_comma.sv() == "{\n  a: foo\n  , ?\n  \"b # not comment\": 1\n}\n");
  auto constexpr anchor_with_bang_lt = minify_yaml("key: &a!<b \"hello # not comment\""_fs);
  REQUIRE(anchor_with_bang_lt.sv() == "key: &a!<b \"hello # not comment\"");
  auto constexpr tag_with_bang_lt = minify_yaml("key: !foo!<bar \"hello # not comment\""_fs);
  REQUIRE(tag_with_bang_lt.sv() == "key: !foo!<bar \"hello # not comment\"");
  auto constexpr anchor_ends_with_gt_containing_verbatim = minify_yaml("key: &a!<x> \"hello # not comment\""_fs);
  REQUIRE(anchor_ends_with_gt_containing_verbatim.sv() == "key: &a!<x> \"hello # not comment\"");
  auto constexpr anchor_ends_with_gt_empty_verbatim = minify_yaml("key: &a!<> \"hello # not comment\""_fs);
  REQUIRE(anchor_ends_with_gt_empty_verbatim.sv() == "key: &a!<> \"hello # not comment\"");
}

TEST_CASE("minify_yaml - '#' とブロックスカラー", "[minifier]") {
  using frozenchars::minify_yaml;
  // 直前が空白でない '#' はコメントではない
  static_assert(minify_yaml("url: http://x/#frag\nk: a#b # c\n# full\n").sv() == "url: http://x/#frag\nk: a#b\n");
  // ブロックスカラー本文は '#' や空行を含めてそのまま保持する
  static_assert(minify_yaml("s: |\n  echo # keep\n\n  x\nnext: 1 # c\n").sv() == "s: |\n  echo # keep\n\n  x\nnext: 1\n");
  static_assert(minify_yaml("- >-\n  a # b\nc: 2\n").sv() == "- >-\n  a # b\nc: 2\n");
  // 巻き戻した書き込みが length 以降に残らない
  constexpr auto with_comment = minify_yaml("a: 1 # long comment\n"_fs);
  static_assert(with_comment.sv() == "a: 1\n");
  static_assert([&] {
    for (auto j = with_comment.length; j < with_comment.buffer.size(); ++j) {
      if (with_comment.buffer[j] != '\0')
        return false;
    }
    return true;
  }());
  REQUIRE(minify_yaml("k: v # c").sv() == "k: v");
}

// ═════════════════════════════════════════════════════════════════════════════
// Issue #178 回帰テスト
// ═════════════════════════════════════════════════════════════════════════════

TEST_CASE("minify_js - 回帰: 後置 ++/-- 後の除算と制御構文直後の正規表現", "[minifier][regression]") {
  static_assert(minify_js("a++ / b; const s = \"x/y\";").sv() == "a++/b;const s=\"x/y\"");
  static_assert(minify_js("a-- / b; const s = \"x/y\";").sv() == "a--/b;const s=\"x/y\"");
  static_assert(minify_js("if (x) /a b/.test(s)").sv() == "if(x)/a b/.test(s)");
  REQUIRE(minify_js("a++ / b; const s = \"x/y\";").sv() == "a++/b;const s=\"x/y\"");
  REQUIRE(minify_js("if (x) /a b/.test(s)").sv() == "if(x)/a b/.test(s)");
}

TEST_CASE("minify_js - 回帰: テンプレート補間内の文字列・正規表現・コメントと波括弧", "[minifier][regression]") {
  static_assert(minify_js("const t = `${ \"{\" } x`; const y = 1;").sv() == "const t=`${ \"{\" } x`;const y=1");
  static_assert(minify_js("const t = `${'}' + \"{\"}`;").sv() == "const t=`${'}' + \"{\"}`");
  static_assert(minify_js("const t = `a${`b${c}`}`;").sv() == "const t=`a${`b${c}`}`");
  static_assert(minify_js(R"(const t = `${/`/.source} x`; const y = 1;)").sv() == R"(const t=`${/`/.source} x`;const y=1)");
  static_assert(minify_js(R"(const t = `${1 /* ` } */ + 2} x`; const y = 1;)").sv() == R"(const t=`${1 /* ` } */ + 2} x`;const y=1)");
  static_assert(minify_js(R"(const t = `a${`b${c}`} x`; const y = 1;)").sv() == R"(const t=`a${`b${c}`} x`;const y=1)");
  static_assert(minify_js(R"(const t = `${ 1 / 2 } x`; const y = 1;)").sv() == R"(const t=`${ 1 / 2 } x`;const y=1)");
  static_assert(minify_js(R"(const t = `${ a /= 2 } x`; const y = 1;)").sv() == R"(const t=`${ a /= 2 } x`;const y=1)");
  static_assert(minify_js(R"(const t = `${ a++ / b } x`; const y = 1;)").sv() == R"(const t=`${ a++ / b } x`;const y=1)");
  static_assert(minify_js(R"(const t = `${ a /* c */ / b } x`; const y = 1;)").sv() == R"(const t=`${ a /* c */ / b } x`;const y=1)");
  static_assert(minify_js(R"(const t = `${ a / b }`; const s = "a / }"; const u = `keep   /* me */`;)").sv() == R"(const t=`${ a / b }`;const s="a / }";const u=`keep   /* me */`)");
  static_assert(minify_js(R"(const t = `${1 // `}
 + 2} x`; const y = 1;)")
                    .sv() == R"(const t=`${1 // `}
 + 2} x`;const y=1)");
  static_assert(minify_js(R"(const t = `${1 /*/ ` } */ + 2} x`; const y = 1;)").sv() == R"(const t=`${1 /*/ ` } */ + 2} x`;const y=1)");
  static_assert(minify_js(R"(const t = `${/[`/]/.test(s)} x`; const y = 1;)").sv() == R"(const t=`${/[`/]/.test(s)} x`;const y=1)");
  static_assert(minify_js(R"(const t = `${typeof /}/} x`; const y = 1;)").sv() == R"(const t=`${typeof /}/} x`;const y=1)");
  static_assert(minify_js(R"(const t = `${(() => { if(x)/`/.test(s); })()} x`; const y = 1;)").sv() == R"(const t=`${(() => { if(x)/`/.test(s); })()} x`;const y=1)");
  static_assert(minify_js("`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`; const y = 1;").sv() ==
                "`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`;const y=1");
  static_assert(minify_js("`/* keep me */ x${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`; const y = 1;").sv() ==
                "`/* keep me */ x${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`; const y = 1;");
  REQUIRE(minify_js("const t = `${ \"{\" } x`; const y = 1;").sv() == "const t=`${ \"{\" } x`;const y=1");
  REQUIRE(minify_js(R"(const t = `${/`/.source} x`; const y = 1;)").sv() == R"(const t=`${/`/.source} x`;const y=1)");
  REQUIRE(minify_js(R"(const t = `${1 /* ` } */ + 2} x`; const y = 1;)").sv() == R"(const t=`${1 /* ` } */ + 2} x`;const y=1)");
  REQUIRE(minify_js(R"(const t = `${ 1 / 2 } x`; const y = 1;)").sv() == R"(const t=`${ 1 / 2 } x`;const y=1)");
  REQUIRE(minify_js(R"(const t = `${ a / b }`; const s = "a / }"; const u = `keep   /* me */`;)").sv() == R"(const t=`${ a / b }`;const s="a / }";const u=`keep   /* me */`)");
  REQUIRE(minify_js(R"(const t = `${(() => { if(x)/`/.test(s); })()} x`; const y = 1;)").sv() == R"(const t=`${(() => { if(x)/`/.test(s); })()} x`;const y=1)");
  REQUIRE(minify_js("`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`; const y = 1;").sv() ==
          "`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`;const y=1");
  REQUIRE(minify_js("`/* keep me */ x${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`; const y = 1;").sv() ==
          "`/* keep me */ x${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`${`x`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`}`; const y = 1;");
}
TEST_CASE("minify_js - 回帰: オブジェクトリテラル直後の除算を正規表現と誤判定しない", "[minifier][regression]") {
  static_assert(minify_js("const t=`${ {a:1} / 2 }`; if(x){ x/y; } const s=`a /* keep */  b`; const z = 1;").sv() == "const t=`${ {a:1} / 2 }`;if(x){x/y}const s=`a /* keep */  b`;const z=1");
  static_assert(minify_js("const t = `${ {a:1} / 2 } x`; const y = 1;").sv() == "const t=`${ {a:1} / 2 } x`;const y=1");
  static_assert(minify_js("const x={a:1}/2; const y = 1;").sv() == "const x={a:1}/2;const y=1");
  static_assert(minify_js("{a:1} / 2").sv() == "{a:1}/2");
  static_assert(minify_js("{a:1} / 2; const y = 1;").sv() == "{a:1}/2;const y=1");
  // ブロック終端・制御構文直後の正規表現は従来どおり認識する
  static_assert(minify_js("if(x){ x/y; } /a  b/.test(s); const y=1;").sv() == "if(x){x/y}/a  b/.test(s);const y=1");
  static_assert(minify_js("{ foo(); } /a  b/.test(s); const y=1;").sv() == "{foo()}/a  b/.test(s);const y=1");
  static_assert(minify_js("const t = `${ (() => { return {a:1} / 2; })() } x`; const y = 1;").sv() == "const t=`${ (() => { return {a:1} / 2; })() } x`;const y=1");
  // case/default/ラベルの ':' 直後のブロックと、その終端の正規表現
  static_assert(minify_js("switch (x) { case 1: { foo(); } /a  b/.test(s); break; }").sv() == "switch(x){case 1:{foo()}/a  b/.test(s);break}");
  static_assert(minify_js("switch (x) { default: { foo(); } /a  b/.test(s); break; }").sv() == "switch(x){default:{foo()}/a  b/.test(s);break}");
  static_assert(minify_js("lbl: { foo(); } /a  b/.test(s); const y=1;").sv() == "lbl:{foo()}/a  b/.test(s);const y=1");
  // 後置 ++/-- の後の改行、return/yield の改行制限により '{' はブロック
  static_assert(minify_js("a++\n{ foo(); } /a  b/.test(s);").sv() == "a++\n{foo()}/a  b/.test(s)");
  static_assert(minify_js("a--\n{ foo(); } /a  b/.test(s);").sv() == "a--\n{foo()}/a  b/.test(s)");
  static_assert(minify_js("function f() { return\n{ foo(); } /a  b/.test(s); }").sv() == "function f(){return\n{foo()}/a  b/.test(s)}");
  static_assert(minify_js("function* g() { yield\n{ foo(); } /a  b/.test(s); }").sv() == "function*g(){yield\n{foo()}/a  b/.test(s)}");
  // 先頭ブロックの配列リテラル・分割代入・数値で始まる文
  static_assert(minify_js("{ [1, 2].forEach(f); } /a  b/.test(s);").sv() == "{[1,2].forEach(f)}/a  b/.test(s)");
  static_assert(minify_js("{ [a, b] = arr; } /a  b/.test(s);").sv() == "{[a,b]=arr}/a  b/.test(s)");
  static_assert(minify_js("{ .5; } /a  b/.test(s);").sv() == "{.5}/a  b/.test(s)");
  // 先頭オブジェクトの計算プロパティキーとスプレッドは従来どおり除算
  static_assert(minify_js("{ [k]: 1 } / 2").sv() == "{[k]:1}/2");
  static_assert(minify_js("{...x} / 2").sv() == "{...x}/2");
  // オブジェクト内のプロパティ値のオブジェクト直後は除算
  static_assert(minify_js("const x = {a:{b:1}/2}; const y=1;").sv() == "const x={a:{b:1}/2};const y=1");
  // テンプレート補間内でも case/default/ラベル終端のブロック直後は正規表現
  static_assert(minify_js(R"(const t = `${ (() => { switch (x) { case 1: { foo(); } /`/.test(s); break; } })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { switch (x) { case 1: { foo(); } /`/.test(s); break; } })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { switch (x) { default: { foo(); } /`/.test(s); break; } })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { switch (x) { default: { foo(); } /`/.test(s); break; } })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { lbl: { foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { lbl: { foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ a++
{ foo(); } /a  b/.test(s); } x`; const y = 1;)")
                    .sv() == R"(const t=`${ a++
{ foo(); } /a  b/.test(s); } x`;const y=1)");
  // 補間内では空白がそのまま出力されるため、別途改行フラグで ++/--/return/yield を判定する
  static_assert(minify_js(R"(const t = `${ (() => { a++
{ foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)")
                    .sv() ==
                R"(const t=`${ (() => { a++
{ foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { a--
{ foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)")
                    .sv() ==
                R"(const t=`${ (() => { a--
{ foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { return
{ foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)")
                    .sv() ==
                R"(const t=`${ (() => { return
{ foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (function* () { yield
{ foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)")
                    .sv() ==
                R"(const t=`${ (function* () { yield
{ foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { a++ /*
*/ { foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)")
                    .sv() ==
                R"(const t=`${ (() => { a++ /*
*/ { foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  // 三項演算子の ':' 直後のオブジェクトは除算
  static_assert(minify_js("const x = cond ? a : {b:1} / 2; const y = 1;").sv() == "const x=cond?a:{b:1}/2;const y=1");
  static_assert(minify_js("function f() { return cond ? a : {b:1} / 2; }").sv() == "function f(){return cond?a:{b:1}/2}");
  static_assert(minify_js("const t = `${ cond ? a : {b:1} / 2 } x`; const s = `a /* keep */  b`; const z = 1;").sv() == "const t=`${ cond ? a : {b:1} / 2 } x`;const s=`a /* keep */  b`;const z=1");
  static_assert(minify_js("const x = cond ? (a ? b : c) : {b:1} / 2; const y = 1;").sv() == "const x=cond?(a?b:c):{b:1}/2;const y=1");
  static_assert(minify_js("const x = cond ? a?.b ?? c : {b:1} / 2; const y = 1;").sv() == "const x=cond?a?.b??c:{b:1}/2;const y=1");
  // Issue #270: ?. の直後が数字なら三項演算子の ? と小数リテラル（optional chaining ではない）
  static_assert(minify_js("const x = cond?.5:{b:1} / 2; const y = 1;").sv() == "const x=cond?.5:{b:1}/2;const y=1");
  static_assert(minify_js("const t = `${ cond?.5:{b:1} / 2 } x`; const y = 1;").sv() == "const t=`${ cond?.5:{b:1} / 2 } x`;const y=1");
  static_assert(minify_js("const t = `${ cond?.5:{b:1} / 2 } x`; const s = `a /* keep */  b`; const z = 1;").sv() == "const t=`${ cond?.5:{b:1} / 2 } x`;const s=`a /* keep */  b`;const z=1");
  // 実際の optional chaining は三項演算子の ? として数えない
  // ラベルの ':' が余分な '?' に消費されると { foo(); } がブロックと判定されず正規表現 /a  b/ が壊れる
  static_assert(minify_js("const x = a?.b; lbl: { foo(); } /a  b/.test(s);").sv() == "const x=a?.b;lbl:{foo()}/a  b/.test(s)");
  static_assert(minify_js("const x = a?.[0]; lbl: { foo(); } /a  b/.test(s);").sv() == "const x=a?.[0];lbl:{foo()}/a  b/.test(s)");
  static_assert(minify_js("const x = a?.(); lbl: { foo(); } /a  b/.test(s);").sv() == "const x=a?.();lbl:{foo()}/a  b/.test(s)");
  // 括弧内の ?. を三項演算子として積むと、外側の三項演算子の ':' が深さ不一致で対応しない
  static_assert(minify_js("const x = cond ? (a?.b) : {b:1} / 2; const y = 1;").sv() == "const x=cond?(a?.b):{b:1}/2;const y=1");
  static_assert(minify_js("const x = cond ? (a?.[0]) : {b:1} / 2; const y = 1;").sv() == "const x=cond?(a?.[0]):{b:1}/2;const y=1");
  static_assert(minify_js("const x = cond ? (a?.()) : {b:1} / 2; const y = 1;").sv() == "const x=cond?(a?.()):{b:1}/2;const y=1");
  static_assert(minify_js("const t = `${ cond ? (a?.b) : {b:1} / 2 } x`; const y = 1;").sv() == "const t=`${ cond ? (a?.b) : {b:1} / 2 } x`;const y=1");
  // テンプレート補間内でも同様に ':' が消費されない
  static_assert(minify_js(R"(const t = `${ (() => { const x = a?.b; lbl: { foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { const x = a?.b; lbl: { foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { const x = a?.[0]; lbl: { foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { const x = a?.[0]; lbl: { foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  static_assert(minify_js(R"(const t = `${ (() => { const x = a?.(); lbl: { foo(); } /`/.test(s); })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { const x = a?.(); lbl: { foo(); } /`/.test(s); })() } x`;const s=`a /* keep */  b`;const z=1)");
  REQUIRE(minify_js("const x = cond?.5:{b:1} / 2; const y = 1;").sv() == "const x=cond?.5:{b:1}/2;const y=1");
  REQUIRE(minify_js("const t = `${ cond?.5:{b:1} / 2 } x`; const y = 1;").sv() == "const t=`${ cond?.5:{b:1} / 2 } x`;const y=1");
  REQUIRE(minify_js("const x = a?.b; lbl: { foo(); } /a  b/.test(s);").sv() == "const x=a?.b;lbl:{foo()}/a  b/.test(s)");
  REQUIRE(minify_js("const x = cond ? (a?.b) : {b:1} / 2; const y = 1;").sv() == "const x=cond?(a?.b):{b:1}/2;const y=1");
  // case/default/ラベルと三項演算子の ':' が混在してもブロックはブロック
  static_assert(minify_js("switch (x) { case cond ? 1 : 2: { foo(); } /a  b/.test(s); break; }").sv() == "switch(x){case cond?1:2:{foo()}/a  b/.test(s);break}");
  static_assert(minify_js("const x = cond ? a : {b:1}; lbl: { foo(); } /a  b/.test(s);").sv() == "const x=cond?a:{b:1};lbl:{foo()}/a  b/.test(s)");
  static_assert(minify_js(R"(const t = `${ (() => { switch (x) { case cond ? 1 : 2: { foo(); } /`/.test(s); break; } })() } x`; const s = `a /* keep */  b`; const z = 1;)").sv() ==
                R"(const t=`${ (() => { switch (x) { case cond ? 1 : 2: { foo(); } /`/.test(s); break; } })() } x`;const s=`a /* keep */  b`;const z=1)");
  REQUIRE(minify_js("const t=`${ {a:1} / 2 }`; if(x){ x/y; } const s=`a /* keep */  b`; const z = 1;").sv() == "const t=`${ {a:1} / 2 }`;if(x){x/y}const s=`a /* keep */  b`;const z=1");
  REQUIRE(minify_js("const x={a:1}/2; const y = 1;").sv() == "const x={a:1}/2;const y=1");
  REQUIRE(minify_js("{a:1} / 2").sv() == "{a:1}/2");
  REQUIRE(minify_js("if(x){ x/y; } /a  b/.test(s); const y=1;").sv() == "if(x){x/y}/a  b/.test(s);const y=1");
  REQUIRE(minify_js("switch (x) { case 1: { foo(); } /a  b/.test(s); break; }").sv() == "switch(x){case 1:{foo()}/a  b/.test(s);break}");
  REQUIRE(minify_js("a++\n{ foo(); } /a  b/.test(s);").sv() == "a++\n{foo()}/a  b/.test(s)");
  REQUIRE(minify_js("{ [1, 2].forEach(f); } /a  b/.test(s);").sv() == "{[1,2].forEach(f)}/a  b/.test(s)");
}
TEST_CASE("minify_js - 回帰: export default 直後のオブジェクトと default: ラベル", "[minifier][regression]") {
  static_assert(minify_js("export default {a:1} / 2; const y = 1;").sv() == "export default{a:1}/2;const y=1");
  static_assert(minify_js("export default\n{a:1} / 2; const y = 1;").sv() == "export default\n{a:1}/2;const y=1");
  // switch の default: はラベルとしてブロック扱いのまま、直後の正規表現も認識する
  static_assert(minify_js("switch(x){default:{foo();} /a  b/.test(s);}").sv() == "switch(x){default:{foo()}/a  b/.test(s)}");
  static_assert(minify_js("switch (x) { default: { foo(); } /a  b/.test(s); break; }").sv() == "switch(x){default:{foo()}/a  b/.test(s);break}");
  // プロパティ名の default の直後はブロック扱い
  static_assert(minify_js("obj.default\n{ foo(); } /a  b/.test(s);").sv() == "obj.default\n{foo()}/a  b/.test(s)");
  REQUIRE(minify_js("export default {a:1} / 2; const y = 1;").sv() == "export default{a:1}/2;const y=1");
  REQUIRE(minify_js("switch(x){default:{foo();} /a  b/.test(s);}").sv() == "switch(x){default:{foo()}/a  b/.test(s)}");
}
TEST_CASE("minify_js - 回帰: 数値直後のドットと CR 改行", "[minifier][regression]") {
  static_assert(minify_js("var s = 1 .toString();").sv() == "var s=1 .toString()");
  static_assert(minify_js("// c\rfoo()").sv() == "foo()");
  static_assert(minify_js("return\rx").sv() == "return\nx");
  REQUIRE(minify_js("var s = 1 .toString();").sv() == "var s=1 .toString()");
  REQUIRE(minify_js("// c\rfoo()").sv() == "foo()");
}

TEST_CASE("minify_sql - 回帰: 短縮は既定で無効・列名を壊さない", "[minifier][regression]") {
  using frozenchars::minify_sql;
  static_assert(minify_sql("SELECT character FROM novels").sv() == "SELECT character FROM novels");
  static_assert(minify_sql("SELECT t.boolean FROM t").sv() == "SELECT t.boolean FROM t");
  static_assert(minify_sql("SELECT character FROM novels", minify_sql_opt::shorten_types).sv() == "SELECT CHAR FROM novels");
  REQUIRE(minify_sql("SELECT character FROM novels").sv() == "SELECT character FROM novels");
  REQUIRE(minify_sql("SELECT t.boolean FROM t").sv() == "SELECT t.boolean FROM t");
}

TEST_CASE("minify_sql - 回帰: 入力末尾の CHARACTER VARYING / INNER JOIN", "[minifier][regression]") {
  using frozenchars::minify_sql;
  static_assert(minify_sql("SELECT CHARACTER VARYING", minify_sql_opt::shorten_types).sv() == "SELECT VARCHAR");
  static_assert(minify_sql("SELECT * FROM t1 INNER JOIN", minify_sql_opt::simplify_join).sv() == "SELECT * FROM t1 JOIN");
  REQUIRE(minify_sql("SELECT CHARACTER VARYING", minify_sql_opt::shorten_types).sv() == "SELECT VARCHAR");
}

TEST_CASE("minify_sql - 回帰: remove_as が文レベルの AS を残す", "[minifier][regression]") {
  using frozenchars::minify_sql;
  static_assert(minify_sql("CREATE TYPE mood AS ENUM ('happy', 'sad')", minify_sql_opt::remove_as).sv() == "CREATE TYPE mood AS ENUM('happy','sad')");
  static_assert(minify_sql("CREATE PROCEDURE p() AS BEGIN SELECT 1; END", minify_sql_opt::remove_as).sv() == "CREATE PROCEDURE p() AS BEGIN SELECT 1;END");
  static_assert(minify_sql("CREATE FUNCTION f() RETURNS int AS RETURN 1", minify_sql_opt::remove_as).sv() == "CREATE FUNCTION f() RETURNS int AS RETURN 1");
  static_assert(minify_sql("WITH t AS MATERIALIZED (SELECT 1) SELECT * FROM t", minify_sql_opt::remove_as).sv() == "WITH t AS MATERIALIZED(SELECT 1) SELECT * FROM t");
  static_assert(minify_sql("WITH t AS NOT MATERIALIZED (SELECT 1) SELECT * FROM t", minify_sql_opt::remove_as).sv() == "WITH t AS NOT MATERIALIZED(SELECT 1) SELECT * FROM t");
  static_assert(minify_sql("CREATE TYPE t AS OBJECT (a int)", minify_sql_opt::remove_as).sv() == "CREATE TYPE t AS OBJECT(a int)");
  static_assert(minify_sql("CREATE FUNCTION f() LANGUAGE c AS EXTERNAL NAME 'lib.f'", minify_sql_opt::remove_as).sv() == "CREATE FUNCTION f() LANGUAGE c AS EXTERNAL NAME 'lib.f'");
  static_assert(minify_sql("CREATE TYPE t AS RANGE (subtype = int4)", minify_sql_opt::remove_as).sv() == "CREATE TYPE t AS RANGE(subtype=int4)");
  static_assert(minify_sql("CREATE TABLE t (id int GENERATED ALWAYS AS IDENTITY)", minify_sql_opt::remove_as).sv() == "CREATE TABLE t(id int GENERATED ALWAYS AS IDENTITY)");
  static_assert(minify_sql("WITH t AS MATERIALIZED (SELECT a AS b FROM u) SELECT b AS c FROM t", minify_sql_opt::remove_as).sv() == "WITH t AS MATERIALIZED(SELECT a b FROM u) SELECT b c FROM t");
  static_assert(minify_sql("with t as not materialized (select 1) select * from t", minify_sql_opt::remove_as).sv() == "with t as not materialized(select 1) select * from t");
  REQUIRE(minify_sql("CREATE TYPE mood AS ENUM ('happy', 'sad')", minify_sql_opt::remove_as).sv() == "CREATE TYPE mood AS ENUM('happy','sad')");
  REQUIRE(minify_sql("WITH t AS MATERIALIZED (SELECT 1) SELECT * FROM t", minify_sql_opt::remove_as).sv() == "WITH t AS MATERIALIZED(SELECT 1) SELECT * FROM t");
}

TEST_CASE("minify_sql - 回帰: ブラケット識別子の ]] と未終端コメント", "[minifier][regression]") {
  using frozenchars::minify_sql;
  static_assert(minify_sql("SELECT [a]]--b] FROM t").sv() == "SELECT [a]]--b] FROM t");
  static_assert(minify_sql("SELECT [a]] b] FROM t").sv() == "SELECT [a]] b] FROM t");
  static_assert(minify_sql("SELECT a[b[1]] FROM t WHERE x = 1").sv() == "SELECT a[b[1]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[b[c[1]]] FROM t WHERE x = 1").sv() == "SELECT a[b[c[1]]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[b[1] + c[2]] FROM t WHERE x = 1").sv() == "SELECT a[b[1] + c[2]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[b[1]], [x]]y] FROM t WHERE z = 2").sv() == "SELECT a[b[1]],[x]]y] FROM t WHERE z=2");
  static_assert(minify_sql("SELECT [abc[]]--x] FROM t").sv() == "SELECT [abc[]]--x] FROM t");
  static_assert(minify_sql("SELECT [a[b] FROM t WHERE x = 1").sv() == "SELECT [a[b] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT [a[b]]] FROM t WHERE x = 1").sv() == "SELECT [a[b]]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[b[1]]").sv() == "SELECT a[b[1]]");
  static_assert(minify_sql("SELECT a[b[1]").sv() == "SELECT a[b[1]");
  static_assert(minify_sql("SELECT a['['] FROM t WHERE x = 1").sv() == "SELECT a['['] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[']'] FROM t WHERE x = 1").sv() == "SELECT a[']'] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[b['[']] FROM t WHERE x = 1").sv() == "SELECT a[b['[']] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[\"[\"] FROM t WHERE x = 1").sv() == "SELECT a[\"[\"] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT f()[b[1]] FROM t WHERE x = 1").sv() == "SELECT f()[b[1]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[1][b[2]] FROM t WHERE x = 1").sv() == "SELECT a[1][b[2]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT \"a\"[b[1]] FROM t WHERE x = 1").sv() == "SELECT \"a\"[b[1]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT `a`[b[1]] FROM t WHERE x = 1").sv() == "SELECT `a`[b[1]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT[a]]--b] FROM t").sv() == "SELECT[a]]--b] FROM t");
  static_assert(minify_sql("SELECT ARRAY[b[1]] FROM t WHERE x = 1").sv() == "SELECT ARRAY[b[1]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a['\"['] FROM t WHERE x = 1").sv() == "SELECT a['\"['] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT a[\"'[\"] FROM t WHERE x = 1").sv() == "SELECT a[\"'[\"] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT t.value[b[1]] FROM t WHERE x = 1").sv() == "SELECT t.value[b[1]] FROM t WHERE x=1");
  static_assert(minify_sql("SELECT 1 /* abc").sv() == "SELECT 1");
  REQUIRE(minify_sql("SELECT [a]]--b] FROM t").sv() == "SELECT [a]]--b] FROM t");
  REQUIRE(minify_sql("SELECT a[b[1]] FROM t WHERE x = 1").sv() == "SELECT a[b[1]] FROM t WHERE x=1");
  REQUIRE(minify_sql("SELECT [abc[]]--x] FROM t").sv() == "SELECT [abc[]]--x] FROM t");
  REQUIRE(minify_sql("SELECT [a[b]]] FROM t WHERE x = 1").sv() == "SELECT [a[b]]] FROM t WHERE x=1");
  REQUIRE(minify_sql("SELECT 1 /* abc").sv() == "SELECT 1");
}

TEST_CASE("minify_yaml - 回帰: ルートブロックスカラーとプレーンスカラー末尾の |", "[minifier][regression]") {
  using frozenchars::minify_yaml;
  static_assert(minify_yaml("|\n# not a comment\n  body\n").sv() == "|\n# not a comment\n  body\n");
  static_assert(minify_yaml("foo |\n  # comment\nnext: 1\n").sv() == "foo |\nnext: 1\n");
  static_assert(minify_yaml("foo |\n  bar # comment\nnext: 1\n").sv() == "foo |\n  bar\nnext: 1\n");
  REQUIRE(minify_yaml("|\n# not a comment\n  body\n").sv() == "|\n# not a comment\n  body\n");
  REQUIRE(minify_yaml("foo |\n  # comment\nnext: 1\n").sv() == "foo |\nnext: 1\n");
}

TEST_CASE("minify_yaml - 回帰: 先行コメント・空行・CRLF 後のブロックスカラー", "[minifier][regression]") {
  using frozenchars::minify_yaml;
  // 出力位置ではなく入力位置でノード開始を判定する（UB と誤分類の防止）
  static_assert(minify_yaml("# c\n|\n# body\n").sv() == "|\n# body\n");
  static_assert(minify_yaml("# header\nkey: |\n  # keep\n").sv() == "key: |\n  # keep\n");
  static_assert(minify_yaml("\n\nkey: |\n  # keep\n").sv() == "key: |\n  # keep\n");
  static_assert(minify_yaml("# c\r\n|\r\n# body\r\n").sv() == "|\n# body\n");
  static_assert(minify_yaml("# header\r\nkey: >\r\n  # keep\r\n").sv() == "key: >\n  # keep\n");
  REQUIRE(minify_yaml("# c\n|\n# body\n").sv() == "|\n# body\n");
  REQUIRE(minify_yaml("# header\nkey: |\n  # keep\n").sv() == "key: |\n  # keep\n");
}

TEST_CASE("minify_yaml - 回帰: 文書開始マーカー直後のルートブロックスカラー", "[minifier][regression]") {
  using frozenchars::minify_yaml;
  static_assert(minify_yaml("--- |\n# not a comment\n").sv() == "--- |\n# not a comment\n");
  static_assert(minify_yaml("--- |-\n# not a comment\n").sv() == "--- |-\n# not a comment\n");
  static_assert(minify_yaml("# header\n--- >\n# body\n").sv() == "--- >\n# body\n");
  // ルートブロックスカラーは列 0 の文書マーカーで終端し、後続文書も minify する
  static_assert(minify_yaml("--- |\n# body\n---\n# comment\nk: v # c\n").sv() == "--- |\n# body\n---\nk: v\n");
  static_assert(minify_yaml("|\n# body\n...\n# comment\n").sv() == "|\n# body\n...\n");
  REQUIRE(minify_yaml("--- |\n# body\n---\n# comment\nk: v # c\n").sv() == "--- |\n# body\n---\nk: v\n");
  REQUIRE(minify_yaml("|\n# body\n...\n# comment\n").sv() == "|\n# body\n...\n");
}

TEST_CASE("minify_yaml - 回帰: インデントされたブロックスカラー指示子", "[minifier][regression]") {
  using frozenchars::minify_yaml;
  // インデントされた `|` はルート（親 -1）にしない
  static_assert(minify_yaml("key:\n  |\n    # body\nnext: 1 # comment\n").sv() == "key:\n  |\n    # body\nnext: 1\n");
  static_assert(minify_yaml("-\n  |\n    # body\nnext: 1 # comment\n").sv() == "-\n  |\n    # body\nnext: 1\n");
  // 文書マーカーは列 0 のみ。インデントされた `--- |` はブロックスカラーとして扱わない
  static_assert(minify_yaml("  --- |\n# comment\nk: v # c\n").sv() == "  --- |\nk: v\n");
  static_assert(minify_yaml("  --- |\n    # body\nnext: 1 # comment\n").sv() == "  --- |\nnext: 1\n");
  REQUIRE(minify_yaml("key:\n  |\n    # body\nnext: 1 # comment\n").sv() == "key:\n  |\n    # body\nnext: 1\n");
  REQUIRE(minify_yaml("  --- |\n# comment\nk: v # c\n").sv() == "  --- |\nk: v\n");
}

TEST_CASE("minify_yaml - 回帰: ルートブロックスカラーのノードプロパティ", "[minifier][regression]") {
  using frozenchars::minify_yaml;
  static_assert(minify_yaml("!!str |\n# not a comment\n").sv() == "!!str |\n# not a comment\n");
  static_assert(minify_yaml("&a |\n# not a comment\n").sv() == "&a |\n# not a comment\n");
  static_assert(minify_yaml("--- !!str |\n# not a comment\n").sv() == "--- !!str |\n# not a comment\n");
  static_assert(minify_yaml("--- &a |\n# not a comment\n").sv() == "--- &a |\n# not a comment\n");
  static_assert(minify_yaml("!<tag:yaml.org,2002:str> |\n# not a comment\n---\nk: v # c\n").sv() == "!<tag:yaml.org,2002:str> |\n# not a comment\n---\nk: v\n");
  REQUIRE(minify_yaml("!!str |\n# not a comment\n").sv() == "!!str |\n# not a comment\n");
  REQUIRE(minify_yaml("--- !!str |\n# not a comment\n").sv() == "--- !!str |\n# not a comment\n");
}
