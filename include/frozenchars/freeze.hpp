#pragma once

#include "concepts.hpp"
#include "detail/freeze_impl.hpp"
#include "detail/number_conv.hpp"
#include "string.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace frozenchars {

/*===============================================================================*\
 * 各種データ型に対応したfreeze関数の定義
\*===============================================================================*/

/*-------------------------------------------------------------------------------*\
 * FrozenString自体の場合はそのまま返す
\*/
/**
 * @brief FrozenString をそのまま返す
 *
 * @tparam N バッファ長
 * @param arg 入力をそのまま受け取る
 * @return FrozenString<N> 入力と同じ文字列
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(FrozenString<N> const& arg) noexcept {
  return arg;
}

/*-------------------------------------------------------------------------------*\
 * 文字列リテラル（char は string.hpp の定義を使用し、signed/unsigned char も配列長を保持する）
 * 各配列版は NUL 終端前提で、mutable 配列も const 参照で受け付ける。
 * 戻り値は FrozenString<N>、length は N-1 固定（末尾要素を終端とみなし、
 * 終端の無い配列では末尾要素が落ちる）。途中の埋め込み 0 は length に含める。
\*/

/**
 * @brief signed char 配列（文字列リテラル・mutable 配列）から FrozenString を作成する
 *
 * C 配列 `signed char[N]` を NUL 終端前提で `FrozenString<N>` に変換する。
 * mutable 配列も const 参照で受け付ける。`length` は `N - 1` 固定で、
 * 末尾要素 `arg[N - 1]` の値は見ずに終端とみなす（終端の無い配列では末尾要素が落ちる）。
 * 途中の埋め込み `0` では切り詰めず、`length = N - 1` に含める。
 *
 * @tparam N 配列長（終端 `0` を含む）
 * @param arg NUL 終端された signed char 配列
 * @return FrozenString<N> 変換結果（`length = N - 1`）
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(signed char const (&arg)[N]) noexcept {
  auto res = FrozenString<N>{};
  for (auto i = 0uz; i < N - 1; ++i) {
    res.buffer[i] = static_cast<char>(arg[i]);
  }
  res.buffer[N - 1] = '\0';
  res.length = N - 1;
  return res;
}
/**
 * @brief unsigned char 配列（文字列リテラル・mutable 配列）から FrozenString を作成する
 *
 * C 配列 `unsigned char[N]` を NUL 終端前提で `FrozenString<N>` に変換する。
 * mutable 配列も const 参照で受け付ける。`length` は `N - 1` 固定で、
 * 末尾要素 `arg[N - 1]` の値は見ずに終端とみなす（終端の無い配列では末尾要素が落ちる）。
 * 途中の埋め込み `0` では切り詰めず、`length = N - 1` に含める。
 *
 * @tparam N 配列長（終端 `0` を含む）
 * @param arg NUL 終端された unsigned char 配列
 * @return FrozenString<N> 変換結果（`length = N - 1`）
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(unsigned char const (&arg)[N]) noexcept {
  auto res = FrozenString<N>{};
  for (auto i = 0uz; i < N - 1; ++i) {
    res.buffer[i] = static_cast<char>(arg[i]);
  }
  res.buffer[N - 1] = '\0';
  res.length = N - 1;
  return res;
}

/*-------------------------------------------------------------------------------*\
 * 各種C文字列ポインタ（配列を decay させないよう P const& で受ける）
\*/
/**
 * @brief C 文字列ポインタから FrozenString を作成する
 *
 * @tparam P char / signed char / unsigned char のポインタ型
 * @param arg NUL 終端された C 文字列ポインタ
 * @return 変換結果の FrozenString
 */
template <typename P>
  requires(std::same_as<std::remove_cvref_t<P>, char const*> || std::same_as<std::remove_cvref_t<P>, char*> || std::same_as<std::remove_cvref_t<P>, signed char const*> ||
           std::same_as<std::remove_cvref_t<P>, signed char*> || std::same_as<std::remove_cvref_t<P>, unsigned char const*> || std::same_as<std::remove_cvref_t<P>, unsigned char*>)
[[nodiscard]] auto constexpr freeze(P const& arg) noexcept {
  return detail::freeze_from_ptr(arg);
}

/*-------------------------------------------------------------------------------*\
 * 各種char型のspan
\*/
/**
 * @brief char の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 読み取り専用 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<char const, Extent> arg) noexcept {
  return detail::freeze_from_span(arg);
}
/**
 * @brief 可変 char の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 可変 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<char, Extent> arg) noexcept {
  return freeze(std::span<char const, Extent>{arg});
}
/**
 * @brief signed char の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 読み取り専用 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<signed char const, Extent> arg) noexcept {
  return detail::freeze_from_span(arg);
}
/**
 * @brief 可変 signed char の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 可変 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<signed char, Extent> arg) noexcept {
  return freeze(std::span<signed char const, Extent>{arg});
}
/**
 * @brief unsigned char の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 読み取り専用 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<unsigned char const, Extent> arg) noexcept {
  return detail::freeze_from_span(arg);
}
/**
 * @brief 可変 unsigned char の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 可変 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<unsigned char, Extent> arg) noexcept {
  return freeze(std::span<unsigned char const, Extent>{arg});
}
/**
 * @brief std::byte の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 読み取り専用 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<std::byte const, Extent> arg) noexcept {
  return detail::freeze_from_span(arg);
}
/**
 * @brief 可変 std::byte の span から FrozenString を作成する
 *
 * @tparam Extent span の長さ
 * @param arg 可変 span
 * @return 変換結果の FrozenString
 */
