#include "catch2/catch_all.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

#include "frozenchars/literals.hpp"
#include "frozenchars/map.hpp"
#include "frozenchars/multimap.hpp"
#include "frozenchars/set.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

TEST_CASE("frozen_multimap basic shape and duplicate keys", "[frozen_multimap]") {
  frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs> map{
    std::array<int, 4>{1, 2, 3, 4}
  };

  REQUIRE(map.size() == 4);
  REQUIRE(map.count("gzip") == 2);
  REQUIRE(map.count("deflate") == 1);
  REQUIRE(map.count("zstd") == 0);
  REQUIRE(map.contains("gzip"));
  REQUIRE(map.contains("br"));
  REQUIRE_FALSE(map.contains("zstd"));
}

TEST_CASE("frozen_multimap iteration is sorted order", "[frozen_multimap]") {
  frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs> map{
    std::array<int, 4>{1, 2, 3, 4}
  };
  // ソート順: br, deflate, gzip, gzip（同一キー内は宣言順）
  auto const expected = std::array<std::string_view, 4>{"br", "deflate", "gzip", "gzip"};
  auto it = map.begin();
  for (auto const& key : expected) {
    REQUIRE(it->key == key);
    ++it;
  }
  REQUIRE(it == map.end());
}

TEST_CASE("frozen_multimap equal_range over duplicate keys", "[frozen_multimap]") {
  frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs> map{
    std::array<int, 4>{1, 2, 3, 4}
  };

  auto const [first, last] = map.equal_range("gzip");
  REQUIRE(first != last);
  auto sum = 0;
  for (auto it = first; it != last; ++it) {
    sum += it->value;
  }
  REQUIRE(sum == 4);  // 1 + 3

  auto const [missing_first, missing_last] = map.equal_range("zstd");
  REQUIRE(missing_first == missing_last);
  REQUIRE(missing_first == map.end());

  // 未検出でも標準仕様どおり lower_bound == upper_bound の挿入位置を返す
  auto const [mid_first, mid_last] = map.equal_range("c");
  REQUIRE(mid_first == mid_last);
  REQUIRE(mid_first == map.lower_bound("c"));
  REQUIRE(mid_first->key == "deflate");
}

TEST_CASE("frozen_multimap lower_bound / upper_bound / count", "[frozen_multimap]") {
  frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs> map{std::array<int, 4>{1, 2, 3, 4}};
  // ソート順: br, deflate, gzip, gzip
  REQUIRE(map.lower_bound("br") == map.begin());
  REQUIRE(map.upper_bound("br") == map.lower_bound("deflate"));
  REQUIRE(map.lower_bound("gzip") == map.begin() + 2);
  REQUIRE(map.upper_bound("gzip") == map.end());
  REQUIRE(map.lower_bound("c") == map.lower_bound("c"));
  REQUIRE(map.lower_bound("c")->key == "deflate");
  REQUIRE(map.upper_bound("c") == map.lower_bound("c"));

  auto const cmap = map;
  REQUIRE(cmap.lower_bound("gzip") == cmap.begin() + 2);
  REQUIRE(cmap.upper_bound("gzip") == cmap.end());
  REQUIRE(cmap.count("gzip") == 2);
  REQUIRE(cmap.count("c") == 0);
}

TEST_CASE("frozen_multimap keyed construction assigns duplicates in declaration order", "[frozen_multimap]") {
  using Map = frozen_multimap<int, "a"_fs, "b"_fs, "a"_fs, "b"_fs, "a"_fs>;
  auto const map = Map::try_make(std::array{
      frozen_map_entry<int>{"b", 10},
      frozen_map_entry<int>{"a", 1},
      frozen_map_entry<int>{"b", 20},
      frozen_map_entry<int>{"a", 2},
      frozen_map_entry<int>{"a", 3},
  });
  REQUIRE(map.has_value());

  auto const [a_first, a_last] = map->equal_range("a");
  REQUIRE(a_last - a_first == 3);
  REQUIRE(a_first[0].second == 1);
  REQUIRE(a_first[1].second == 2);
  REQUIRE(a_first[2].second == 3);
  auto const [b_first, b_last] = map->equal_range("b");
  REQUIRE(b_last - b_first == 2);
  REQUIRE(b_first[0].second == 10);
  REQUIRE(b_first[1].second == 20);

  auto const direct = Map{std::array{
      frozen_map_entry<int>{"b", 10},
      frozen_map_entry<int>{"a", 1},
      frozen_map_entry<int>{"b", 20},
      frozen_map_entry<int>{"a", 2},
      frozen_map_entry<int>{"a", 3},
  }};
  auto const [direct_a_first, direct_a_last] = direct.equal_range("a");
  REQUIRE(direct_a_last - direct_a_first == 3);
  REQUIRE(direct_a_first[0].second == 1);
  REQUIRE(direct_a_first[1].second == 2);
  REQUIRE(direct_a_first[2].second == 3);
  auto const [direct_b_first, direct_b_last] = direct.equal_range("b");
  REQUIRE(direct_b_last - direct_b_first == 2);
  REQUIRE(direct_b_first[0].second == 10);
  REQUIRE(direct_b_first[1].second == 20);
}

