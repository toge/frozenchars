#include <type_traits>

#include "catch2/catch_all.hpp"

#include "frozenchars/ops.hpp"
#include "frozenchars/path.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;
using namespace frozenchars::path;

/** @brief パス操作関数 (dirname, basename, extension, stem, join) のコンパイル時テスト。 */
TEST_CASE("path::dirname", "[path]") {
  REQUIRE(dirname(""_fs).sv() == ".");
  STATIC_CHECK(dirname("foo"_fs).sv() == ".");
  STATIC_CHECK(dirname("/"_fs).sv() == "/");
  STATIC_CHECK(dirname("/usr"_fs).sv() == "/");
  STATIC_CHECK(dirname("/usr/bin"_fs).sv() == "/usr");
  STATIC_CHECK(dirname("/usr/bin/gcc"_fs).sv() == "/usr/bin");
  STATIC_CHECK(dirname("usr/local/bin"_fs).sv() == "usr/local");
  // 末尾の '/' は無視する
  STATIC_CHECK(dirname("foo/"_fs).sv() == ".");
  STATIC_CHECK(dirname("foo//"_fs).sv() == ".");
  STATIC_CHECK(dirname("/usr/bin/"_fs).sv() == "/usr");
  STATIC_CHECK(dirname("///"_fs).sv() == "/");
  // 区切り直前の連続スラッシュを残さない
  STATIC_CHECK(dirname("a//b"_fs).sv() == "a");
  STATIC_CHECK(dirname("a///b"_fs).sv() == "a");
  STATIC_CHECK(dirname("//b"_fs).sv() == "/");
  STATIC_CHECK(dirname("///b"_fs).sv() == "/");
}

TEST_CASE("path::basename", "[path]") {
  STATIC_CHECK(basename(""_fs).sv() == "");
  STATIC_CHECK(basename("foo"_fs).sv() == "foo");
  STATIC_CHECK(basename("/"_fs).sv() == "/");
  STATIC_CHECK(basename("/usr"_fs).sv() == "usr");
  STATIC_CHECK(basename("/usr/bin"_fs).sv() == "bin");
  STATIC_CHECK(basename("usr/local/bin"_fs).sv() == "bin");
  STATIC_CHECK(basename("foo/"_fs).sv() == "foo");
  STATIC_CHECK(basename("foo//"_fs).sv() == "foo");
  STATIC_CHECK(basename("a/b/"_fs).sv() == "b");
  STATIC_CHECK(basename("///"_fs).sv() == "/");
}

TEST_CASE("path::extension", "[path]") {
  STATIC_CHECK(extension(""_fs).sv() == "");
  STATIC_CHECK(extension("foo"_fs).sv() == "");
  STATIC_CHECK(extension("foo.txt"_fs).sv() == ".txt");
  STATIC_CHECK(extension("foo.bar.txt"_fs).sv() == ".txt");
  STATIC_CHECK(extension(".gitignore"_fs).sv() == "");
  STATIC_CHECK(extension("/usr/bin/foo.tar.gz"_fs).sv() == ".gz");
  STATIC_CHECK(extension("noext"_fs).sv() == "");
  STATIC_CHECK(extension("foo.txt/"_fs).sv() == ".txt");
  // "." / ".." はディレクトリ参照であり拡張子ではない
  STATIC_CHECK(extension("."_fs).sv() == "");
  STATIC_CHECK(extension(".."_fs).sv() == "");
  STATIC_CHECK(extension("../"_fs).sv() == "");
}

TEST_CASE("path::stem", "[path]") {
  STATIC_CHECK(stem(""_fs).sv() == "");
  STATIC_CHECK(stem("foo"_fs).sv() == "foo");
  STATIC_CHECK(stem("foo.txt"_fs).sv() == "foo");
  STATIC_CHECK(stem("foo.bar.txt"_fs).sv() == "foo.bar");
  STATIC_CHECK(stem(".gitignore"_fs).sv() == ".gitignore");
  STATIC_CHECK(stem("/usr/bin/foo.tar.gz"_fs).sv() == "foo.tar");
  STATIC_CHECK(stem("noext"_fs).sv() == "noext");
  STATIC_CHECK(stem("foo.txt/"_fs).sv() == "foo");
  STATIC_CHECK(stem("/"_fs).sv() == "/");
  STATIC_CHECK(stem("///"_fs).sv() == "/");
  // "." / ".." はディレクトリ参照のまま返す
  STATIC_CHECK(stem("."_fs).sv() == ".");
  STATIC_CHECK(stem(".."_fs).sv() == "..");
  STATIC_CHECK(stem("../"_fs).sv() == "..");
}

TEST_CASE("path::join", "[path]") {
  STATIC_CHECK(join("usr"_fs, "bin"_fs).sv() == "usr/bin");
  STATIC_CHECK(join("/usr"_fs, "bin"_fs).sv() == "/usr/bin");
  STATIC_CHECK(join("/usr/"_fs, "bin"_fs).sv() == "/usr/bin");
  STATIC_CHECK(join("usr"_fs, "/bin"_fs).sv() == "/bin");
  STATIC_CHECK(join("a"_fs, "b"_fs, "c"_fs).sv() == "a/b/c");
  STATIC_CHECK(join("a/"_fs, "/b"_fs).sv() == "/b");
  STATIC_CHECK(join("a"_fs, ""_fs).sv() == "a");
  STATIC_CHECK(join(""_fs, "b"_fs).sv() == "b");
  STATIC_CHECK(join(""_fs, ""_fs).sv() == "");
  STATIC_CHECK(join().sv() == "");
  // 末尾・内部の連続スラッシュを正規化する
  STATIC_CHECK(join("a///"_fs, "b"_fs).sv() == "a/b");
  STATIC_CHECK(join("a///"_fs).sv() == "a/");
  STATIC_CHECK(join("a//b"_fs, "c"_fs).sv() == "a/b/c");
  STATIC_CHECK(join("a//"_fs, "b//"_fs, "c"_fs).sv() == "a/b/c");
  STATIC_CHECK(join("a/"_fs, "///b"_fs).sv() == "/b");
  STATIC_CHECK(join("a", "b").sv() == "a/b");
  // 戻り値バッファは引数サイズから算出し、2048 文字を超える要素も扱える
  static_assert(std::is_same_v<decltype(join("ab"_fs, "cd"_fs)), FrozenString<6>>);
  STATIC_CHECK(join(repeat_char<2100, 'x'>()).sv().size() == 2100);
}

TEST_CASE("path::join leaves no garbage after an absolute element", "[path]") {
  // 先行要素を破棄したとき length 以降が残ると operator== が壊れる
  constexpr auto joined = join("abcdef"_fs, "/x"_fs);
  constexpr auto expected = [] {
    auto res = std::remove_cvref_t<decltype(joined)>{};
    res.buffer[0] = '/';
    res.buffer[1] = 'x';
    res.length = 2;
    return res;
  }();
  STATIC_CHECK(joined == expected);
}

TEST_CASE("path::normalize", "[path]") {
  STATIC_CHECK(normalize("/usr/./local/../bin"_fs).sv() == "/usr/bin");
  STATIC_CHECK(normalize("a/b/../c"_fs).sv() == "a/c");
  STATIC_CHECK(normalize("../a"_fs).sv() == "../a");
  STATIC_CHECK(normalize("./"_fs).sv() == ".");
  STATIC_CHECK(normalize(""_fs).sv() == ".");
}
