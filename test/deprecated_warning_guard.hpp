#pragma once

/**
 * @file deprecated_warning_guard.hpp
 * @brief テスト内で意図的に deprecated API を呼ぶ箇所の警告抑制。
 *
 * ライブラリヘッダや利用者側のビルドには影響させないため、テストソースからのみ
 * インクルードする。意図的な呼び出しを PUSH / POP で囲う。
 */
#if defined(_MSC_VER)
#define FROZENCHARS_TEST_DEPRECATED_PUSH __pragma(warning(push)) __pragma(warning(disable : 4996))
#define FROZENCHARS_TEST_DEPRECATED_POP __pragma(warning(pop))
#elif defined(__clang__) || defined(__GNUC__)
#define FROZENCHARS_TEST_DEPRECATED_PUSH _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Wdeprecated-declarations\"")
#define FROZENCHARS_TEST_DEPRECATED_POP _Pragma("GCC diagnostic pop")
#else
#define FROZENCHARS_TEST_DEPRECATED_PUSH
#define FROZENCHARS_TEST_DEPRECATED_POP
#endif
