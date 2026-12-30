#pragma once

#include "config.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

#include "string.hpp"
#include "trie_index.hpp"
#include "detail/frozen_map_entry.hpp"
#include "detail/indexed_iterator.hpp"

namespace frozenchars {

/**
 * @brief トライ木構造を利用したコンパイル時キー・値マップ
 * @tparam T 値の型
 * @tparam Keys キー文字列の NTTP パック
 */
template <typename T, FrozenString... Keys>
class frozen_trie_map {
  static_assert(sizeof...(Keys) > 0, "frozen_trie_map requires at least one key");
  // frozen_trie_index を即座に完全型化し、重複キー・キー数・キー長の検証を型構築時に済ませる。
  static_assert(frozen_trie_index<Keys...>::k_key_count == sizeof...(Keys), "frozen_trie_index key count mismatch");

public:
  using key_type = std::string_view;
  using mapped_type = T;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using value_type = std::pair<std::string_view const, T>;
  using reference = std::pair<std::string_view const, T&>;
  using const_reference = std::pair<std::string_view const, T const&>;

  /**
   * @brief イテレータ用の要素取り出し（宣言順のキー + 所有側の値配列）
   *
   * @tparam Owner 所有側の frozen_trie_map 型（const 修飾込み）
   * @tparam Ref 参照の値型（pair-like）
   */
  template <typename Owner, typename Ref>
  struct entry_access {
    Owner* owner{};
    /// @brief デフォルトコンストラクタ
    constexpr entry_access() noexcept = default;
    /**
     * @brief 所有側のマップポインタから構築する
     *
     * @param o 所有側のマップポインタ
     */
    constexpr entry_access(Owner* o) noexcept : owner{o} {}
    /**
     * @brief 異なる Owner / Ref 型の entry_access から変換する
     *
     * @tparam OtherOwner 変換元の Owner 型
     * @tparam OtherRef 変換元の Ref 型
     * @param other 変換元の entry_access
     */
    template <typename OtherOwner, typename OtherRef>
      requires std::convertible_to<OtherOwner*, Owner*>
    constexpr entry_access(entry_access<OtherOwner, OtherRef> const& other) noexcept : owner{other.owner} {}
    /**
     * @brief 添字 i のキーと値のペアを返す
     *
     * @param i 要素の添字
     * @return Ref キーと値への参照のペア
     */
    constexpr auto operator()(size_type i) const noexcept -> Ref { return Ref{lookup_::k_key_views_[i], owner->values_[i]}; }
  };

  using iterator = detail::indexed_iterator<value_type, entry_access<frozen_trie_map, reference>>;
  using const_iterator = detail::indexed_iterator<value_type, entry_access<frozen_trie_map const, const_reference>>;

  /** @brief キーの総数を返す */
  static constexpr auto size() noexcept -> size_type { return sizeof...(Keys); }
  /** @brief 格納可能な最大要素数（size() と同じ） */
  static constexpr auto max_size() noexcept -> size_type { return size(); }
  /** @brief 常に false（frozen_trie_map は少なくとも1つのキーを要求する） */
  static constexpr auto empty() noexcept -> bool { return false; }

  /**
   * @brief デフォルトコンストラクタ（値型がデフォルト構築可能な場合のみ）
   */
  constexpr frozen_trie_map() noexcept(std::is_nothrow_default_constructible_v<T>)
    requires std::default_initializable<T>
  = default;
  /**
   * @brief 値の配列から構築
   * @param values キー順に対応する値の配列
   */
  constexpr explicit frozen_trie_map(std::array<T, size()> values) noexcept(std::is_nothrow_move_constructible_v<T>)
    : values_{std::move(values)} {}
  /**
   * @brief キー・値エントリの配列から構築（キーの対応と重複を検証）
   * @param entries キー・値のエントリ（並び順はキー順と一致しなくてよい）
   */
  constexpr explicit frozen_trie_map(std::array<frozen_map_entry<T>, size()> entries)
    : values_{reorder_entries(std::move(entries))} {}

