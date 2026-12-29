#include "catch2/catch_all.hpp"
#include "frozenchars/hash.hpp"
#include "frozenchars/literals.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

/** @brief FNV-1a ハッシュ、hash_v、_hash リテラル、hash_combine のテスト。 */

using namespace frozenchars;
using namespace frozenchars::literals;

template <typename SizeT>
concept can_fnv1a_view = requires(std::string_view s) { fnv1a<SizeT>(s); };

template <typename SizeT>
concept can_fnv1a_frozen = requires(FrozenString<6> const& fs) { fnv1a<SizeT>(fs); };

TEST_CASE("fnv1a hashing") {
  SECTION("compile-time equals run-time") {
    static_assert(fnv1a("hello") == fnv1a(std::string_view{"hello"}));
    static_assert(fnv1a("hello") != fnv1a("world"));
    REQUIRE(fnv1a("hello") == fnv1a(std::string_view{"hello"}));
  }

  SECTION("known 64-bit value") {
    static_assert(fnv1a<std::uint64_t>("hello") == 0xa430d84680aabd0bull);
    REQUIRE(fnv1a<std::uint64_t>("hello") == 0xa430d84680aabd0bull);
  }

  SECTION("known 32-bit value") {
    static_assert(fnv1a<std::uint32_t>("hello") == 0x4f9f2cabu);
    REQUIRE(fnv1a<std::uint32_t>("hello") == 0x4f9f2cabu);
  }

  SECTION("FrozenString overload") {
    auto constexpr input = "hello"_fs;
    static_assert(fnv1a(input) == fnv1a("hello"));
    static_assert(fnv1a<std::uint32_t>(input) == 0x4f9f2cabu);
    static_assert(fnv1a<std::uint64_t>(input) == 0xa430d84680aabd0bull);
    static_assert(std::is_same_v<decltype(fnv1a<std::uint32_t>(input)), std::uint32_t>);
    static_assert(std::is_same_v<decltype(fnv1a<std::uint64_t>(input)), std::uint64_t>);
    REQUIRE(fnv1a(input) == fnv1a("hello"));
    REQUIRE(fnv1a<std::uint32_t>(input) == 0x4f9f2cabu);
    REQUIRE(fnv1a<std::uint64_t>(input) == 0xa430d84680aabd0bull);
  }

  SECTION("SizeT constraints") {
    static_assert(detail::fnv1a_size_type<std::uint32_t>);
    static_assert(detail::fnv1a_size_type<std::uint64_t>);
    static_assert(!detail::fnv1a_size_type<int>);
    static_assert(!detail::fnv1a_size_type<bool>);
    static_assert(!detail::fnv1a_size_type<std::uint16_t>);
    static_assert(!detail::fnv1a_size_type<char32_t>);
    static_assert(!detail::fnv1a_size_type<wchar_t>);
    static_assert(!detail::fnv1a_size_type<std::uint32_t const>);
    static_assert(can_fnv1a_view<std::uint32_t>);
    static_assert(can_fnv1a_view<std::uint64_t>);
    static_assert(can_fnv1a_frozen<std::uint32_t>);
    static_assert(can_fnv1a_frozen<std::uint64_t>);
    static_assert(!can_fnv1a_view<int>);
    static_assert(!can_fnv1a_view<std::uint16_t>);
    static_assert(!can_fnv1a_frozen<int>);
    static_assert(!can_fnv1a_frozen<std::uint16_t>);
  }
}

TEST_CASE("hash_v and _hash literal") {
  SECTION("hash_v") {
    static_assert(hash_v<"hello"> == fnv1a("hello"));
    static_assert(hash_v<"hello"> != hash_v<"world">);
    REQUIRE(hash_v<"hello"> == fnv1a("hello"));
  }

  SECTION("_hash literal") {
    static_assert("hello"_hash == fnv1a("hello"));
    static_assert("hello"_hash != "world"_hash);
    REQUIRE("hello"_hash == fnv1a("hello"));
  }
}

TEST_CASE("string switch dispatch") {
  auto constexpr status_for = [](std::string_view const method) constexpr {
    switch (fnv1a(method)) {
    case "GET"_hash: return 200;
    case "POST"_hash: return 201;
    case "DELETE"_hash: return 204;
    default: return 405;
    }
  };

  static_assert(status_for("GET") == 200);
  static_assert(status_for("POST") == 201);
  static_assert(status_for("DELETE") == 204);
  static_assert(status_for("BREW") == 405);
  REQUIRE(status_for("GET") == 200);
  REQUIRE(status_for("BREW") == 405);
}

template <typename... Args>
concept can_hash_combine = requires(Args... args) { hash_combine(args...); };

template <typename... Args>
concept can_hash_combine_empty_pack = requires(Args... args) { hash_combine<>(args...); };

template <typename Hash, typename Value>
concept can_hash_with = requires(Hash const& h, Value const& v) {
  { h(v) } -> std::convertible_to<std::size_t>;
};

TEST_CASE("hash_combine") {
  static_assert(hash_combine(1uz, 2uz) != 1uz);
  static_assert(hash_combine(1uz, 2uz) == hash_combine(1uz, 2uz));

  // 可変長版は左から順に畳み込む
  static_assert(hash_combine(1uz, 2uz, 3uz) == hash_combine(hash_combine(1uz, 2uz), 3uz));
  REQUIRE(hash_combine(1uz, 2uz, 3uz) == hash_combine(hash_combine(1uz, 2uz), 3uz));
  static_assert(hash_combine(1uz, 2uz, 3u) == hash_combine(hash_combine(1uz, 2uz), 3uz));

  // 制約: 可変長版は 1 個以上の Rest と std::size_t への変換可能性を要求する
  static_assert(can_hash_combine<std::size_t, std::size_t>);
  static_assert(can_hash_combine<std::size_t, std::size_t, int>);
  static_assert(!can_hash_combine<std::size_t, std::size_t, std::string_view>);
  static_assert(!can_hash_combine_empty_pack<std::size_t, std::size_t>);
}

TEST_CASE("constexpr_hash functor") {
  auto constexpr hasher = constexpr_hash<std::string_view>{};
  static_assert(hasher(std::string_view{"hello"}) == fnv1a("hello"));
  REQUIRE(hasher(std::string_view{"hello"}) == fnv1a("hello"));

  // std::unordered_map 等の heterogeneous lookup 用に型を透過にする
  static_assert(std::same_as<typename constexpr_hash<std::string_view>::is_transparent, void>);
  static_assert(can_hash_with<constexpr_hash<std::string_view>, std::string_view>);
  static_assert(can_hash_with<constexpr_hash<std::string_view>, std::string>);
  static_assert(can_hash_with<constexpr_hash<std::string>, std::string_view>);
  static_assert(!can_hash_with<constexpr_hash<int>, int>);
  STATIC_CHECK(hasher(std::string{"hello"}) == fnv1a("hello"));
}
