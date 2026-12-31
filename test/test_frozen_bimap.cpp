#include "catch2/catch_all.hpp"

#include <array>
#include <concepts>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "frozenchars/bimap.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

TEST_CASE("frozen_bimap inherits frozen_map lookup", "[frozen_bimap]") {
  frozen_bimap<int, "status_ok"_fs, "status_err"_fs, "status_retry"_fs> map{
    std::array<int, 3>{200, 500, 429}
  };

  REQUIRE(map.at("status_ok")->get() == 200);
  REQUIRE(map.contains("status_err"));
  REQUIRE_FALSE(map.contains("status_unknown"));
  REQUIRE(map.get("status_retry").has_value());
}

TEST_CASE("frozen_bimap by_value reverse lookup", "[frozen_bimap]") {
  frozen_bimap<int, "status_ok"_fs, "status_err"_fs, "status_retry"_fs> map{
    std::array<int, 3>{200, 500, 429}
  };

  REQUIRE(map.by_value(200) == "status_ok");
  REQUIRE(map.by_value(500) == "status_err");
  REQUIRE(map.by_value(404) == std::nullopt);
  REQUIRE(map.contains_value(429));
  REQUIRE_FALSE(map.contains_value(999));
}

TEST_CASE("frozen_bimap by_value returns first match", "[frozen_bimap]") {
  frozen_bimap<int, "first"_fs, "second"_fs> map{std::array<int, 2>{7, 7}};

  REQUIRE(map.by_value(7) == "first");
}

TEST_CASE("frozen_bimap by_value reflects mutable values", "[frozen_bimap]") {
  auto map = make_frozen_bimap<int, "a"_fs, "b"_fs>(std::array<int, 2>{1, 2});

  map["a"] = 42;
  REQUIRE(map.by_value(42) == "a");
  REQUIRE(map.by_value(1) == std::nullopt);
}

TEST_CASE("frozen_bimap make_frozen_bimap with pair entries", "[frozen_bimap]") {
  constexpr auto map = make_frozen_bimap<int, "x"_fs, "y"_fs>(
    std::pair{"x", 10},
    std::pair{"y", 20}
  );

  STATIC_CHECK(map.by_value(20) == "y");
  STATIC_CHECK(map.by_value(10) == "x");
  STATIC_CHECK(!map.contains_value(999));
}

TEST_CASE("frozen_bimap make_frozen_bimap_kv builds from compile-time kv entries", "[frozen_bimap]") {
  auto map = make_frozen_bimap_kv<int,
    kv{"ok", 200},
    kv{"error", 500}
  >();

  static_assert(std::same_as<
    decltype(map),
    frozen_bimap<int, "ok"_fs, "error"_fs>>);
  REQUIRE(map["ok"] == 200);
  REQUIRE(map.by_value(500) == "error");
}

TEST_CASE("frozen_bimap contains_all inherited from frozen_map", "[frozen_bimap]") {
  constexpr auto map = make_frozen_bimap<int, "a"_fs, "b"_fs, "c"_fs>(
    std::array<int, 3>{1, 2, 3});

  STATIC_CHECK(map.contains_all<"a"_fs, "c"_fs>());
  STATIC_CHECK(map.contains_all<>());
  STATIC_CHECK(!map.contains_all<"a"_fs, "z"_fs>());
}

TEST_CASE("frozen_bimap try_make returns frozen_bimap", "[frozen_bimap]") {
  auto result = frozen_bimap<int, "ok"_fs, "error"_fs>::try_make({200, 500});
  static_assert(std::same_as<decltype(result), std::expected<frozen_bimap<int, "ok"_fs, "error"_fs>, std::errc>>);
  REQUIRE(result.has_value());
  REQUIRE(result->by_value(500) == "error");
  REQUIRE(result->at("ok")->get() == 200);

  auto const bad = frozen_bimap<int, "ok"_fs, "error"_fs>::try_make({200});
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_bimap try_make from keyed entries", "[frozen_bimap]") {
  auto result = frozen_bimap<int, "timeout"_fs, "retry"_fs>::try_make(std::array{
      frozen_map_entry<int>{"retry", 7},
      frozen_map_entry<int>{"timeout", 30},
  });
  static_assert(std::same_as<decltype(result), std::expected<frozen_bimap<int, "timeout"_fs, "retry"_fs>, std::errc>>);
  REQUIRE(result.has_value());
  REQUIRE(result->by_value(7) == "retry");
  REQUIRE((*result)["timeout"] == 30);

  auto const unknown = frozen_bimap<int, "timeout"_fs, "retry"_fs>::try_make(std::array{
      frozen_map_entry<int>{"timeout", 30},
      frozen_map_entry<int>{"other", 5},
  });
  REQUIRE_FALSE(unknown.has_value());
  REQUIRE(unknown.error() == std::errc::invalid_argument);

  auto const duplicate = frozen_bimap<int, "timeout"_fs, "retry"_fs>::try_make(std::array{
      frozen_map_entry<int>{"timeout", 30},
      frozen_map_entry<int>{"timeout", 5},
  });
  REQUIRE_FALSE(duplicate.has_value());
  REQUIRE(duplicate.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_bimap by_value heterogeneous string lookup", "[frozen_bimap]") {
  auto const map = make_frozen_bimap<std::string, "ok"_fs, "error"_fs>(std::pair{"ok", std::string{"success"}}, std::pair{"error", std::string{"failure"}});

  REQUIRE(map.by_value(std::string_view{"failure"}) == "error");
  REQUIRE(map.by_value("success") == "ok");
  REQUIRE(map.by_value("missing") == std::nullopt);
  REQUIRE(map.contains_value(std::string_view{"success"}));
  REQUIRE(map.contains_value("failure"));
  REQUIRE_FALSE(map.contains_value("missing"));
}

namespace {
struct bimap_query {
  int v;
  constexpr operator int() const noexcept { return v; }
};
} // namespace

TEST_CASE("frozen_bimap by_value heterogeneous custom comparison", "[frozen_bimap]") {
  constexpr auto map = make_frozen_bimap<int, "a"_fs, "b"_fs>(std::array<int, 2>{1, 2});

  STATIC_CHECK(map.by_value(bimap_query{2}) == "b");
  STATIC_CHECK(map.contains_value(bimap_query{1}));
  STATIC_CHECK(!map.contains_value(bimap_query{3}));
  static_assert(noexcept(map.by_value(bimap_query{1})));
  static_assert(noexcept(map.contains_value(bimap_query{1})));
}
