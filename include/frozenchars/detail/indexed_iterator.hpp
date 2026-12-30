#pragma once

#include <compare>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>

namespace frozenchars::detail {

/**
 * @brief pair-like な参照値に対する operator-> 用プロキシ
 * @details operator* が値（std::pair<std::string_view, T&> など）を返すイテレータで
 *          it->key / it->value のメンバアクセスを提供する。
 * @tparam Ref イテレータの reference 型（.first / .second を持つ）
 */
template <typename Ref>
struct arrow_proxy {
  Ref ref_v;                                    ///< 参照値本体
  decltype(std::declval<Ref>().first)& key;     ///< ref_v.first への参照
  decltype(std::declval<Ref>().second)& value;  ///< ref_v.second への参照
  decltype(std::declval<Ref>().first)& first;   ///< ref_v.first への参照（pair 互換）
  decltype(std::declval<Ref>().second)& second; ///< ref_v.second への参照（pair 互換）
  /**
   * @brief 参照値を保持するプロキシを構築する
   *
   * @param r 参照値
   */
  constexpr arrow_proxy(Ref r) : ref_v(r), key(ref_v.first), value(ref_v.second), first(ref_v.first), second(ref_v.second) {}
  /**
   * @brief コピーコンストラクタ
   *
   * @param other コピー元
   */
  constexpr arrow_proxy(arrow_proxy const& other) noexcept(std::is_nothrow_copy_constructible_v<Ref>)
      : ref_v(other.ref_v), key(ref_v.first), value(ref_v.second), first(ref_v.first), second(ref_v.second) {}
  /**
   * @brief ムーブコンストラクタ
   *
   * @param other ムーブ元
   */
  constexpr arrow_proxy(arrow_proxy&& other) noexcept(std::is_nothrow_move_constructible_v<Ref>)
      : ref_v(std::move(other.ref_v)), key(ref_v.first), value(ref_v.second), first(ref_v.first), second(ref_v.second) {}
  /// @brief コピー代入を禁止する
  arrow_proxy& operator=(arrow_proxy const&) = delete;
  /// @brief ムーブ代入を禁止する
  arrow_proxy& operator=(arrow_proxy&&) = delete;
  /// @brief プロキシ自身へのポインタを返す
  constexpr auto operator->() noexcept -> arrow_proxy* { return this; }
  /// @brief プロキシ自身への const ポインタを返す
  constexpr auto operator->() const noexcept -> arrow_proxy const* { return this; }
};

/**
 * @brief 添字ベースのランダムアクセスイテレータ
 * @details 位置は添字 1 つで表し、要素の取り出しは Access（呼び出し可能オブジェクト）に委譲する。
 *          Access が空クラスなら状態を持たず添字のみで動作する（frozen_set 系）。
 *          Access が所有側ポインタを持つ場合はそれを経由して値配列を参照する（frozen_map 系）。
 *          比較・距離はすべて添字で行い、Access は関与しない。
 *          reference が真の参照なら pointer は生ポインタ、そうでなければ arrow_proxy を返す。
 * @tparam Value iterator_traits::value_type
 * @tparam Access `Access const{}(std::size_t) -> reference` を提供する呼び出し可能型
 */
template <typename Value, typename Access>
class indexed_iterator {
public:
  using value_type        = Value;
  using difference_type   = std::ptrdiff_t;
  using size_type         = std::size_t;
  using reference         = std::invoke_result_t<Access const&, size_type>;
  using iterator_concept = std::random_access_iterator_tag;
  using iterator_category = std::conditional_t<std::is_reference_v<reference>, std::random_access_iterator_tag, std::input_iterator_tag>;
  using arrow_proxy       = detail::arrow_proxy<reference>;
  using pointer           = std::conditional_t<std::is_reference_v<reference>,
                                               std::remove_reference_t<reference>*, arrow_proxy>;

  /// @brief デフォルトコンストラクタ
  constexpr indexed_iterator() noexcept = default;
  /**
   * @brief 要素取り出しオブジェクトと添字から構築する
   * @param access 要素取り出しオブジェクト
   * @param index 添字
   */
  constexpr indexed_iterator(Access access, size_type index) noexcept : access_{access}, index_{index} {}
  /**
   * @brief 異なる Access 型のイテレータからの変換（iterator → const_iterator など）
   * @tparam OtherValue 変換元の value_type
   * @tparam OtherAccess 変換元の Access 型
   */
  template <typename OtherValue, typename OtherAccess>
    requires std::same_as<OtherValue, Value> && std::convertible_to<OtherAccess, Access>
  constexpr indexed_iterator(indexed_iterator<OtherValue, OtherAccess> const& other) noexcept : access_{other.access_}, index_{other.index_} {}
  /**
   * @brief 添字のみから構築する（Access が空クラスの場合のみ）
   * @param index 添字
   */
  constexpr explicit indexed_iterator(size_type index) noexcept requires std::is_empty_v<Access> : index_{index} {}

  /**
   * @brief 現在の添字を返す
   * @return size_type 現在の添字
   */
  constexpr auto index() const noexcept -> size_type { return index_; }

