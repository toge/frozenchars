#pragma once

#include "frozenchars/config.hpp"

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#if __STDC_HOSTED__ == 1 && defined(__has_include) && __has_include(<charconv>)
#include <charconv>
#define FROZENCHARS_DETAIL_HAS_CHARCONV 1
#else
#define FROZENCHARS_DETAIL_HAS_CHARCONV 0
#endif
#include <algorithm>
#include <limits>
#include <ranges>
#include <system_error>
#include <type_traits>
#include <utility>

namespace frozenchars::detail {

/**
 * @brief 値が負の符号を持つか（-0.0 を含む）を判定する
 *
 * @details std::signbit は libstdc++ 14 以前では constexpr ではないため、
 *          符号ビットを直接調べて定数評価でも使えるようにする。
 * @param value 判定する値
 * @return bool 負の符号を持てば true
 */
[[nodiscard]] constexpr auto is_negative(double value) noexcept -> bool {
  return value < 0.0 || (value == 0.0 && (std::bit_cast<std::uint64_t>(value) >> 63) != 0);
}

/**
 * @brief 10進数整数を文字列に変換する（charconv 非対応環境用フォールバック）
 *
 * @param v 変換する整数
 * @return auto 変換された文字列とその長さのペア
 */
template <typename T>
  requires std::same_as<T, long long> || std::same_as<T, unsigned long long>
[[nodiscard]] auto constexpr to_dec_chars_fallback(T v) noexcept {
  auto buffer = std::array<char, 21>{};
  if (v == 0) {
    buffer[0] = '0';
    return std::pair{buffer, 1uz};
  }
  bool neg = false;
  unsigned long long uv;
  if constexpr (std::is_signed_v<T>) {
    if (v < 0) {
      neg = true;
      uv = static_cast<unsigned long long>(-(v + 1)) + 1ull;
    } else
      uv = static_cast<unsigned long long>(v);
  } else {
    uv = static_cast<unsigned long long>(v);
  }
  auto i = 0uz;
  auto tmp = uv;
  while (tmp > 0) {
    ++i;
    tmp /= 10;
  }
  auto len = i + (neg ? 1 : 0);
  auto pos = len;
  tmp = uv;
  while (tmp > 0) {
    buffer[--pos] = static_cast<char>('0' + (tmp % 10));
    tmp /= 10;
  }
  if (neg)
    buffer[0] = '-';
  return std::pair{buffer, len};
}

/**
 * @brief 10進数整数を文字列に変換する
 *
 * @param v 変換する整数
 * @return auto 変換された文字列とその長さのペア
 */
template <typename T>
  requires std::same_as<T, long long> || std::same_as<T, unsigned long long>
[[nodiscard]] auto constexpr to_dec_chars(T v) noexcept {
#if FROZENCHARS_DETAIL_HAS_CHARCONV
  auto buffer = std::array<char, 21>{};
  auto const [end, ec] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), v);
  if (ec != std::errc{}) {
    return std::pair{buffer, 0uz};
  }
  return std::pair{buffer, static_cast<std::size_t>(end - buffer.data())};
#else
  return to_dec_chars_fallback(v);
#endif
}

/**
 * @brief 16進数整数を文字列に変換する
 *
 * @param value 変換する整数
 * @return auto 変換文字列とその長さのペア
 */
[[nodiscard]] auto constexpr to_hex_chars(unsigned long long value) noexcept {
  auto buffer = std::array<char, 17>{};
#if FROZENCHARS_DETAIL_HAS_CHARCONV
  auto const [end, ec] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value, 16);
  if (ec != std::errc{}) {
    return std::pair{buffer, 0uz};
  }
  return std::pair{buffer, static_cast<std::size_t>(end - buffer.data())};
#else
  if (value == 0) { buffer[0] = '0'; return std::pair{buffer, 1uz}; }
  auto i = 0uz;
  auto tmp = value;
  while (tmp > 0) { ++i; tmp >>= 4; }
  auto len = i;
  auto pos = len;
  tmp = value;
  while (tmp > 0) { auto d = tmp & 0xF; buffer[--pos] = d < 10 ? static_cast<char>('0' + d) : static_cast<char>('a' + (d - 10)); tmp >>= 4; }
  return std::pair{buffer, len};
#endif
}

/**
 * @brief 16進数整数を文字列に変換する（符号付き版）
 */
[[nodiscard]] auto constexpr to_hex_chars(long long value) noexcept {
  return to_hex_chars(static_cast<unsigned long long>(value));
}

/**
 * @brief 2進数整数を文字列に変換する
 *
 * @param v 変換する整数
 * @return auto 変換文字列とその長さのペア
 */
