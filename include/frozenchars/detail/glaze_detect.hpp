#pragma once

/**
 * @brief glaze ライブラリの存在と対応バージョンを検出し FROZENCHARS_HAS_GLAZE を定義する
 *
 * 複数ヘッダから include されても多重定義が起きないよう #ifndef ガードを使用する。
 * 統一されたマクロ名 FROZENCHARS_HAS_GLAZE (0 or 1) を使用すること。
 * glaze 連携が使う API を持つ最小バージョンは 9.0.0 で、<glaze/json.hpp> と
 * <glaze/version.hpp> の両方が見つかる場合にのみ有効化する。
 */
#ifndef FROZENCHARS_HAS_GLAZE
#if defined(__has_include) && __has_include(<glaze/json.hpp>) && __has_include(<glaze/version.hpp>)
#define FROZENCHARS_HAS_GLAZE 1
#else
#define FROZENCHARS_HAS_GLAZE 0
#endif
#endif

#if FROZENCHARS_HAS_GLAZE
#ifndef FROZENCHARS_GLAZE_MIN_VERSION_MAJOR
#define FROZENCHARS_GLAZE_MIN_VERSION_MAJOR 9
#define FROZENCHARS_GLAZE_MIN_VERSION_MINOR 0
#define FROZENCHARS_GLAZE_MIN_VERSION_PATCH 0
#endif

#include <glaze/version.hpp>

static_assert(glz::version >= glz::version_t{FROZENCHARS_GLAZE_MIN_VERSION_MAJOR, FROZENCHARS_GLAZE_MIN_VERSION_MINOR, FROZENCHARS_GLAZE_MIN_VERSION_PATCH},
              "frozenchars requires Glaze >= 9.0.0; upgrade the installed Glaze");
#endif
