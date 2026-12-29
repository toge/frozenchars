#include <array>
#include <tuple>
#include <utility>

#include "catch2/catch_all.hpp"
#include "frozenchars/ops.hpp"
#include "frozenchars/url.hpp"

/** @brief URL エンコード/デコード、クエリ文字列生成のテスト。 */

using namespace frozenchars;
using namespace frozenchars::literals;
namespace fops = frozenchars::ops;

TEST_CASE("URL encode") {
  SECTION("unreserved characters") {
    auto constexpr input = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~"_fs;
    auto constexpr encoded = url_encode(input);
    static_assert(encoded.sv() == "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~");
    REQUIRE(encoded.sv() == "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~");
  }

  SECTION("special characters") {
    auto constexpr input = "Hello World!"_fs;
    auto constexpr encoded = url_encode(input);
    static_assert(encoded.sv() == "Hello%20World%21");
    REQUIRE(encoded.sv() == "Hello%20World%21");
  }

  SECTION("reserved characters") {
    auto constexpr input = ":/?#[]@!$&'()*+,;="_fs;
    auto constexpr encoded = url_encode(input);
    static_assert(encoded.sv() == "%3A%2F%3F%23%5B%5D%40%21%24%26%27%28%29%2A%2B%2C%3B%3D");
    REQUIRE(encoded.sv() == "%3A%2F%3F%23%5B%5D%40%21%24%26%27%28%29%2A%2B%2C%3B%3D");
  }

  SECTION("UTF-8 characters") {
    auto constexpr input = "こんにちは"_fs;
    auto constexpr encoded = url_encode(input);
    static_assert(encoded.sv() == "%E3%81%93%E3%82%93%E3%81%AB%E3%81%A1%E3%81%AF");
    REQUIRE(encoded.sv() == "%E3%81%93%E3%82%93%E3%81%AB%E3%81%A1%E3%81%AF");
  }

  SECTION("NTTP exact size") {
    auto constexpr encoded = url_encode<"a b c"_fs>();
    static_assert(encoded.size() == 9);
    static_assert(encoded.sv() == "a%20b%20c");
    REQUIRE(encoded.sv() == "a%20b%20c");
  }
}

TEST_CASE("URL decode") {
  SECTION("basic") {
    auto constexpr input = "Hello%20World%21"_fs;
    auto constexpr decoded = url_decode(input);
    static_assert(decoded.sv() == "Hello World!");
    REQUIRE(decoded.sv() == "Hello World!");
  }

  SECTION("plus to space") {
    auto constexpr input = "a+b+c"_fs;
    auto constexpr decoded = url_decode(input);
    static_assert(decoded.sv() == "a b c");
    REQUIRE(decoded.sv() == "a b c");
  }

  SECTION("mixed case hex") {
    auto constexpr input = "%3a%2F%3f%23"_fs;
    auto constexpr decoded = url_decode(input);
    static_assert(decoded.sv() == ":/?#");
    REQUIRE(decoded.sv() == ":/?#");
  }

  SECTION("invalid percent sequences") {
    auto constexpr input = "%G1%1G%1%%"_fs;
    auto constexpr decoded = url_decode(input);
    static_assert(decoded.sv() == "%G1%1G%1%%");
    REQUIRE(decoded.sv() == "%G1%1G%1%%");
  }

  SECTION("NTTP exact size") {
    auto constexpr decoded = url_decode<"a%20b%20c"_fs>();
    static_assert(decoded.size() == 5);
    static_assert(decoded.sv() == "a b c");
    REQUIRE(decoded.sv() == "a b c");
  }
}

TEST_CASE("URL pipe adaptors") {
  auto constexpr res = "Hello World!"_fs | fops::url_encode | fops::url_decode;
  static_assert(res.sv() == "Hello World!");
  REQUIRE(res.sv() == "Hello World!");
}

TEST_CASE("URL Query String") {
  auto constexpr query_string = make_querystring(
    "key1", "value1",
    "key2", 1,
    "key3", 3.54
  );
  static_assert(query_string.sv() == "?key1=value1&key2=1&key3=3.54");
  REQUIRE(query_string.sv() == "?key1=value1&key2=1&key3=3.54");
}

TEST_CASE("URL Query String Tuples") {
  auto constexpr query_string = make_querystring(
    std::pair{"key1", "value1"},
    std::pair{"key2", "value2"},
    std::pair{"key3", "value3"}
  );
  static_assert(query_string.sv() == "?key1=value1&key2=value2&key3=value3");
  REQUIRE(query_string.sv() == "?key1=value1&key2=value2&key3=value3");
}