TEST_CASE("frozen_multimap sorted index uses minimal element type", "[frozen_multimap]") {
  using Idx = detail::multimap_index<"a"_fs, "b"_fs, "c"_fs>;
  static_assert(std::same_as<typename decltype(Idx::sorted_indices_)::value_type, std::int8_t>);
}

TEST_CASE("frozen_multimap find / keys / keys_in_declaration_order", "[frozen_multimap]") {
  frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs> map{
    std::array<int, 4>{1, 2, 3, 4}
  };

  REQUIRE(map.find("deflate")->value == 2);
  REQUIRE(map.find("br")->value == 4);
  REQUIRE(map.find("zstd") == map.end());
  REQUIRE(map.keys()[0] == "br");
  REQUIRE(map.keys_in_declaration_order()[0] == "gzip");
  REQUIRE(map.keys_in_declaration_order()[2] == "gzip");
}

TEST_CASE("frozen_multimap values are mutable via iterator", "[frozen_multimap]") {
  auto map = frozen_multimap<int, "a"_fs, "b"_fs, "a"_fs>{std::array<int, 3>{1, 2, 3}};

  auto const [first, last] = map.equal_range("a");
  for (auto it = first; it != last; ++it) {
    it->value += 10;
  }
  REQUIRE(map.find("a")->value == 11);
}

TEST_CASE("frozen_multimap initializer_list constructor", "[frozen_multimap]") {
  frozen_multimap<int, "a"_fs, "b"_fs, "a"_fs> map{1, 2, 3};

  REQUIRE(map.count("a") == 2);
  REQUIRE(map.find("b")->value == 2);
}

TEST_CASE("frozen_multimap make_frozen_multimap with pair entries", "[frozen_multimap]") {
  constexpr auto map = make_frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs>(
    std::pair{"gzip", 1},
    std::pair{"deflate", 2},
    std::pair{"gzip", 3}
  );

  STATIC_CHECK(map.count("gzip") == 2);
  STATIC_CHECK(map.count("deflate") == 1);
  STATIC_CHECK(map.equal_range("gzip").first->value == 1);
}

TEST_CASE("frozen_multimap at returns first value for key", "[frozen_multimap]") {
  frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs> map{
    std::array<int, 4>{1, 2, 3, 4}
  };

  REQUIRE(map.at("gzip")->get() == 1);     // 重複キーはソート順で最初の値
  REQUIRE(map.at("br")->get() == 4);
  REQUIRE(std::as_const(map).at("deflate")->get() == 2);
  auto const miss = map.at("zstd");
  REQUIRE_FALSE(miss.has_value());
  REQUIRE(miss.error() == std::errc::invalid_argument);

  (*map.at("br")).get() = 44;
  REQUIRE(map.at("br")->get() == 44);
}

TEST_CASE("frozen_multimap contains_all", "[frozen_multimap]") {
  constexpr auto map = make_frozen_multimap<int, "a"_fs, "b"_fs, "a"_fs>(
    std::array<int, 3>{1, 2, 3});

  STATIC_CHECK(map.contains_all<"a"_fs, "b"_fs>());
  STATIC_CHECK(map.contains_all<>());
  STATIC_CHECK(!map.contains_all<"a"_fs, "z"_fs>());
}

TEST_CASE("frozen_multimap iterators model random_access_iterator", "[frozen_multimap]") {
  using Map = frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs>;
  static_assert(std::random_access_iterator<Map::iterator>);
  static_assert(std::random_access_iterator<Map::const_iterator>);
  static_assert(std::same_as<typename Map::iterator::iterator_category, std::input_iterator_tag>);
  static_assert(std::same_as<typename Map::const_iterator::iterator_category, std::input_iterator_tag>);
  static_assert(std::same_as<typename Map::iterator::iterator_concept, std::random_access_iterator_tag>);
  static_assert(std::same_as<typename Map::const_iterator::iterator_concept, std::random_access_iterator_tag>);
  auto const map = Map{std::array<int, 4>{1, 2, 3, 4}};
  // ソート順: br(4), deflate(2), gzip(1), gzip(3)
  REQUIRE(map.begin()[0].second == 4);
  REQUIRE(map.begin()[2].first == "gzip");
  REQUIRE(map.begin()[3].second == 3);
}