template <size_t Extent>
[[nodiscard]] auto constexpr freeze(std::span<std::byte, Extent> arg) noexcept {
  return freeze(std::span<std::byte const, Extent>{arg});
}

/*-------------------------------------------------------------------------------*\
 * 各種char型のarray
\*/
/**
 * @brief char 配列から FrozenString を作成する
 *
 * @tparam N 配列長
 * @param arg 変換元の std::array
 * @return 変換結果の FrozenString
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(std::array<char, N> const& arg) noexcept {
  return freeze(std::span<char const, N>{arg});
}
/**
 * @brief signed char 配列から FrozenString を作成する
 *
 * @tparam N 配列長
 * @param arg 変換元の std::array
 * @return 変換結果の FrozenString
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(std::array<signed char, N> const& arg) noexcept {
  return freeze(std::span<signed char const, N>{arg});
}
/**
 * @brief unsigned char 配列から FrozenString を作成する
 *
 * @tparam N 配列長
 * @param arg 変換元の std::array
 * @return 変換結果の FrozenString
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(std::array<unsigned char, N> const& arg) noexcept {
  return freeze(std::span<unsigned char const, N>{arg});
}
/**
 * @brief std::byte 配列から FrozenString を作成する
 *
 * @tparam N 配列長
 * @param arg 変換元の std::array
 * @return 変換結果の FrozenString
 */
template <size_t N>
[[nodiscard]] auto constexpr freeze(std::array<std::byte, N> const& arg) noexcept {
  return freeze(std::span<std::byte const, N>{arg});
}

/*-------------------------------------------------------------------------------*\
 * 各種char型のvector
\*/
/**
 * @brief char の vector から FrozenString を作成する
 *
 * @tparam Alloc アロケータ型
 * @param arg 変換元の vector
 * @return 変換結果の FrozenString
 */
template <typename Alloc>
[[nodiscard]] auto constexpr freeze(std::vector<char, Alloc> const& arg) noexcept {
  return freeze(std::span<char const>{arg.data(), arg.size()});
}
/**
 * @brief signed char の vector から FrozenString を作成する
 *
 * @tparam Alloc アロケータ型
 * @param arg 変換元の vector
 * @return 変換結果の FrozenString
 */
template <typename Alloc>
[[nodiscard]] auto constexpr freeze(std::vector<signed char, Alloc> const& arg) noexcept {
  return freeze(std::span<signed char const>{arg.data(), arg.size()});
}
/**
 * @brief unsigned char の vector から FrozenString を作成する
 *
 * @tparam Alloc アロケータ型
 * @param arg 変換元の vector
 * @return 変換結果の FrozenString
 */
template <typename Alloc>
[[nodiscard]] auto constexpr freeze(std::vector<unsigned char, Alloc> const& arg) noexcept {
  return freeze(std::span<unsigned char const>{arg.data(), arg.size()});
}
/**
 * @brief std::byte の vector から FrozenString を作成する
 *
 * @tparam Alloc アロケータ型
 * @param arg 変換元の vector
 * @return 変換結果の FrozenString
 */
template <typename Alloc>
[[nodiscard]] auto constexpr freeze(std::vector<std::byte, Alloc> const& arg) noexcept {
  return freeze(std::span<std::byte const>{arg.data(), arg.size()});
}

/*-------------------------------------------------------------------------------*\
 * nullptrは非対応とする
\*/
/**
 * @brief nullptr は非対応として削除する
 */
[[nodiscard]] auto consteval freeze(decltype(nullptr)) noexcept = delete;

/**
 * @brief Binタグを受け取って整数を2進数表現の文字列に変換する
 *
 * @param arg 変換する整数を含む Bin タグ
 * @return auto 変換後の文字列
 */
[[nodiscard]] auto consteval freeze(Bin const& arg) noexcept {
  auto const p = detail::to_bin_chars(arg.value);
  auto res = FrozenString<65>{};
  for (auto i = 0uz; i < p.second; ++i) {
    res.buffer[i] = p.first[i];
  }
  res.buffer[p.second] = '\0';
  res.length = p.second;
  return res;
}

/**
 * @brief Octタグを受け取って整数を8進数表現の文字列に変換する
 *
 * @param arg 変換する整数を含む Oct タグ
 * @return auto 変換後の文字列
 */
[[nodiscard]] auto consteval freeze(Oct const& arg) noexcept {
  auto const p = detail::to_oct_chars(arg.value);
  auto res = FrozenString<23>{};
  for (auto i = 0uz; i < p.second; ++i) {
    res.buffer[i] = p.first[i];
  }
  res.buffer[p.second] = '\0';
  res.length = p.second;
  return res;
}

