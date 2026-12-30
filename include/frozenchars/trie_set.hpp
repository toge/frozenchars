#pragma once

#include <cstddef>
#include <iterator>
#include <span>
#include <string_view>

#include "string.hpp"
#include "trie_index.hpp"
#include "detail/indexed_iterator.hpp"

namespace frozenchars {

/**
 * @brief トライ木構造を利用したコンパイル時キーの集合
 * @tparam Keys キー文字列の NTTP パック
 */
template <FrozenString... Keys>
class frozen_trie_set {
  static_assert(sizeof...(Keys) > 0, "frozen_trie_set requires at least one key");
  // frozen_trie_index を即座に完全型化し、重複キー・キー数・キー長の検証を型構築時に済ませる。
  static_assert(frozen_trie_index<Keys...>::k_key_count == sizeof...(Keys), "frozen_trie_index key count mismatch");

public:
  using key_type        = std::string_view;
  using value_type      = std::string_view;
  using size_type       = std::size_t;
  using difference_type = std::ptrdiff_t;

  /**
   * @brief イテレータ用のキー取り出し（宣言順、static 配列のみ参照するため状態なし）
   */
  struct key_access {
    /**
     * @brief 添字 i に対応するキーを返す
     *
     * @param i キーの添字
     * @return std::string_view const& キーへの参照
     */
    constexpr auto operator()(size_type i) const noexcept -> std::string_view const& { return lookup_::k_key_views_[i]; }
  };

  /**
   * @brief frozen_trie_set のランダムアクセスイテレータ（添字のみで動作）
   */
  using iterator = detail::indexed_iterator<std::string_view, key_access>;

  using const_iterator = iterator;

  /**
   * @brief キーの総数を返す
   *
   * @return size_type キーの数
   */
  static constexpr auto size()  noexcept -> size_type { return sizeof...(Keys); }
  /**
   * @brief 常に false を返す（frozen_trie_set は少なくとも1つのキーを要求する）
   *
   * @return bool 常に false
   */
  static constexpr auto empty() noexcept -> bool { return false; }

  /**
   * @brief キーの存在確認
   * @param key 検索キー
   */
  static constexpr auto contains(std::string_view key) noexcept -> bool {
    return lookup_::find(key) != size();
  }

  /**
   * @brief キーに対応する要素数を返す（0 or 1）
   * @param key 検索キー
   */
  static constexpr auto count(std::string_view key) noexcept -> size_type {
    return lookup_::find(key) != size() ? 1uz : 0uz;
  }

  /**
   * @brief キーに対応するイテレータを取得
   * @param key 検索キー
   */
  static constexpr auto find(std::string_view key) noexcept -> iterator {
    auto const i = lookup_::find(key);
    return i != size() ? iterator{i} : end();
  }

  /**
   * @brief 先頭イテレータを返す
   *
   * @return iterator 先頭イテレータ
   */
  static constexpr auto begin()  noexcept -> iterator { return iterator{0}; }
  /**
   * @brief 終端イテレータを返す
   *
   * @return iterator 終端イテレータ
   */
  static constexpr auto end()    noexcept -> iterator { return iterator{size()}; }
  /**
   * @brief 先頭イテレータを返す
   *
   * @return iterator 先頭イテレータ
   */
  static constexpr auto cbegin() noexcept -> iterator { return begin(); }
  /**
   * @brief 終端イテレータを返す
   *
   * @return iterator 終端イテレータ
   */
  static constexpr auto cend()   noexcept -> iterator { return end(); }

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
};

} // namespace frozenchars
