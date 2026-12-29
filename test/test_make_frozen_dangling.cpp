#include "catch2/catch_all.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "frozenchars/bimap.hpp"
#include "frozenchars/literals.hpp"
#include "frozenchars/map.hpp"
#include "frozenchars/multimap.hpp"
#include "frozenchars/trie_map.hpp"

using namespace frozenchars;
using namespace frozenchars::literals;

namespace {

/**
 * @brief get<0> が値返しするキーを模擬し、破棄時に参照先を書き換える型。
 *
 * 一時キーの寿命がコンテナ構築完了前に切れると、キー照合で破壊済みの内容を参照する。
 * 参照先は静的なスロットなので、破棄後に読まれても未定義動作にはならない。
 */
struct TrackedKeyGuard {
  static constexpr std::size_t k_slot_count = 16;
  static constexpr std::size_t k_slot_capacity = 64;
  static inline std::array<std::array<char, k_slot_capacity>, k_slot_count> slots_{};
  static inline std::size_t next_slot_ = 0;
  static inline int live_ = 0;
  static inline int destroyed_ = 0;

  std::array<char, k_slot_capacity>* slot_;
  std::size_t length_;

  explicit TrackedKeyGuard(std::string_view key) noexcept : slot_{&slots_[next_slot_++ % k_slot_count]}, length_{key.size()} {
    if (length_ > slot_->size()) {
      std::abort();
    }
    std::fill(slot_->begin(), slot_->end(), '\0');
    std::copy_n(key.begin(), length_, slot_->begin());
    ++live_;
  }

  TrackedKeyGuard(TrackedKeyGuard const&) = delete;
  auto operator=(TrackedKeyGuard const&) -> TrackedKeyGuard& = delete;
  TrackedKeyGuard(TrackedKeyGuard&&) = delete;
  auto operator=(TrackedKeyGuard&&) -> TrackedKeyGuard& = delete;

  ~TrackedKeyGuard() noexcept {
    --live_;
    ++destroyed_;
    std::fill(slot_->begin(), slot_->end(), '#');
  }

  operator std::string_view() const noexcept { return std::string_view{slot_->data(), length_}; }

  static auto reset() noexcept -> void {
    next_slot_ = 0;
    live_ = 0;
    destroyed_ = 0;
  }
  static auto live_count() noexcept -> int { return live_; }
  static auto destroyed_count() noexcept -> int { return destroyed_; }
};

/** @brief get<0> が寿命追跡付きのキーを値返しする pair-like 入力。 */
template <typename T>
struct TrackedEntry {
  std::string key;
  T value;
};

template <std::size_t I, typename T>
decltype(auto) get(TrackedEntry<T>& entry) {
  if constexpr (I == 0) {
    return TrackedKeyGuard{entry.key};
  } else {
    return (entry.value);
  }
}

template <std::size_t I, typename T>
decltype(auto) get(TrackedEntry<T>&& entry) {
  if constexpr (I == 0) {
    return TrackedKeyGuard{entry.key};
  } else {
    return std::move(entry.value);
  }
}

/** @brief get<0> が std::string を値返しする pair-like 入力。 */
template <typename T>
struct ByValueStringEntry {
  std::string key;
  T value;
};

template <std::size_t I, typename T>
decltype(auto) get(ByValueStringEntry<T>& entry) {
  if constexpr (I == 0) {
    return std::string{entry.key};
  } else {
    return (entry.value);
  }
}

template <std::size_t I, typename T>
decltype(auto) get(ByValueStringEntry<T>&& entry) {
  if constexpr (I == 0) {
    return std::move(entry.key);
  } else {
    return std::move(entry.value);
  }
}

/** @brief get<0> が左辺値ではキーにならない pair-like 入力。キーの左辺値検査を確認する。 */
struct LvalueKeyBadEntry {
  std::string_view key;
  int value;
};

template <std::size_t I>
decltype(auto) get(LvalueKeyBadEntry& entry) {
  if constexpr (I == 0) {
    return (entry.value);
  } else {
    return (entry.value);
  }
}

template <std::size_t I>
decltype(auto) get(LvalueKeyBadEntry&& entry) {
  if constexpr (I == 0) {
    return std::move(entry.key);
  } else {
    return std::move(entry.value);
  }
}

/** @brief get<1> が右辺値では値を返さない pair-like 入力。値転送時の値カテゴリを確認する。 */
struct BadValue {};

struct CategoryValueEntry {
  std::string_view key;
  int value;
};

template <std::size_t I>
decltype(auto) get(CategoryValueEntry& entry) {
  if constexpr (I == 0) {
    return (entry.key);
  } else {
    return (entry.value);
  }
}

template <std::size_t I>
decltype(auto) get(CategoryValueEntry&& entry) {
  if constexpr (I == 0) {
    return std::move(entry.key);
  } else {
    return BadValue{};
  }
}

} // namespace