/**
 * @brief Hexタグを受け取って整数を16進数表現の文字列に変換する
 *
 * @param arg 変換する整数を含む Hex タグ
 * @return auto 変換後の文字列
 */
[[nodiscard]] auto consteval freeze(Hex const& arg) noexcept {
  auto const p = detail::to_hex_chars(arg.value);
  auto res = FrozenString<17>{};
  for (auto i = 0uz; i < p.second; ++i) {
    res.buffer[i] = p.first[i];
  }
  res.buffer[p.second] = '\0';
  res.length = p.second;
  return res;
}

/**
 * @brief Precisionタグを受け取って浮動小数点数を指定精度の文字列に変換する
 *
 * @param arg 変換する浮動小数点数を含む Precision タグ
 * @return auto 変換後の文字列
 */
[[nodiscard]] auto consteval freeze(Precision const& arg) noexcept {
  auto const p = detail::to_float_chars(arg.value, arg.precision);
  auto res = FrozenString<49>{};
  for (auto i = 0uz; i < p.second; ++i) {
    res.buffer[i] = p.first[i];
  }
  res.buffer[p.second] = '\0';
  res.length = p.second;
  return res;
}

/**
 * @brief 文字 1 個を長さ 1 の文字列に変換する
 *
 * `char` は Integral を満たすが、`concat("x", 'a')` で "x97" になるのを防ぐため
 * 非テンプレートのこのオーバーロードが優先される。
 */
[[nodiscard]] auto consteval freeze(char const arg) noexcept -> FrozenString<2> {
  auto res = FrozenString<2>{};
  res.buffer[0] = arg;
  res.length    = 1;
  return res;
}

/**
 * @brief 真偽値を "true" / "false" の文字列に変換する
 *
 * `bool` は `Integral` を満たすが、`frozen_format` と同様に
 * 数値ではなく真偽値として文字列化するため、非テンプレートのこのオーバーロードを優先する。
 */
[[nodiscard]] auto consteval freeze(bool const arg) noexcept -> FrozenString<6> {
  auto res = FrozenString<6>{};
  auto const text = std::string_view{arg ? "true" : "false"};
  for (size_t i = 0; i < text.size(); ++i) {
    res.buffer[i] = text[i];
  }
  res.length = text.size();
  return res;
}

/**
 * @brief 整数型を受け取って10進数表現の文字列に変換する
 *
 * @tparam T 整数型
 * @param arg 変換する整数
 * @return auto 変換後の文字列
 */
template <Integral T>
[[nodiscard]] auto consteval freeze(T const& arg) noexcept {
  auto const p = [&] {
    if constexpr (std::is_signed_v<T>) {
      return detail::to_dec_chars(static_cast<long long>(arg));
    } else {
      return detail::to_dec_chars(static_cast<unsigned long long>(arg));
    }
  }();
  auto res = FrozenString<21>{};
  for (auto i = 0uz; i < p.second; ++i) {
    res.buffer[i] = p.first[i];
  }
  res.buffer[p.second] = '\0';
  res.length = p.second;
  return res;
}

/**
 * @brief 浮動小数点型を受け取って文字列に変換する（既定精度 2）
 */
template <FloatingPoint T>
[[nodiscard]] auto consteval freeze(T const& arg) noexcept {
  return freeze(Precision(arg, 2)); // デフォルト精度は2
}

/**
 * @brief string_view 変換可能な型を受け取って FrozenString に変換する
 *
 * 数値型・Hex・Precision 以外で std::string_view に変換できる型（std::string 等）を受け付ける。
 */
/**
 * @brief string_view 変換可能な型から FrozenString を作成する
 *
 * @tparam T std::string_view に変換可能な型
 * @param arg 変換元の値
 * @return 変換結果の FrozenString
 */
template <typename T>
  requires(std::is_convertible_v<T const&, std::string_view> && !std::is_pointer_v<std::remove_cvref_t<T>> && !std::is_array_v<std::remove_cvref_t<T>> && !detail::is_frozen_string_v<T> &&
           !Integral<std::remove_cvref_t<T>> && !FloatingPoint<std::remove_cvref_t<T>> && !std::same_as<std::remove_cvref_t<T>, Hex> && !std::same_as<std::remove_cvref_t<T>, Precision>)
[[nodiscard]] auto constexpr freeze(T const& arg) noexcept(std::is_nothrow_convertible_v<T const&, std::string_view>) {
  auto const s = std::string_view{arg};
  return detail::freeze_from_sv(s);
}

/*-------------------------------------------------------------------------------*\
 * 未対応型はコンパイルエラー
\*/
/**
 * @brief 未対応型の freeze を禁止する削除宣言
 */
template <typename T>
[[nodiscard]] auto consteval freeze(T const&) noexcept = delete;

/**
 * @brief FrozenString の配列はそのまま返す（コピーしない）
 */
template <size_t N, size_t Count>
constexpr auto const& freeze(std::array<FrozenString<N>, Count> const& arr) noexcept {
  return arr;
}

template <size_t N, size_t Count>
constexpr auto const& freeze(std::array<FrozenString<N>, Count> const&&) noexcept = delete;

} // namespace frozenchars