TEST_CASE("frozen_multimap iterator converts to const_iterator and compares across types", "[frozen_multimap]") {
  using Map = frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs>;
  static_assert(std::convertible_to<Map::iterator, Map::const_iterator>);
  static_assert(!std::convertible_to<Map::const_iterator, Map::iterator>);
  auto map = Map{std::array<int, 4>{1, 2, 3, 4}};
  Map::const_iterator ci = map.begin();
  REQUIRE(ci == map.begin());
  REQUIRE(map.begin() == ci);
  REQUIRE(map.cbegin() == map.begin());
  REQUIRE(map.end() == map.cend());
  REQUIRE_FALSE(map.begin() == map.cend());
  REQUIRE(map.cend() - map.begin() == 4);
  REQUIRE(map.begin() < map.cend());
  REQUIRE((map.cbegin() <=> map.end()) < 0);
  REQUIRE(ci->first == "br");
  REQUIRE(ci->second == 4);
  REQUIRE(ci->first == (*ci).first);
  REQUIRE(ci->second == (*ci).second);
}

TEST_CASE("frozen_multimap iterator comparisons are constrained to related iterators", "[frozen_multimap]") {
  using Map = frozen_multimap<int, "a"_fs, "b"_fs>;
  using OtherValueMap = frozen_multimap<double, "a"_fs, "b"_fs>;
  using OtherMap = frozen_map<int, "a"_fs, "b"_fs>;
  using OtherSet = frozen_set<"a"_fs, "b"_fs>;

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

  static_assert(!std::equality_comparable_with<Map::iterator, OtherMap::iterator>);
  static_assert(!std::equality_comparable_with<Map::const_iterator, OtherMap::const_iterator>);
  static_assert(!std::sized_sentinel_for<OtherMap::iterator, Map::iterator>);
  static_assert(!std::sized_sentinel_for<Map::iterator, OtherMap::iterator>);
  static_assert(!std::equality_comparable_with<Map::iterator, OtherSet::iterator>);
  static_assert(!std::sized_sentinel_for<OtherSet::iterator, Map::iterator>);
  static_assert(!std::sized_sentinel_for<Map::iterator, OtherSet::iterator>);
}

TEST_CASE("frozen_multimap reference key is const", "[frozen_multimap]") {
  using Map = frozen_multimap<int, "a"_fs, "b"_fs>;
  static_assert(std::same_as<typename Map::reference, std::pair<std::string_view const, int&>>);
  static_assert(std::same_as<typename Map::const_reference, std::pair<std::string_view const, int const&>>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Map::iterator>().operator->()->first), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Map::iterator>().operator->()->key), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Map::const_iterator>().operator->()->first), std::string_view>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Map::const_iterator>().operator->()->key), std::string_view>);
  static_assert(std::is_assignable_v<decltype(std::declval<Map::iterator>().operator->()->second), int>);
  static_assert(!std::is_assignable_v<decltype(std::declval<Map::const_iterator>().operator->()->second), int>);
}

TEST_CASE("frozen_multimap keyed initialization rejects unknown keys", "[frozen_multimap]") {
  auto const bad = frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs>::try_make(
    std::array{
      frozen_map_entry<int>{"gzip", 1},
      frozen_map_entry<int>{"deflate", 2},
      frozen_map_entry<int>{"other", 3},
    });
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_multimap keyed initialization rejects placement failure", "[frozen_multimap]") {
  // "gzip" は 2 スロットしかないため、3 個目は配置できず invalid_argument になる
  auto const bad = frozen_multimap<int, "gzip"_fs, "deflate"_fs, "gzip"_fs>::try_make(
    std::array{
      frozen_map_entry<int>{"gzip", 1},
      frozen_map_entry<int>{"gzip", 2},
      frozen_map_entry<int>{"gzip", 3},
    });
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}

TEST_CASE("frozen_multimap initializer_list initialization rejects wrong size", "[frozen_multimap]") {
  auto const bad = frozen_multimap<std::string, "gzip"_fs, "deflate"_fs, "gzip"_fs, "br"_fs>::try_make(
    {"1", "2"});
  REQUIRE_FALSE(bad.has_value());
  REQUIRE(bad.error() == std::errc::invalid_argument);
}