  /**
   * @brief キーに対応するイテレータを取得
   * @param key 検索キー
   */
  constexpr auto find(std::string_view key) noexcept -> iterator {
    auto const i = lookup_::find(key);
    return i != size() ? iterator{{this}, i} : end();
  }
  /** @brief キーに対応する const イテレータを取得 @copydoc find */
  constexpr auto find(std::string_view key) const noexcept -> const_iterator {
    auto const i = lookup_::find(key);
    return i != size() ? const_iterator{{this}, i} : end();
  }
  /**
   * @brief キーの存在確認
   * @param key 検索キー
   */
  constexpr auto contains(std::string_view key) const noexcept -> bool {
    return lookup_::find(key) != size();
  }
  /**
   * @brief キーに対応する要素数を返す（0 or 1）
   * @param key 検索キー
   */
  constexpr auto count(std::string_view key) const noexcept -> size_type {
    return lookup_::find(key) != size() ? 1uz : 0uz;
  }
  /**
   * @brief キーに対応する値への参照を取得する（未検出は expected で報告）
   * @param key 検索キー
   * @return std::expected<std::reference_wrapper<T>, std::errc> 値への参照。未検出は std::errc::invalid_argument
   */
  [[nodiscard]] constexpr auto at(std::string_view key) noexcept
    -> std::expected<std::reference_wrapper<T>, std::errc> {
    auto const i = lookup_::find(key);
    if (i != size()) [[likely]] return std::ref(values_[i]);
    return std::unexpected(std::errc::invalid_argument);
  }
  /**
   * @brief キーに対応する値への参照を取得する（const 版、未検出は expected で報告）
   * @param key 検索キー
   * @return std::expected<std::reference_wrapper<T const>, std::errc> 値への参照。未検出は std::errc::invalid_argument
   */
  [[nodiscard]] constexpr auto at(std::string_view key) const noexcept
    -> std::expected<std::reference_wrapper<T const>, std::errc> {
    auto const i = lookup_::find(key);
    if (i != size()) [[likely]] return std::cref(values_[i]);
    return std::unexpected(std::errc::invalid_argument);
  }
  /**
   * @brief キーがあればその値、なければデフォルト値を返す
   *
   * @param key 探索するキー
   * @param default_value 未検出時に返す値
   * @return T 取得した値またはデフォルト値
   */
  [[nodiscard]] constexpr auto get_value_or(std::string_view key, T const& default_value) const noexcept(std::is_nothrow_copy_constructible_v<T>) -> T {
    auto const i = lookup_::find(key);
    if (i != size()) [[likely]]
      return values_[i];
    return default_value;
  }
  /**
   * @brief 複数のキーが全て存在するかを一括判定する (consteval)
   * @details 空パックに対しては true (vacuous truth) を返す。
   */
  template <FrozenString... QueryKeys>
  [[nodiscard]] static consteval auto contains_all() noexcept -> bool {
    return ((contains_impl<QueryKeys>()) && ... && true);
  }
  /**
   * @brief 同じキー集合を持つ 2 つの frozen_trie_map の全値が等しいかを判定する
   */
  [[nodiscard]] friend constexpr auto operator==(frozen_trie_map const& lhs, frozen_trie_map const& rhs) noexcept(noexcept(static_cast<bool>(std::declval<T const&>() == std::declval<T const&>())))
      -> bool
    requires requires(T const& a, T const& b) { static_cast<bool>(a == b); }
  {
    return [&]<std::size_t... I>(std::index_sequence<I...>) { return ((lhs.values_[I] == rhs.values_[I]) && ... && true); }(std::make_index_sequence<size()>{});
  }
  /**
   * @brief キーに対応する値への参照を取得する（チェックなし）
   * @param key 検索キー
   * @pre contains(key)
   * @note 未検出キーは定数評価ではコンパイルエラー、実行時ではメッセージを出して std::abort() する（NDEBUG でも有効）
   */
  constexpr auto operator[](std::string_view key) noexcept -> T& {
    auto const index = lookup_::find(key);
    FROZENCHARS_PRECONDITION(index < values_.size(), "frozenchars: frozen_trie_map::operator[]: key not found");
    return values_[index];
  }
  /**
   * @brief キーに対応する値への参照を取得する（チェックなし、const 版）
   * @param key 検索キー
   * @pre contains(key)
   * @note 未検出キーは定数評価ではコンパイルエラー、実行時ではメッセージを出して std::abort() する（NDEBUG でも有効）
   */
  constexpr auto operator[](std::string_view key) const noexcept -> T const& {
    auto const index = lookup_::find(key);
    FROZENCHARS_PRECONDITION(index < values_.size(), "frozenchars: frozen_trie_map::operator[]: key not found");
    return values_[index];
  }

