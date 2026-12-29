#include "catch2/catch_all.hpp"

#include <regex>

#include "frozenchars/ops.hpp"

/** @brief 正規表現コメント除去（remove_regex_comment）のテスト。 */

using namespace frozenchars;
using namespace frozenchars::literals;

TEST_CASE("remove_regex_comment removes extended-mode whitespace and comments") {
  auto constexpr pattern = remove_regex_comment(
    "(?x)^ a\\ b\\# [ # ] c # trailing comment\n $"_fs
  );

  static_assert(pattern.sv() == "^a\\ b\\#[ # ]c$");
  REQUIRE(pattern.sv() == "^a\\ b\\#[ # ]c$");

  auto const re = std::regex{std::string{pattern.sv()}};
  REQUIRE(std::regex_match("a b# c", re));
  REQUIRE_FALSE(std::regex_match("abc", re));
}

TEST_CASE("remove_regex_comment handles leading ] and POSIX classes") {
  static_assert(remove_regex_comment("[]#]"_fs).sv() == "[]#]");
  static_assert(remove_regex_comment("[^]#]"_fs).sv() == "[^]#]");
  static_assert(remove_regex_comment("[[:alpha:] ]"_fs).sv() == "[[:alpha:] ]");
  static_assert(remove_regex_comment("[[:alpha:] #]"_fs).sv() == "[[:alpha:] #]");
  static_assert(remove_regex_comment("[[.ch.] # ]"_fs).sv() == "[[.ch.] # ]");
  static_assert(remove_regex_comment("[[=a=] # ]"_fs).sv() == "[[=a=] # ]");
  static_assert(remove_regex_comment("[]#] # comment"_fs).sv() == "[]#]");
  static_assert(remove_regex_comment("[^]#] # comment"_fs).sv() == "[^]#]");
  static_assert(remove_regex_comment("[^^] # comment"_fs).sv() == "[^^]");
  static_assert(remove_regex_comment("[^[:alpha:]] # comment"_fs).sv() == "[^[:alpha:]]");
  static_assert(remove_regex_comment("[[:alpha:] ] # comment"_fs).sv() == "[[:alpha:] ]");
  static_assert(remove_regex_comment("[[.].] #] # comment"_fs).sv() == "[[.].] #]");
  static_assert(remove_regex_comment("[[=]=] #] # comment"_fs).sv() == "[[=]=] #]");
  static_assert(remove_regex_comment("[[:] # comment"_fs).sv() == "[[:]");
  static_assert(remove_regex_comment("[[:a] # comment"_fs).sv() == "[[:a]");
  static_assert(remove_regex_comment("[[:a] [[:digit:]]"_fs).sv() == "[[:a][[:digit:]]");
  static_assert(remove_regex_comment("[[.] [[.a.]]"_fs).sv() == "[[.][[.a.]]");
  static_assert(remove_regex_comment("[[=] [[=a=]]"_fs).sv() == "[[=][[=a=]]");
  static_assert(remove_regex_comment("[[.] # comment .]\n a"_fs).sv() == "[[.]a");
}

TEST_CASE("remove_regex_comment NTTP shrinks the normalized pattern") {
  static constexpr auto source = "(?x)a  # comment\n b"_fs;
  auto constexpr pattern = remove_regex_comment<source>();

  static_assert(std::same_as<std::remove_cvref_t<decltype(pattern)>, FrozenString<3>>);
  static_assert(pattern.sv() == "ab");
  REQUIRE(pattern.sv() == "ab");
}

TEST_CASE("remove_regex_comment strips the full required whitespace set without a prefix") {
  auto constexpr pattern = remove_regex_comment("a \t\r\f\n b # comment\n c"_fs);

  static_assert(pattern.sv() == "abc");
  REQUIRE(pattern.sv() == "abc");
}

TEST_CASE("remove_regex_comment strips an end-of-pattern comment without a trailing newline") {
  auto constexpr pattern = remove_regex_comment("(?x)foo # trailing comment"_fs);

  static_assert(pattern.sv() == "foo");
  REQUIRE(pattern.sv() == "foo");
}

TEST_CASE("remove_regex_comment pipe adaptor normalizes an extended regex pattern") {
  namespace fops = frozenchars::ops;

  auto constexpr pattern = "(?x)^ a\\ b\\# [ # ] c # trailing comment\n $"_fs | fops::remove_regex_comment;

  static_assert(pattern.sv() == "^a\\ b\\#[ # ]c$");
  REQUIRE(pattern.sv() == "^a\\ b\\#[ # ]c$");
}

TEST_CASE("remove_regex_comment handles inline comments and leading (?x)") {
  static_assert(remove_regex_comment("(?# inline)abc"_fs).sv() == "abc");
  static_assert(remove_regex_comment("a(?# inline)b(?# c\\)d)e"_fs).sv() == "abe");
  static_assert(remove_regex_comment("\n  (?x)\n  a b\n"_fs).sv() == "ab");
  static_assert(remove_regex_comment("  (?x) a b"_fs).sv() == "ab");
  static_assert(remove_regex_comment("a\vb"_fs).sv() == "ab");
}

