#pragma once

#include "string.hpp"

namespace frozenchars::literals {

/**
 * @brief 文字列リテラルを FrozenString に変換する
 *
 * @tparam FS 固定長文字列
 * @return auto 変換文字列
 */
template <FrozenString FS>
[[nodiscard]] auto consteval operator""_fs() noexcept {
  return FS;
}

} // namespace frozenchars::literals
