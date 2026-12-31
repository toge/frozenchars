#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

#include "map.hpp"

namespace frozenchars {

/**
 * @brief キー・値の両方向で探索できる連想コンテナ（frozen bimap）
 *
 * キー側は frozen_map の O(1) ハッシュ探索を継承し、値側は O(n) の線形走査で逆引きする。
 * 値→キー逆引きは mutable な値変更後の検索が必要となるため、実行時の線形走査で
 * 先頭一致（同じ値が複数ある場合は最初のキー）を返す。キー集合は NTTP で固定のため
 * ループ回数は要素数で決まる。
 *
 * @tparam T 値の型
 * @tparam Keys キー列（FrozenString NTTP、重複不可）
 */
template <typename T, FrozenString... Keys>
class frozen_bimap : public frozen_map<T, Keys...> {
  static_assert(sizeof...(Keys) > 0, "frozen_bimap requires at least one key");
  static_assert(!detail::has_duplicate_keys<Keys...>(), "frozen_bimap keys must be unique");

public:
  using frozen_map<T, Keys...>::frozen_map;

  /**
   * @brief 値から対応するキーを逆引きする（先頭一致のみ）
   *
   * @tparam U 検索値の型（T と異種比較可能な型、例: T = std::string に std::string_view）
   * @param value 検索する値
   * @return std::optional<std::string_view> 対応するキー、未検出は std::nullopt
   */
  template <typename U = T>
    requires std::equality_comparable_with<T const&, U const&>
  [[nodiscard]] constexpr auto by_value(U const& value) const noexcept(noexcept(static_cast<bool>(std::declval<T const&>() == std::declval<U const&>()))) -> std::optional<std::string_view> {
    auto const& vals = this->values_ref();
    for (std::size_t i = 0; i < vals.size(); ++i) {
      if (vals[i] == value) {
        return this->key_view_at(i);
      }
    }
    return std::nullopt;
  }

  /**
   * @brief 値が存在するかを判定する
   *
   * @tparam U 検索値の型（T と異種比較可能な型、例: T = std::string に std::string_view）
   * @param value 検索する値
   * @return bool 存在すれば true
   */
  template <typename U = T>
    requires std::equality_comparable_with<T const&, U const&>
  [[nodiscard]] constexpr auto contains_value(U const& value) const noexcept(noexcept(static_cast<bool>(std::declval<T const&>() == std::declval<U const&>()))) -> bool {
    return by_value(value).has_value();
  }

  /**
   * @brief 初期化リストから構築する（要素数はキー数と一致が必要）
   * @param values キー順に対応する値の初期化リスト
   * @return std::expected<frozen_bimap, std::errc> 構築結果。要素数不一致は std::errc::invalid_argument
   */
  static constexpr auto try_make(std::initializer_list<T> values) noexcept(std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_move_constructible_v<T>) -> std::expected<frozen_bimap, std::errc>
    requires std::constructible_from<T, T const&>
  {
    auto result = frozen_map<T, Keys...>::try_make(values);
    if (!result) {
      return std::unexpected(result.error());
    }
    return frozen_bimap{std::move(*result)};
  }

  /**
   * @brief キー・値エントリ配列から構築する（キー一致で配置）
   * @param entries キー・値ペアの配列
   * @return std::expected<frozen_bimap, std::errc> 構築結果。未知キー・重複・欠落は std::errc::invalid_argument
   */
  static constexpr auto try_make(std::array<frozen_map_entry<T>, sizeof...(Keys)> entries) noexcept(std::is_nothrow_move_constructible_v<T>) -> std::expected<frozen_bimap, std::errc> {
    auto result = frozen_map<T, Keys...>::try_make(std::move(entries));
    if (!result) {
      return std::unexpected(result.error());
    }
    return frozen_bimap{std::move(*result)};
  }

private:
  /**
   * @brief frozen_map から frozen_bimap を構築する（try_make 内部用）
   * @param base 構築済みの frozen_map
   */
  explicit constexpr frozen_bimap(frozen_map<T, Keys...>&& base) noexcept(std::is_nothrow_move_constructible_v<T>) : frozen_map<T, Keys...>(std::move(base)) {}
};

/**
 * @brief 値配列から frozen_bimap を構築する
 *
 * @tparam T 値の型
 * @tparam Keys キー列（FrozenString NTTP）
 * @param values キー順に対応する値の配列
 * @return frozen_bimap<T, Keys...> 構築されたバイマップ
 */
template <typename T, FrozenString... Keys>
constexpr auto make_frozen_bimap(std::array<T, sizeof...(Keys)> values) -> frozen_bimap<T, Keys...> {
  return frozen_bimap<T, Keys...>{std::move(values)};
}

/**
 * @brief pair-like 要素群から frozen_bimap を構築する
 *
 * @tparam T 値の型
 * @tparam Keys キー列（FrozenString NTTP）
 * @tparam Entries 要素の型パラメータパック
 * @param entries キー・値ペアの要素群
 * @return frozen_bimap<T, Keys...> 構築されたバイマップ
 */
template <typename T, FrozenString... Keys, typename... Entries>
  requires((detail::PairLikeEntry<Entries> && ...) && (std::convertible_to<decltype(detail::pair_like_get<0>(std::declval<Entries&>())), std::string_view> && ...) &&
           (std::convertible_to<decltype(detail::pair_like_get<1>(std::declval<Entries &&>())), T> && ...))
constexpr auto make_frozen_bimap(Entries&&... entries) -> frozen_bimap<T, Keys...> {
  static_assert(sizeof...(Keys) == sizeof...(Entries), "make_frozen_bimap requires exactly one entry per key");
  return frozen_bimap<T, Keys...>{
      std::array<frozen_map_entry<T>, sizeof...(Keys)>{frozen_map_entry<T>{detail::pair_like_get<0>(entries), static_cast<T>(detail::pair_like_get<1>(std::forward<Entries>(entries)))}...}};
}

/**
 * @brief kv リテラル群から frozen_bimap を構築する（コンパイル時、キーは型から抽出）
 *
 * @tparam T 値の型
 * @tparam KVs kv リテラルのパラメータパック
 * @return frozen_bimap<T, ...> 構築されたバイマップ
 */
template <typename T, kv... KVs>
constexpr auto make_frozen_bimap_kv() -> frozen_bimap<T, KVs.key...> {
  return frozen_bimap<T, KVs.key...>{ std::array<T, sizeof...(KVs)>{ KVs.value... } };
}

} // namespace frozenchars