  /**
   * @brief 先頭イテレータを返す
   *
   * @return iterator 先頭イテレータ
   */
  constexpr auto begin() noexcept -> iterator { return iterator{{this}, 0}; }
  /**
   * @brief 終端イテレータを返す
   *
   * @return iterator 終端イテレータ
   */
  constexpr auto end() noexcept -> iterator { return iterator{{this}, size()}; }
  /**
   * @brief 先頭 const イテレータを返す
   *
   * @return const_iterator 先頭 const イテレータ
   */
  constexpr auto begin() const noexcept -> const_iterator { return const_iterator{{this}, 0}; }
  /**
   * @brief 終端 const イテレータを返す
   *
   * @return const_iterator 終端 const イテレータ
   */
  constexpr auto end() const noexcept -> const_iterator { return const_iterator{{this}, size()}; }
  /**
   * @brief 先頭 const イテレータを返す
   *
   * @return const_iterator 先頭 const イテレータ
   */
  constexpr auto cbegin() const noexcept -> const_iterator { return begin(); }
  /**
   * @brief 終端 const イテレータを返す
   *
   * @return const_iterator 終端 const イテレータ
   */
  constexpr auto cend() const noexcept -> const_iterator { return end(); }

  /**
   * @brief 辞書順にソートされた全キーのビューを取得
   */
  static constexpr auto keys() noexcept -> std::span<const std::string_view, size()> { return lookup_::k_sorted_key_views_; }

  /**
   * @brief 宣言順の全キーのビューを取得
   */
  static constexpr auto keys_in_declaration_order() noexcept -> std::span<const std::string_view, size()> { return lookup_::k_key_views_; }

private:
  using lookup_ = frozen_trie_index<Keys...>;  ///< キー検索に使うトライ木インデックス
  std::array<T, size()> values_{};             ///< キー順に対応する値の配列

  /**
   * @brief 単一 NTTP キーがマップ内に存在するか (contains_all 内部用)
   */
  template <FrozenString Key>
  [[nodiscard]] static consteval auto contains_impl() noexcept -> bool {
    return ((Key.sv() == std::string_view{Keys.buffer.data(), Keys.length}) || ... || false);
  }

  /**
   * @brief エントリ配列をキー順の値配列へ並べ替え（未知キー・重複・欠落はエラー）
   */
  static constexpr auto reorder_entries(std::array<frozen_map_entry<T>, size()> entries) -> std::array<T, size()> {
    auto values = std::array<std::optional<T>, size()>{};
    for (auto& entry : entries) {
      auto const index = lookup_::find(entry.key);
      if (index == size()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozen_trie_map unknown key");
      }
      if (values[index].has_value()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozen_trie_map duplicate key");
      }
      values[index].emplace(std::move(entry.value));
    }
    for (auto const& slot : values) {
      if (!slot.has_value()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozen_trie_map missing key");
      }
    }
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
      return std::array<T, size()>{ std::move(*values[I])... };
    }(std::make_index_sequence<size()>{});
  }
};

/**
 * @brief frozen_trie_map をエントリ対から構築するヘルパー関数
 * @tparam T 値の型
 * @tparam Keys キー文字列の NTTP パック
 * @tparam Entries エントリの型パック
 * @param entries キー・値のペア（並び順はキー順と一致しなくてよい）
 * @note 未知キー・重複キー・欠落キーはコンパイル時エラー
 */
template <typename T, FrozenString... Keys, typename... Entries>
  requires((detail::PairLikeEntry<Entries> && ...) && (std::convertible_to<decltype(detail::pair_like_get<0>(std::declval<Entries&>())), std::string_view> && ...) &&
           (std::convertible_to<decltype(detail::pair_like_get<1>(std::declval<Entries &&>())), T> && ...))
constexpr auto make_frozen_trie_map(Entries&&... entries) -> frozen_trie_map<T, Keys...> {
  static_assert(sizeof...(Keys) == sizeof...(Entries), "make_frozen_trie_map requires exactly one entry per key");
  return frozen_trie_map<T, Keys...>{
      std::array<frozen_map_entry<T>, sizeof...(Keys)>{frozen_map_entry<T>{detail::pair_like_get<0>(entries), static_cast<T>(detail::pair_like_get<1>(std::forward<Entries>(entries)))}...}};
}

} // namespace frozenchars