[[nodiscard]] auto constexpr to_bin_chars(unsigned long long v) noexcept {
  auto buffer = std::array<char, 65>{};
  if (v == 0) {
    buffer[0] = '0';
    return std::pair{buffer, 1uz};
  }
  auto i = 0uz;
  while (v > 0) {
    buffer[i++] = '0' + static_cast<char>(v % 2); v /= 2;
  }
  for (auto const j : std::views::iota(0uz, i / 2)) {
    std::swap(buffer[j], buffer[i - j - 1]);
  }
  return std::pair{buffer, i};
}

/**
 * @brief 2進数整数を文字列に変換する（符号付き版）
 */
[[nodiscard]] auto constexpr to_bin_chars(long long value) noexcept {
  return to_bin_chars(static_cast<unsigned long long>(value));
}

/**
 * @brief 8進数整数を文字列に変換する
 *
 * @param v 変換する整数
 * @return auto 変換された文字列とその長さのペア
 */
[[nodiscard]] auto constexpr to_oct_chars(unsigned long long v) noexcept {
  auto buffer = std::array<char, 23>{};
  if (v == 0) {
    buffer[0] = '0';
    return std::pair{buffer, 1uz};
  }
  auto i = 0uz;
  while (v > 0) {
    buffer[i++] = '0' + static_cast<char>(v % 8); v /= 8;
  }
  for (auto const j : std::views::iota(0uz, i / 2)) {
    std::swap(buffer[j], buffer[i - j - 1]);
  }
  return std::pair{buffer, i};
}

/**
 * @brief 8進数整数を文字列に変換する（符号付き版）
 */
[[nodiscard]] auto constexpr to_oct_chars(long long value) noexcept {
  return to_oct_chars(static_cast<unsigned long long>(value));
}

/**
 * @brief 浮動小数点数を文字列に変換する（簡易固定小数点）
 *
 * @param value 変換する浮動小数点数
 * @param precision 小数点以下の桁数
 * @return auto 変換文字列とその長さのペア
 */