namespace {
// MSVC は constexpr ラムダ内の非 const 変数を consteval 関数へ渡せないため、
// 非 const タプルの検証は consteval 関数内で行う
consteval auto make_nonconst_tuple_query() {
  auto t = std::tuple{"key1", "value1", "key2", "value2"};
  return make_querystring(t);
}
} // namespace

TEST_CASE("URL Query String accepts non-const and rvalue tuples") {
  // 非 const のタプルでもタプル版オーバーロードが選ばれる（回帰）
  auto constexpr query_string = make_nonconst_tuple_query();
  static_assert(query_string.sv() == "?key1=value1&key2=value2");
  REQUIRE(query_string.sv() == "?key1=value1&key2=value2");

  auto constexpr rvalue = make_querystring(std::tuple{"key3", "value3"});
  static_assert(rvalue.sv() == "?key3=value3");
  REQUIRE(rvalue.sv() == "?key3=value3");
}

TEST_CASE("URL Query String multiple tuples and mixed pairs") {
  auto constexpr multiple_tuples = make_querystring(std::tuple{"key1", "value1"}, std::tuple{"key2", "value2"});
  static_assert(multiple_tuples.sv() == "?key1=value1&key2=value2");
  REQUIRE(multiple_tuples.sv() == "?key1=value1&key2=value2");

  // (key, value) と FreezablePair の混在を両方の順序で受け付ける
  auto constexpr scalar_then_pair = make_querystring("key1", "value1", std::pair{"key2", "value2"});
  static_assert(scalar_then_pair.sv() == "?key1=value1&key2=value2");
  REQUIRE(scalar_then_pair.sv() == "?key1=value1&key2=value2");

  auto constexpr pair_then_scalar = make_querystring(std::pair{"key1", "value1"}, "key2", "value2");
  static_assert(pair_then_scalar.sv() == "?key1=value1&key2=value2");
  REQUIRE(pair_then_scalar.sv() == "?key1=value1&key2=value2");

  auto constexpr scalar_then_tuple = make_querystring("key1", "value1", std::tuple{"key2", "value2"});
  static_assert(scalar_then_tuple.sv() == "?key1=value1&key2=value2");
  REQUIRE(scalar_then_tuple.sv() == "?key1=value1&key2=value2");

  auto constexpr tuple_then_scalar = make_querystring(std::tuple{"key1", "value1"}, "key2", "value2");
  static_assert(tuple_then_scalar.sv() == "?key1=value1&key2=value2");
  REQUIRE(tuple_then_scalar.sv() == "?key1=value1&key2=value2");

  auto constexpr scalar_then_two_pairs = make_querystring("key1", "value1", std::pair{"key2", "value2"}, std::pair{"key3", "value3"});
  static_assert(scalar_then_two_pairs.sv() == "?key1=value1&key2=value2&key3=value3");
  REQUIRE(scalar_then_two_pairs.sv() == "?key1=value1&key2=value2&key3=value3");

  auto constexpr pair_scalar_pair = make_querystring(std::pair{"key1", "value1"}, "key2", "value2", std::pair{"key3", "value3"});
  static_assert(pair_scalar_pair.sv() == "?key1=value1&key2=value2&key3=value3");
  REQUIRE(pair_scalar_pair.sv() == "?key1=value1&key2=value2&key3=value3");
}

TEST_CASE("FreezablePair is exclusive with Freezable") {
  using detail::Freezable;
  using detail::FreezablePair;
  static_assert(Freezable<std::array<char, 2>>);
  static_assert(!FreezablePair<std::array<char, 2>>);
  static_assert(FreezablePair<std::pair<char const*, char const*>>);
  static_assert(!Freezable<std::pair<char const*, char const*>>);

  // std::array<char, 2> は Freezable として 2 引数のキー・値になる
  auto constexpr query = make_querystring(std::array<char, 2>{'a', 'b'}, std::array<char, 2>{'c', 'd'});
  static_assert(query.sv() == "?ab=cd");
  REQUIRE(query.sv() == "?ab=cd");
}

TEST_CASE("URL Query String with URL encoded") {
  auto constexpr query_string = make_querystring(
    "key1", "a b:c",
    "key2", "value2",
    "key3", "value3"
  );
  static_assert(query_string.sv() == "?key1=a%20b%3Ac&key2=value2&key3=value3");
  REQUIRE(query_string.sv() == "?key1=a%20b%3Ac&key2=value2&key3=value3");
}

