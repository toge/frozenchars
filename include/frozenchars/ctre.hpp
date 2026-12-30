#pragma once

#include "string.hpp"
#include "detail/pipe.hpp"

#include <utility>

#if __has_include(<ctre.hpp>)
#include <ctre.hpp>

namespace frozenchars {

namespace ops {

/**
 * @brief CTREの固定文字列をFrozenStringから生成するためのアダプタ
 *
 * CTREの固定文字列はコンパイル時に長さが決まっている必要がある。
 * FrozenStringのbufferサイズN-1と一致する必要があるため、一致しない場合は例外を投げる。
 */
struct to_ctre_adaptor : frozenchars::pipe_adaptor_base {
  /**
   * @brief FrozenString から CTRE の固定文字列を生成する
   *
   * @tparam N バッファ長（終端 '\0' を含む）
   * @param str 変換元の FrozenString
   * @return ctll::fixed_string<N - 1> 生成された固定文字列
   */
  template <size_t N>
  [[nodiscard]] consteval auto operator()(frozenchars::FrozenString<N> const& str) const {
    if (str.length != N - 1) {
      FROZENCHARS_CONSTEVAL_FAIL("FrozenStringのactual lengthがbufferサイズN-1と一致しません。to_ctre<expr>() を使用してください。");
    }
    return ctll::fixed_string<N - 1>(ctll::construct_from_pointer, str.data());
  }
};

/**
 * @brief CTRE内の固定文字列をFrozenStringから生成するためのアダプタ
 */
inline constexpr to_ctre_adaptor to_ctre{};

} // namespace ops

/**
 * @brief CTREの固定文字列をFrozenStringから生成する
 *
 * CTREの固定文字列はコンパイル時に長さが決まっている必要がある。
 * FrozenStringのbufferサイズN-1と一致する必要がある。
 *
 * @tparam S FrozenStringリテラル
 * @return CTREの固定文字列
 */
template <auto S>
  requires detail::is_frozen_string_v<decltype(S)>
[[nodiscard]] consteval auto to_ctre() noexcept {
  return ctll::fixed_string<S.length>(ctll::construct_from_pointer, S.data());
}

/**
 * @brief CTREのmatch関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのsearch関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_match(Args&&... args) noexcept(noexcept(ctre::match<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::match<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

/**
 * @brief CTREのsearch関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのsearch関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_search(Args&&... args) noexcept(noexcept(ctre::search<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::search<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

/**
 * @brief CTREのstarts_with関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのstarts_with関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_starts_with(Args&&... args) noexcept(noexcept(ctre::starts_with<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::starts_with<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

/**
 * @brief CTREのrange関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのrange関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_range(Args&&... args) noexcept(noexcept(ctre::search_all<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::search_all<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

/**
 * @brief CTREのtokenize関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのtokenize関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_tokenize(Args&&... args) noexcept(noexcept(ctre::tokenize<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::tokenize<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

/**
 * @brief CTREのsplit関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのsplit関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_split(Args&&... args) noexcept(noexcept(ctre::split<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::split<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

/**
 * @brief CTREのsearch_all関数をFrozenStringリテラルで呼び出す
 *
 * @tparam Pattern FrozenStringリテラル
 * @param args CTRE の exec に転送する引数
 * @return auto CTREのsearch_all関数の戻り値
 */
template <frozenchars::FrozenString Pattern, typename... Args>
constexpr auto ctre_search_all(Args&&... args) noexcept(noexcept(ctre::search_all<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...))) {
  return ctre::search_all<frozenchars::to_ctre<Pattern>()>(std::forward<Args>(args)...);
}

} // namespace frozenchars

#endif // __has_include(<ctre.hpp>)