namespace std {

template <typename T>
struct tuple_size<TrackedEntry<T>> : integral_constant<std::size_t, 2> {};

template <std::size_t I, typename T>
struct tuple_element<I, TrackedEntry<T>> {
  using type = conditional_t<I == 0, std::string, T>;
};

template <typename T>
struct tuple_size<ByValueStringEntry<T>> : integral_constant<std::size_t, 2> {};

template <std::size_t I, typename T>
struct tuple_element<I, ByValueStringEntry<T>> {
  using type = conditional_t<I == 0, std::string, T>;
};

template <>
struct tuple_size<LvalueKeyBadEntry> : integral_constant<std::size_t, 2> {};

template <>
struct tuple_element<0, LvalueKeyBadEntry> {
  using type = std::string_view;
};

template <>
struct tuple_element<1, LvalueKeyBadEntry> {
  using type = int;
};

template <>
struct tuple_size<CategoryValueEntry> : integral_constant<std::size_t, 2> {};

template <>
struct tuple_element<0, CategoryValueEntry> {
  using type = std::string_view;
};

template <>
struct tuple_element<1, CategoryValueEntry> {
  using type = int;
};

} // namespace std

namespace {

template <typename Entry>
concept can_make_map_entry = requires(Entry&& entry) { make_frozen_map<int, "alpha"_fs>(std::forward<Entry>(entry)); };

} // namespace

static_assert(!can_make_map_entry<LvalueKeyBadEntry>);
static_assert(can_make_map_entry<CategoryValueEntry&>);
static_assert(!can_make_map_entry<CategoryValueEntry>);

TEST_CASE("make_frozen_map keeps temporary key alive until construction completes", "[frozen_map]") {
  TrackedKeyGuard::reset();
  auto map = make_frozen_map<int, "alpha"_fs, "beta"_fs>(TrackedEntry<int>{"beta", 22}, TrackedEntry<int>{"alpha", 11});

  REQUIRE(map["alpha"] == 11);
  REQUIRE(map["beta"] == 22);
  REQUIRE(TrackedKeyGuard::destroyed_count() == 2);
  REQUIRE(TrackedKeyGuard::live_count() == 0);
}

TEST_CASE("make_frozen_bimap keeps temporary key alive until construction completes", "[frozen_bimap]") {
  TrackedKeyGuard::reset();
  auto map = make_frozen_bimap<int, "alpha"_fs, "beta"_fs>(TrackedEntry<int>{"beta", 22}, TrackedEntry<int>{"alpha", 11});

  REQUIRE(map["alpha"] == 11);
  REQUIRE(map.by_value(22) == "beta");
  REQUIRE(TrackedKeyGuard::destroyed_count() == 2);
  REQUIRE(TrackedKeyGuard::live_count() == 0);
}

TEST_CASE("make_frozen_multimap keeps temporary key alive until construction completes", "[frozen_multimap]") {
  TrackedKeyGuard::reset();
  auto map = make_frozen_multimap<int, "alpha"_fs, "alpha"_fs>(TrackedEntry<int>{"alpha", 2}, TrackedEntry<int>{"alpha", 1});

  REQUIRE(map.count("alpha") == 2);
  REQUIRE(map.at("alpha")->get() == 2);
  REQUIRE(TrackedKeyGuard::destroyed_count() == 2);
  REQUIRE(TrackedKeyGuard::live_count() == 0);
}

TEST_CASE("make_frozen_trie_map keeps temporary key alive until construction completes", "[frozen_trie]") {
  TrackedKeyGuard::reset();
  auto map = make_frozen_trie_map<int, "alpha"_fs, "beta"_fs>(TrackedEntry<int>{"beta", 22}, TrackedEntry<int>{"alpha", 11});

  REQUIRE(map["alpha"] == 11);
  REQUIRE(map["beta"] == 22);
  REQUIRE(TrackedKeyGuard::destroyed_count() == 2);
  REQUIRE(TrackedKeyGuard::live_count() == 0);
}

TEST_CASE("make_frozen_* accept pair-like entries returning key by value std::string", "[frozen_map]") {
  auto map = make_frozen_map<int, "configuration_timeout_ms"_fs, "maximum_retry_count_param"_fs>(ByValueStringEntry<int>{"maximum_retry_count_param", 5},
                                                                                                 ByValueStringEntry<int>{"configuration_timeout_ms", 30});
  REQUIRE(map["configuration_timeout_ms"] == 30);
  REQUIRE(map["maximum_retry_count_param"] == 5);

  auto bimap = make_frozen_bimap<int, "configuration_timeout_ms"_fs, "maximum_retry_count_param"_fs>(ByValueStringEntry<int>{"maximum_retry_count_param", 5},
                                                                                                     ByValueStringEntry<int>{"configuration_timeout_ms", 30});
  REQUIRE(bimap.by_value(30) == "configuration_timeout_ms");

  auto multimap = make_frozen_multimap<int, "configuration_timeout_ms"_fs, "configuration_timeout_ms"_fs>(ByValueStringEntry<int>{"configuration_timeout_ms", 2},
                                                                                                          ByValueStringEntry<int>{"configuration_timeout_ms", 1});
  REQUIRE(multimap.count("configuration_timeout_ms") == 2);

  auto trie_map = make_frozen_trie_map<int, "configuration_timeout_ms"_fs, "maximum_retry_count_param"_fs>(ByValueStringEntry<int>{"maximum_retry_count_param", 5},
                                                                                                           ByValueStringEntry<int>{"configuration_timeout_ms", 30});
  REQUIRE(trie_map["configuration_timeout_ms"] == 30);
  REQUIRE(trie_map["maximum_retry_count_param"] == 5);
}
