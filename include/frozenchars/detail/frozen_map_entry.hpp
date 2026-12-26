#pragma once

#include <cstddef>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace frozenchars {

namespace detail {

/**
 * @brief 要素が tuple_size==2 の pair-like かを判定するコンセプト
 */
template <typename EntryLike>
concept PairLikeEntry = requires {
  typename std::tuple_size<std::remove_cvref_t<EntryLike>>::type;
  requires std::tuple_size_v<std::remove_cvref_t<EntryLike>> == 2;
};

/**
 * @brief pair-like 要素から指定位置の値を取得する（ADL 経由の get を使用）
 *
 * @tparam Index 取得する位置（0=キー, 1=値）
 * @tparam EntryLike 要素の型
 * @param entry 要素
 * @return decltype(auto) 該当位置の値への参照
 */
template <std::size_t Index, typename EntryLike>
constexpr decltype(auto) pair_like_get(EntryLike&& entry) {
  using std::get;
  return get<Index>(std::forward<EntryLike>(entry));
}

} // namespace detail

/**
 * @brief 固定長マップ系がエントリを受け取る際に使う 1 要素（キーと値のペア）
 *
 * frozen_map / frozen_multimap / frozen_bimap / frozen_trie_map が共通して使う。
 *
 * @tparam T 値の型
 */
template <typename T>
struct frozen_map_entry {
  std::string_view key;  // キー文字列（FrozenString のビュー）
  T value;               // 対応する値
};

/**
 * @brief frozen_map_entry の指定位置の要素を取得する（構造化束縛・ADL 用）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam T 値の型
 * @param entry 左辺値のエントリ
 * @return decltype(auto) 該当要素への参照
 */
template <std::size_t I, typename T>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(frozen_map_entry<T>& entry) noexcept {
  if constexpr (I == 0)
    return (entry.key);
  else
    return (entry.value);
}

/**
 * @brief frozen_map_entry の指定位置の要素を取得する（const 左辺値版）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam T 値の型
 * @param entry const 左辺値のエントリ
 * @return decltype(auto) 該当要素への const 参照
 */
template <std::size_t I, typename T>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(frozen_map_entry<T> const& entry) noexcept {
  if constexpr (I == 0)
    return (entry.key);
  else
    return (entry.value);
}

/**
 * @brief frozen_map_entry の指定位置の要素を取得する（右辺値版）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam T 値の型
 * @param entry 右辺値のエントリ
 * @return decltype(auto) 該当要素への参照（値型はムーブ、参照型は参照を維持）
 */
template <std::size_t I, typename T>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(frozen_map_entry<T>&& entry) noexcept {
  if constexpr (I == 0)
    return std::move(entry.key);
  else
    return std::forward<T>(entry.value);
}

/**
 * @brief frozen_map_entry の指定位置の要素を取得する（const 右辺値版）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam T 値の型
 * @param entry const 右辺値のエントリ
 * @return decltype(auto) 該当要素への const 参照（参照型は参照を維持）
 */
template <std::size_t I, typename T>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(frozen_map_entry<T> const&& entry) noexcept {
  if constexpr (I == 0)
    return std::move(entry.key);
  else
    return static_cast<T const&&>(entry.value);
}

} // namespace frozenchars

namespace std {

/// @brief frozen_map_entry を 2 要素の tuple-like として扱うための特殊化
template <typename T>
struct tuple_size<frozenchars::frozen_map_entry<T>> : integral_constant<size_t, 2> {};

/// @brief frozen_map_entry の指定位置の型（0=キー, 1=値）
template <size_t I, typename T>
  requires(I < 2)
struct tuple_element<I, frozenchars::frozen_map_entry<T>> {
  using type = conditional_t<I == 0, string_view, T>;
};

} // namespace std