  /**
   * @brief 現在位置の要素を返す
   * @return reference 要素への参照または値
   */
  constexpr auto operator*() const noexcept -> reference { return access_(index_); }
  /**
   * @brief 現在位置の要素へのポインタ（またはプロキシ）を返す
   * @return pointer 要素へのポインタまたはプロキシ
   */
  constexpr auto operator->() const noexcept -> pointer {
    if constexpr (std::is_reference_v<reference>) {
      return &access_(index_);
    } else {
      return pointer{access_(index_)};
    }
  }
  /**
   * @brief 現在位置から n 個先の要素を返す
   * @param n 相対添字
   * @return reference 要素への参照または値
   */
  constexpr auto operator[](difference_type n) const noexcept -> reference {
    return access_(index_ + static_cast<size_type>(n));
  }

  /**
   * @brief イテレータを1つ進める
   * @return indexed_iterator& このイテレータ
   */
  constexpr auto operator++()    noexcept -> indexed_iterator& { ++index_; return *this; }
  /**
   * @brief イテレータを1つ進める（後置）
   * @return indexed_iterator 進める前のイテレータ
   */
  constexpr auto operator++(int) noexcept -> indexed_iterator  { auto t = *this; ++index_; return t; }
  /**
   * @brief イテレータを1つ戻す
   * @return indexed_iterator& このイテレータ
   */
  constexpr auto operator--()    noexcept -> indexed_iterator& { --index_; return *this; }
  /**
   * @brief イテレータを1つ戻す（後置）
   * @return indexed_iterator 戻す前のイテレータ
   */
  constexpr auto operator--(int) noexcept -> indexed_iterator  { auto t = *this; --index_; return t; }
  /**
   * @brief イテレータを n 個進める
   * @param n 移動量
   * @return indexed_iterator& このイテレータ
   */
  constexpr auto operator+=(difference_type n) noexcept -> indexed_iterator& { index_ += static_cast<size_type>(n); return *this; }
  /**
   * @brief イテレータを n 個戻す
   * @param n 移動量
   * @return indexed_iterator& このイテレータ
   */
  constexpr auto operator-=(difference_type n) noexcept -> indexed_iterator& { index_ -= static_cast<size_type>(n); return *this; }

  /**
   * @brief イテレータを n 個進めたコピーを返す
   * @param it 元のイテレータ
   * @param n 移動量
   * @return indexed_iterator 移動後のイテレータ
   */
  friend constexpr auto operator+(indexed_iterator it, difference_type n) noexcept -> indexed_iterator { return it += n; }
  /**
   * @brief n 個進めたイテレータを返す（移動量が左辺）
   * @param n 移動量
   * @param it 元のイテレータ
   * @return indexed_iterator 移動後のイテレータ
   */
  friend constexpr auto operator+(difference_type n, indexed_iterator it) noexcept -> indexed_iterator { return it += n; }
  /**
   * @brief イテレータを n 個戻したコピーを返す
   * @param it 元のイテレータ
   * @param n 移動量
   * @return indexed_iterator 移動後のイテレータ
   */
  friend constexpr auto operator-(indexed_iterator it, difference_type n) noexcept -> indexed_iterator { return it -= n; }

private:
  template <typename, typename>
  friend class indexed_iterator;
  [[no_unique_address]] Access access_{};  ///< 要素取り出しオブジェクト（空クラスならサイズ 0）
  size_type index_{0};                     ///< 現在の添字
};

/**
 * @brief 異なる Access / Value 型の indexed_iterator 同士の等価比較（添字ベース）
 */
template <typename Value1, typename Access1, typename Value2, typename Access2>
  requires std::same_as<Value1, Value2> && (std::convertible_to<Access1, Access2> || std::convertible_to<Access2, Access1>)
constexpr auto operator==(indexed_iterator<Value1, Access1> const& a, indexed_iterator<Value2, Access2> const& b) noexcept -> bool {
  return a.index() == b.index();
}
/**
 * @brief 異なる Access / Value 型の indexed_iterator 同士の三方比較（添字ベース）
 */
template <typename Value1, typename Access1, typename Value2, typename Access2>
  requires std::same_as<Value1, Value2> && (std::convertible_to<Access1, Access2> || std::convertible_to<Access2, Access1>)
constexpr auto operator<=>(indexed_iterator<Value1, Access1> const& a, indexed_iterator<Value2, Access2> const& b) noexcept {
  return a.index() <=> b.index();
}
/**
 * @brief 異なる Access / Value 型の indexed_iterator 同士の距離（添字ベース）
 */
template <typename Value1, typename Access1, typename Value2, typename Access2>
  requires std::same_as<Value1, Value2> && (std::convertible_to<Access1, Access2> || std::convertible_to<Access2, Access1>)
constexpr auto operator-(indexed_iterator<Value1, Access1> const& a, indexed_iterator<Value2, Access2> const& b) noexcept -> std::ptrdiff_t {
  return static_cast<std::ptrdiff_t>(a.index()) - static_cast<std::ptrdiff_t>(b.index());
}

} // namespace frozenchars::detail