[[nodiscard]] auto constexpr to_float_chars(double value, int precision) noexcept {
  auto buffer = std::array<char, 48>{};
  auto i = 0uz;

  if (value != value || value > std::numeric_limits<double>::max() || value < -std::numeric_limits<double>::max()) {
    FROZENCHARS_PRECONDITION(false, "to_float_chars: NaN/Infinity is not supported");
    return std::pair{buffer, i};
  }

  if (is_negative(value)) {
    buffer[i++] = '-'; value = -value;
  }

  if (value >= static_cast<double>(std::numeric_limits<long long>::max())) {
    FROZENCHARS_PRECONDITION(false, "to_float_chars: value exceeds long long range");
    return std::pair{buffer, i};
  }

  auto const p = std::min(std::max(0, precision), static_cast<int>(buffer.size()) - 22);

  // 15 桁以下は従来の double 演算で十分に正確かつ高速（0 桁だけは +0.5 の丸めを直接比較する）
  if (p <= 15) {
    auto integral = static_cast<long long>(value);
    auto frac_digits = 0LL;
    auto scale = 1LL;
    if (p == 0) {
      if (value - static_cast<double>(integral) >= 0.5) {
        ++integral;
      }
    } else {
      for (auto const _ : std::views::iota(0, p)) {
        (void)_;
        scale *= 10;
      }
      auto const scaled = (value - static_cast<double>(integral)) * static_cast<double>(scale) + 0.5;
      frac_digits = static_cast<long long>(scaled);
      if (frac_digits >= scale) {
        frac_digits -= scale;
        ++integral;
      }
    }
    auto const [int_data, int_len] = to_dec_chars(integral);
    for (auto const j : std::views::iota(0uz, int_len)) {
      buffer[i++] = int_data[j];
    }
    if (p > 0) {
      buffer[i++] = '.';
      for (auto d = p - 1; d >= 0; --d) {
        buffer[i + static_cast<size_t>(d)] = static_cast<char>('0' + frac_digits % 10);
        frac_digits /= 10;
      }
      i += static_cast<size_t>(p);
    }
    return std::pair{buffer, i};
  }

  // double の正確な値 M * 2^exp2 を求め、value * 10^p = M * 5^p * 2^(exp2 + p) を
  // 固定長の多倍長整数で計算する。2 進の指数部が負なら 2 のべき乗で割って
  // 最近接切り上げ（四捨五入）し、10^p 倍した整数から小数を直接取り出す。
  // これにより 2^-54 の差や高精度側で double の ULP に丸めを潰される問題を避ける。
  auto const bits = std::bit_cast<std::uint64_t>(value);
  auto const exp_bits = static_cast<int>((bits >> 52) & 0x7FFU);
  auto mantissa = bits & 0xFFFFFFFFFFFFFULL;
  auto exp2 = -1074;
  if (exp_bits != 0) {
    mantissa |= std::uint64_t{1} << 52;
    exp2 = exp_bits - 1075;
  }

  // M * 5^p < 2^114、シフト後も value * 10^p < 2^150 なので 160 bit で足りる
  auto limbs = std::array<std::uint32_t, 5>{};
  limbs[0] = static_cast<std::uint32_t>(mantissa);
  limbs[1] = static_cast<std::uint32_t>(mantissa >> 32);
  // 5^13 は 32bit に収まるので 2 回の乗算で 5^p (p <= 26) を掛ける
  for (auto remaining = p; remaining > 0;) {
    auto const chunk = remaining > 13 ? 13 : remaining;
    auto factor = std::uint32_t{1};
    for (auto const _ : std::views::iota(0, chunk)) {
      (void)_;
      factor *= 5U;
    }
    std::uint64_t carry = 0;
    for (auto& limb : limbs) {
      auto const cur = static_cast<std::uint64_t>(limb) * factor + carry;
      limb = static_cast<std::uint32_t>(cur);
      carry = cur >> 32;
    }
    remaining -= chunk;
  }

  auto const shift = exp2 + p;
  if (shift >= 0) {
    auto const word_shift = static_cast<unsigned>(shift / 32);
    auto const bit_shift = static_cast<unsigned>(shift % 32);
    for (auto j = limbs.size(); j-- > 0;) {
      auto out = 0u;
      if (j >= word_shift) {
        out = limbs[j - word_shift] << bit_shift;
        if (bit_shift != 0 && j > word_shift) {
          out |= limbs[j - word_shift - 1] >> (32 - bit_shift);
        }
      }
      limbs[j] = out;
    }
  } else {
    auto const k = -shift;
    auto const round_bit = k - 1;
    bool round_up = false;
    if (round_bit < static_cast<int>(limbs.size() * 32)) {
      round_up = ((limbs[static_cast<size_t>(round_bit) / 32] >> (round_bit % 32)) & 1U) != 0;
    }
    auto const word_shift = static_cast<unsigned>(k / 32);
    auto const bit_shift = static_cast<unsigned>(k % 32);
    for (auto j = 0uz; j < limbs.size(); ++j) {
      auto out = 0u;
      if (j + word_shift < limbs.size()) {
        out = limbs[j + word_shift] >> bit_shift;
        if (bit_shift != 0 && j + word_shift + 1 < limbs.size()) {
          out |= limbs[j + word_shift + 1] << (32 - bit_shift);
        }
      }
      limbs[j] = out;
    }
    if (round_up) {
      for (auto& limb : limbs) {
        ++limb;
        if (limb != 0) {
          break;
        }
      }
    }
  }

  // 10^p 倍された整数を下位から 10 進数字へ変換する。10^9 ずつ割って
  // 9 桁チャンクを取り出し、5 桁以上の値でも少ない回数で変換する。
  auto digits = std::array<char, 48>{};
  auto ndigits = 0uz;
  auto is_zero = true;
  for (auto const limb : limbs) {
    if (limb != 0) {
      is_zero = false;
      break;
    }
  }
  if (is_zero) {
    digits[ndigits++] = '0';
  } else {
    auto tmp = limbs;
    auto emit_chunk = [&digits, &ndigits](std::uint32_t chunk) {
      for (auto const _ : std::views::iota(0, 9)) {
        (void)_;
        digits[ndigits++] = static_cast<char>('0' + chunk % 10U);
        chunk /= 10U;
      }
    };
    while (true) {
      auto any = false;
      for (auto const limb : tmp) {
        if (limb != 0) {
          any = true;
          break;
        }
      }
      if (!any) {
        break;
      }
      std::uint64_t rem = 0;
      for (auto j = tmp.size(); j-- > 0;) {
        auto const cur = (rem << 32) | tmp[j];
        tmp[j] = static_cast<std::uint32_t>(cur / 1000000000ULL);
        rem = cur % 1000000000ULL;
      }
      emit_chunk(static_cast<std::uint32_t>(rem));
    }
    while (ndigits > 1 && digits[ndigits - 1] == '0') {
      --ndigits;
    }
  }

  if (p > 0) {
    if (static_cast<size_t>(p) >= ndigits) {
      buffer[i++] = '0';
      buffer[i++] = '.';
      for (auto const _ : std::views::iota(ndigits, static_cast<size_t>(p))) {
        (void)_;
        buffer[i++] = '0';
      }
      for (auto j = ndigits; j-- > 0;) {
        buffer[i++] = digits[j];
      }
    } else {
      for (auto j = ndigits; j-- > static_cast<size_t>(p);) {
        buffer[i++] = digits[j];
      }
      buffer[i++] = '.';
      for (auto j = static_cast<size_t>(p); j-- > 0;) {
        buffer[i++] = digits[j];
      }
    }
  } else {
    for (auto j = ndigits; j-- > 0;) {
      buffer[i++] = digits[j];
    }
  }
  return std::pair{buffer, i};
}

} // namespace frozenchars::detail
