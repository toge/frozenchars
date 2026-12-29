#pragma once

#include <concepts>
#include <type_traits>

namespace frozenchars {

/**
 * @brief 整数型を文字列化するためのタグ
 *
 * @tparam T 対象となる型
 */
template <typename T>
concept Integral = std::is_integral_v<T>;

/**
 * @brief 浮動小数点型を文字列化するためのタグ
 *
 * @tparam T 対象となる型
 */
template <typename T>
concept FloatingPoint = std::is_floating_point_v<T>;

/**
 * @brief 数値型（整数または浮動小数点）
 *
 * @tparam T 対象となる型
 */
template <typename T>
concept Numeric = Integral<T> || FloatingPoint<T>;

/**
 * @brief parse_number 系関数が受け入れる変換先の型
 *
 * @tparam T 変換先の数値型（int / long / long long / 各 unsigned / float / double / long double）
 */
template <typename T>
concept ParseNumberTarget = std::same_as<std::remove_cv_t<T>, int> || std::same_as<std::remove_cv_t<T>, long> || std::same_as<std::remove_cv_t<T>, long long> ||
                            std::same_as<std::remove_cv_t<T>, unsigned int> || std::same_as<std::remove_cv_t<T>, unsigned long> || std::same_as<std::remove_cv_t<T>, unsigned long long> ||
                            std::same_as<std::remove_cv_t<T>, float> || std::same_as<std::remove_cv_t<T>, double> || std::same_as<std::remove_cv_t<T>, long double>;

namespace detail {

/**
 * @brief Hex/Bin/Oct タグの値を符号なし整数へ正規化する
 *
 * plain char は環境により符号付き/符号なしが異なるため unsigned char を経由する。
 */
template <typename T>
constexpr auto to_tag_value(T v) noexcept -> unsigned long long {
  if constexpr (std::same_as<std::remove_cv_t<T>, char>) {
    return static_cast<unsigned char>(v);
  } else {
    return static_cast<unsigned long long>(v);
  }
}

} // namespace detail

/**
 * @brief 整数値を16進数表現するためのタグ
 *
 */
struct Hex {
  unsigned long long value; ///< 文字列化対象の整数値
  /**
   * @brief 整数値からタグを構築する
   * @param v 文字列化する整数値（bool は不可）
   */
  template <Integral T>
    requires(!std::same_as<std::remove_cv_t<T>, bool>)
  constexpr Hex(T v) noexcept : value(detail::to_tag_value(v)) {}
};

/**
 * @brief 整数値を2進数表現するためのタグ
 *
 */
struct Bin {
  unsigned long long value; ///< 文字列化対象の整数値
  /**
   * @brief 整数値からタグを構築する
   * @param v 文字列化する整数値（bool は不可）
   */
  template <Integral T>
    requires(!std::same_as<std::remove_cv_t<T>, bool>)
  constexpr Bin(T v) noexcept : value(detail::to_tag_value(v)) {}
};

/**
 * @brief 整数値を8進数表現するためのタグ
 *
 */
struct Oct {
  unsigned long long value; ///< 文字列化対象の整数値
  /**
   * @brief 整数値からタグを構築する
   * @param v 文字列化する整数値（bool は不可）
   */
  template <Integral T>
    requires(!std::same_as<std::remove_cv_t<T>, bool>)
  constexpr Oct(T v) noexcept : value(detail::to_tag_value(v)) {}
};

/**
 * @brief 浮動小数点数の精度指定用のタグ
 *
 */
struct Precision {
  double value;  ///< 文字列化対象の値（double に正規化）
  int precision;  ///< 小数点以下の桁数
  /**
   * @brief 浮動小数点数と精度からタグを構築する
   * @param v 文字列化する浮動小数点数
   * @param p 小数点以下の桁数（既定 2）
   */
  constexpr Precision(FloatingPoint auto v, int p = 2)
  : value(static_cast<double>(v)), precision(p)
  {}
};

} // namespace frozenchars
