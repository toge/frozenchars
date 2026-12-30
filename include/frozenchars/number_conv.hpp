#pragma once

#include "frozenchars/config.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#if __STDC_HOSTED__ == 1 && defined(__has_include) && __has_include(<charconv>)
#include <charconv>
#include <system_error>
#define FROZENCHARS_HAS_CHARCONV 1
#else
#define FROZENCHARS_HAS_CHARCONV 0
#include <system_error>
#endif
#include <limits>

#include "concepts.hpp"
#include "string.hpp"

namespace frozenchars::detail {

/**
 * @brief コンパイル時の浮動小数点変換で使う固定長の符号なし多倍長整数
 *
 * 10進の有効桁を正確に保持し、2進浮動小数点へ最近接偶数丸めするための最小限の演算だけを持つ。
 *
 * @tparam Limbs 32bit limb の数
 */
template <size_t Limbs>
struct big_uint {
  std::uint32_t limbs[Limbs];
  size_t size = 0;

  /// @brief ゼロ初期化された多倍長整数を構築する
  constexpr big_uint() noexcept = default;
  /**
   * @brief コピーコンストラクタ
   *
   * @param other コピー元
   */
  constexpr big_uint(big_uint const& other) noexcept : size(other.size) {
    for (size_t i = 0; i < size; ++i)
      limbs[i] = other.limbs[i];
  }
  /**
   * @brief コピー代入
   *
   * @param other 代入元
   * @return big_uint& このオブジェクト
   */
  constexpr auto operator=(big_uint const& other) noexcept -> big_uint& {
    if (this != &other) {
      size = other.size;
      for (size_t i = 0; i < size; ++i)
        limbs[i] = other.limbs[i];
    }
    return *this;
  }

  /**
   * @brief limb 数が上限を超えないことを確認する
   *
   * @param needed 必要な limb 数
   */
  constexpr void ensure_capacity(size_t needed) noexcept {
    if (needed > Limbs)
      FROZENCHARS_CONSTEVAL_FAIL("frozenchars: detail::big_uint capacity exceeded");
  }

  /// @brief 上位のゼロ limb を除去して桁数を正規化する
  constexpr void trim() noexcept {
    while (size > 0 && limbs[size - 1] == 0)
      --size;
  }

  /**
   * @brief 64bit 値を設定する
   *
   * @param v 設定する値
   */
  constexpr void set_u64(std::uint64_t v) noexcept {
    size = 0;
    while (v != 0) {
      ensure_capacity(size + 1);
      limbs[size++] = static_cast<std::uint32_t>(v);
      v >>= 32;
    }
  }

  /**
   * @brief 小さな 32bit 値を加算する
   *
   * @param v 加算する値
   */
  constexpr void add_small(std::uint32_t v) noexcept {
    std::uint64_t carry = v;
    size_t i = 0;
    while (carry != 0) {
      if (i == size) {
        ensure_capacity(size + 1);
        limbs[size++] = 0;
      }
      auto const sum = static_cast<std::uint64_t>(limbs[i]) + carry;
      limbs[i] = static_cast<std::uint32_t>(sum);
      carry = sum >> 32;
      ++i;
    }
  }

  /**
   * @brief 小さな 32bit 値を乗算する
   *
   * @param m 乗算する値
   */
  constexpr void mul_small(std::uint32_t m) noexcept {
    if (m == 0) {
      size = 0;
      return;
    }
    std::uint64_t carry = 0;
    for (size_t i = 0; i < size; ++i) {
      auto const cur = static_cast<std::uint64_t>(limbs[i]) * m + carry;
      limbs[i] = static_cast<std::uint32_t>(cur);
      carry = cur >> 32;
    }
    if (carry != 0) {
      ensure_capacity(size + 1);
      limbs[size++] = static_cast<std::uint32_t>(carry);
    }
  }

  /**
   * @brief 有効なビット長を返す
   *
   * @return size_t ビット長
   */
  [[nodiscard]] constexpr auto bit_length() const noexcept -> size_t {
    if (size == 0)
      return 0;
    auto bits = (size - 1) * 32;
    auto top = limbs[size - 1];
    while (top != 0) {
      ++bits;
      top >>= 1;
    }
    return bits;
  }

  /**
   * @brief 指定ビット数だけ左シフトする
   *
   * @param shift シフト量
   */
  constexpr void shl_bits(size_t shift) noexcept {
    if (size == 0 || shift == 0)
      return;
    auto const word_shift = shift / 32;
    auto const bit_shift = static_cast<unsigned>(shift % 32);
    auto const old_size = size;
    std::uint32_t top_carry = 0;
    if (bit_shift != 0)
      top_carry = limbs[old_size - 1] >> (32 - bit_shift);
    ensure_capacity(old_size + word_shift + (top_carry != 0 ? 1 : 0));
    for (size_t i = old_size; i-- > 0;) {
      auto out = limbs[i];
      if (bit_shift != 0) {
        auto const lower = (i == 0) ? 0u : (limbs[i - 1] >> (32 - bit_shift));
        out = (out << bit_shift) | lower;
      }
      limbs[i + word_shift] = out;
    }
    for (size_t i = 0; i < word_shift; ++i)
      limbs[i] = 0;
    size = old_size + word_shift;
    if (top_carry != 0)
      limbs[size++] = top_carry;
    trim();
  }

  /**
   * @brief 指定ビット数だけ右シフトする
   *
   * @param shift シフト量
   */
  constexpr void shr_bits(size_t shift) noexcept {
    if (size == 0 || shift == 0)
      return;
    auto const word_shift = shift / 32;
    auto const bit_shift = static_cast<unsigned>(shift % 32);
    if (word_shift >= size) {
      size = 0;
      return;
    }
    auto const new_size = size - word_shift;
    if (bit_shift == 0) {
      for (size_t i = 0; i < new_size; ++i)
        limbs[i] = limbs[i + word_shift];
    } else {
      for (size_t i = 0; i < new_size; ++i) {
        auto const lo = limbs[i + word_shift] >> bit_shift;
        auto const hi = (i + word_shift + 1 < size) ? (limbs[i + word_shift + 1] << (32 - bit_shift)) : 0u;
        limbs[i] = lo | hi;
      }
    }
    size = new_size;
    trim();
  }
};

/**
 * @brief 多倍長整数の大小比較
 * @return a < b なら負、a == b なら 0、a > b なら正
 */
template <size_t Limbs>
[[nodiscard]] constexpr auto big_compare(big_uint<Limbs> const& a, big_uint<Limbs> const& b) noexcept -> int {
  if (a.size != b.size)
    return a.size < b.size ? -1 : 1;
  for (size_t i = a.size; i-- > 0;) {
    if (a.limbs[i] != b.limbs[i])
      return a.limbs[i] < b.limbs[i] ? -1 : 1;
  }
  return 0;
}

/**
 * @brief a >= b を前提に a から b を引く
 */
template <size_t Limbs>
constexpr void big_sub(big_uint<Limbs>& a, big_uint<Limbs> const& b) noexcept {
  std::uint64_t borrow = 0;
  for (size_t i = 0; i < a.size; ++i) {
    auto const av = static_cast<std::uint64_t>(a.limbs[i]);
    auto const bv = static_cast<std::uint64_t>(i < b.size ? b.limbs[i] : 0) + borrow;
    if (av < bv) {
      a.limbs[i] = static_cast<std::uint32_t>((std::uint64_t{1} << 32) + av - bv);
      borrow = 1;
    } else {
      a.limbs[i] = static_cast<std::uint32_t>(av - bv);
      borrow = 0;
    }
  }
  a.trim();
}

/**
 * @brief a / b の商を 128bit に収まる範囲で求め、最近接偶数丸めの要否を返す
 *
 * sticky は切り捨てた下位10進桁に非ゼロが含まれることを表す。ちょうど半分の境界では
 * 切り捨て前の値より大きいため、偶数丸めではなく切り上げる。
 *
 * @return 商が 128bit に収まれば true
 */
template <size_t Limbs>
constexpr auto big_divmod_rounded(big_uint<Limbs> const& a, big_uint<Limbs> const& b, bool sticky, std::uint64_t& quotient_hi, std::uint64_t& quotient_lo, bool& round_up) noexcept -> bool {
  auto remainder = a;
  quotient_hi = 0;
  quotient_lo = 0;
  round_up = false;
  if (big_compare(remainder, b) >= 0) {
    auto qbits = remainder.bit_length() - b.bit_length() + 1;
    // 剰余の大小関係から決まる上限は真の商の桁数より 1 大きくなることがある
    while (qbits > 128) {
      auto shifted = b;
      shifted.shl_bits(qbits - 1);
      if (big_compare(remainder, shifted) >= 0)
        return false;
      --qbits;
    }
    auto shifted = b;
    shifted.shl_bits(qbits - 1);
    for (size_t idx = qbits; idx-- > 0;) {
      if (big_compare(remainder, shifted) >= 0) {
        big_sub(remainder, shifted);
        if (idx < 64)
          quotient_lo |= std::uint64_t{1} << idx;
        else
          quotient_hi |= std::uint64_t{1} << (idx - 64);
      }
      if (idx > 0)
        shifted.shr_bits(1);
    }
  }
  auto twice = remainder;
  twice.shl_bits(1);
  auto const cmp = big_compare(twice, b);
  if (cmp > 0 || (cmp == 0 && (sticky || (quotient_lo & 1ULL) != 0)))
    round_up = true;
  return true;
}

} // namespace frozenchars::detail

namespace frozenchars {

/**
 * @brief 文字列を数値に変換する
 *
 * @tparam T 変換後の型
 * @tparam N 文字列の長さ (終端文字'\0'を含む)
 * @param str 対象文字列
 * @return 変換後の数値。不正な形式は std::errc::invalid_argument、
 *         桁あふれは std::errc::result_out_of_range を保持する expected
 */
template <typename T, size_t N>
  requires ParseNumberTarget<T>
[[nodiscard]] auto constexpr parse_number(FrozenString<N> const& str) noexcept -> std::expected<T, std::errc> {
  auto const sv = str.sv();
  if (sv.empty()) {
    return std::unexpected(std::errc::invalid_argument);
  }

  size_t start = 0;
  bool neg = false;
  if (sv[0] == '-') {
    neg = true;
    start = 1;
  } else if (sv[0] == '+') {
    start = 1;
  }

  if (start >= sv.size()) {
    return std::unexpected(std::errc::invalid_argument);
  }

  // 整数型の場合は std::from_chars を使用して変換する
  if constexpr (std::integral<T>) {
    int base = 10;
    if (sv.size() > start + 1 && sv[start] == '0') {
      if (sv.size() > start + 2 && (sv[start + 1] == 'x' || sv[start + 1] == 'X')) {
        base = 16;
        start += 2;
      } else if (sv.size() > start + 2 && (sv[start + 1] == 'b' || sv[start + 1] == 'B')) {
        base = 2;
        start += 2;
      } else if (sv.size() > start + 2 && (sv[start + 1] == 'o' || sv[start + 1] == 'O')) {
        base = 8;
        start += 2;
      }
    }

    if (start >= sv.size()) {
      return std::unexpected(std::errc::invalid_argument);
    }

    if constexpr (std::unsigned_integral<T>) {
      if (neg) {
        // 符号なし型でも "-0" は 0 として受理し、負の非ゼロ値は不正入力とする
        bool all_zero = true;
        for (size_t j = start; j < sv.size(); ++j) {
          if (sv[j] != '0') {
            all_zero = false;
            break;
          }
        }
        if (!all_zero) {
          return std::unexpected(std::errc::invalid_argument);
        }
      }
    }

#if FROZENCHARS_HAS_CHARCONV == 0
    // charconv が無い環境では手動パース
    {
      // 不正文字は桁あふれより前に invalid_argument として返す（浮動小数点版と統一）
      auto const is_valid_digit = [base](char c) noexcept {
        if (c >= '0' && c <= '9') {
          return c - '0' < base;
        }
        return base == 16 && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'));
      };
      for (size_t j = start; j < sv.size(); ++j) {
        if (!is_valid_digit(sv[j])) {
          return std::unexpected(std::errc::invalid_argument);
        }
      }
      unsigned long long acc = 0;
      for (size_t i = start; i < sv.size(); ++i) {
        char c = sv[i];
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') digit = 10 + (c - 'a');
        else if (base == 16 && c >= 'A' && c <= 'F') digit = 10 + (c - 'A');
        else if (base == 2 && (c == '0' || c == '1')) digit = c - '0';
        else if (base == 8 && c >= '0' && c <= '7') digit = c - '0';
        else {
          return std::unexpected(std::errc::invalid_argument);
        }
        if (digit < 0 || digit >= base) {
          return std::unexpected(std::errc::invalid_argument);
        }
        if (acc > (std::numeric_limits<unsigned long long>::max() - static_cast<unsigned long long>(digit)) / static_cast<unsigned long long>(base)) {
          return std::unexpected(std::errc::result_out_of_range);
        }
        acc = acc * static_cast<unsigned long long>(base) + static_cast<unsigned long long>(digit);
      }
      if constexpr (std::same_as<T, unsigned long long>) {
        return static_cast<T>(acc);
      } else if constexpr (std::unsigned_integral<T>) {
        if (acc > static_cast<unsigned long long>(std::numeric_limits<T>::max())) {
          return std::unexpected(std::errc::result_out_of_range);
        }
        return static_cast<T>(acc);
      } else {
        if (!neg) {
          if (acc > static_cast<unsigned long long>(std::numeric_limits<T>::max())) {
            return std::unexpected(std::errc::result_out_of_range);
          }
          return static_cast<T>(acc);
        } else {
          auto max_abs = static_cast<unsigned long long>(std::numeric_limits<T>::max()) + 1ULL;
          if (acc > max_abs) {
            return std::unexpected(std::errc::result_out_of_range);
          }
          if (acc == max_abs) return std::numeric_limits<T>::min();
          return static_cast<T>(-static_cast<long long>(acc));
        }
      }
    }
#else
    if constexpr (std::same_as<T, unsigned long long>) {
      T res = 0;
      auto const [ptr, ec] = std::from_chars(sv.data() + start, sv.data() + sv.size(), res, base);
      if (ec == std::errc::invalid_argument || ptr != sv.data() + sv.size()) {
        return std::unexpected(std::errc::invalid_argument);
      }
      if (ec == std::errc::result_out_of_range) {
        return std::unexpected(std::errc::result_out_of_range);
      }
      return res;
    } else if constexpr (std::unsigned_integral<T>) {
      unsigned long long res = 0;
      auto const [ptr, ec] = std::from_chars(sv.data() + start, sv.data() + sv.size(), res, base);
      if (ec == std::errc::invalid_argument || ptr != sv.data() + sv.size()) {
        return std::unexpected(std::errc::invalid_argument);
      }
      if (ec == std::errc::result_out_of_range) {
        return std::unexpected(std::errc::result_out_of_range);
      }
      if (res > static_cast<unsigned long long>(std::numeric_limits<T>::max())) {
        return std::unexpected(std::errc::result_out_of_range);
      }
      return static_cast<T>(res);
    } else {
      unsigned long long res = 0;
      auto const [ptr, ec] = std::from_chars(sv.data() + start, sv.data() + sv.size(), res, base);
      if (ec == std::errc::invalid_argument || ptr != sv.data() + sv.size()) {
        return std::unexpected(std::errc::invalid_argument);
      }
      if (ec == std::errc::result_out_of_range) {
        return std::unexpected(std::errc::result_out_of_range);
      }
      if (neg) {
        auto const max_abs = static_cast<unsigned long long>(std::numeric_limits<T>::max()) + 1ULL;
        if (res > max_abs) {
          return std::unexpected(std::errc::result_out_of_range);
        }
        if (res == max_abs) {
          return std::numeric_limits<T>::min();
        }
        return static_cast<T>(-static_cast<long long>(res));
      } else {
        if (res > static_cast<unsigned long long>(std::numeric_limits<T>::max())) {
          return std::unexpected(std::errc::result_out_of_range);
        }
        return static_cast<T>(res);
      }
    }
#endif // FROZENCHARS_HAS_CHARCONV
  // 実数型の場合はランタイムではstd::from_chars, コンパイル時は独自実装で変換する
  } else if constexpr (std::floating_point<T>) {
#if FROZENCHARS_HAS_CHARCONV
    // ランタイムパス: std::from_chars でロケール非依存かつIEEE754準拠の正確な変換を行う。
    // long double など from_chars のオーバーロードが無い型は下のコンパイル時実装を使う。
    if constexpr (requires(T& value, char const* first, char const* last) { std::from_chars(first, last, value); }) {
      if (!std::is_constant_evaluated()) {
        // from_chars は先頭 '+' を受理しないため1文字スキップする。'-' は from_chars が処理する。
        // ponytail: general フォーマット固定。16進float "0x1.8p3" は解さないが依存箇所なし。
        if (sv.size() > 1 && sv[0] == '+' && (sv[1] == '+' || sv[1] == '-')) {
          return std::unexpected(std::errc::invalid_argument);
        }
        char const* first = sv.data() + (sv[0] == '+' ? 1 : 0);
        char const* last = sv.data() + sv.size();
        T result{};
        auto const [ptr, ec] = std::from_chars(first, last, result);
        if (ec == std::errc::invalid_argument || ptr != last) {
          return std::unexpected(std::errc::invalid_argument);
        }
        if (ec == std::errc::result_out_of_range) {
          return std::unexpected(std::errc::result_out_of_range);
        }
        // コンパイル時パスは inf/nan を解さないため、非有限値は同じく不正入力として扱う
        if (result != result || result == std::numeric_limits<T>::infinity() || result == -std::numeric_limits<T>::infinity()) {
          return std::unexpected(std::errc::invalid_argument);
        }
        return result;
      }
    }
#endif // FROZENCHARS_HAS_CHARCONV

    // コンパイル時パス: 10進文字列を正確な有理数として解釈し、多倍長整数で
    // 最近接偶数丸め (round-to-nearest-even) を行う。std::from_chars と結果を一致させる。
    constexpr int DIGITS = std::numeric_limits<T>::digits;
    static_assert(std::numeric_limits<T>::radix == 2 && DIGITS <= 128, "parse_number: only binary floating-point types up to 128-bit significand are supported");
    constexpr int MIN_EXPONENT = std::numeric_limits<T>::min_exponent;
    constexpr int MAX_EXPONENT = std::numeric_limits<T>::max_exponent;
    constexpr int MIN_SUBNORMAL_EXP = MIN_EXPONENT - DIGITS; // double: -1074, float: -149
    constexpr int MIN_NORMAL_EXP = MIN_EXPONENT - 1;         // double: -1022, float: -126
    constexpr int MAX_BINARY_EXP = MAX_EXPONENT - 1;         // double: 1023, float: 127
    // 最小サブノーマルの半分 (2^(min_subnormal-1)) の桁数。これより小さい値は 0 に丸まる
    constexpr int MIN_DEC_EXP = [] {
      constexpr int K = -MIN_SUBNORMAL_EXP + 1;
      return -((K * 30103 + 99999) / 100000);
    }();
    constexpr int MAX_DEC_EXP = std::numeric_limits<T>::max_exponent10;
    // 厳密な2進浮動小数点の中間値は有限桁の10進小数で表せるため、それより十分多くの
    // 有効桁を残せば丸めの境界を正確に判定できる。以降の桁は sticky として扱う。
    constexpr int MAX_SIG_DIGITS = -MIN_SUBNORMAL_EXP + DIGITS + 16;

    // big_uint の必要容量の上界（すべて bit 単位）。
    //   D_cap < 10^MAX_SIG_DIGITS               : log2(10) ≈ 3.322 bit/桁
    //   scale10 = dec_exp + 1 - sig_count       : [MIN_DEC_EXP + 1 - MAX_SIG_DIGITS, MAX_DEC_EXP]
    //   numerator = D_cap * 5^scale10 (正)      : log2(5) ≈ 2.322 bit/桁
    //   denominator = 5^(-scale10) (負)
    //   a/b は shift2 = scale10 - q だけ左シフトされ、q は最低 MIN_SUBNORMAL_EXP、
    //   最高は 10^(MAX_DEC_EXP+1) 未満の2進指数から求まる値。
    // さらに割り算の b << (qbits-1) と 2*remainder の余裕を +128 bit 確保する。
    constexpr int MIN_SCALE10 = MIN_DEC_EXP + 1 - MAX_SIG_DIGITS;
    constexpr int MAX_SCALE10 = MAX_DEC_EXP;
    constexpr int Q_MAX = ((MAX_DEC_EXP + 1) * 3322 + 999) / 1000 - (DIGITS - 1);
    constexpr int ABS_SCALE10_MAX = MAX_SCALE10 > -MIN_SCALE10 ? MAX_SCALE10 : -MIN_SCALE10;
    constexpr int ABS_Q_MAX = Q_MAX > -MIN_SUBNORMAL_EXP ? Q_MAX : -MIN_SUBNORMAL_EXP;
    constexpr size_t DIGITS_BITS = (static_cast<size_t>(MAX_SIG_DIGITS) * 3322 + 999) / 1000;
    constexpr size_t NUMERATOR_BITS = DIGITS_BITS + (static_cast<size_t>(MAX_SCALE10) * 2322 + 999) / 1000;
    constexpr size_t DENOMINATOR_BITS = (static_cast<size_t>(-MIN_SCALE10) * 2322 + 999) / 1000;
    constexpr size_t BASE_BITS = NUMERATOR_BITS > DENOMINATOR_BITS ? NUMERATOR_BITS : DENOMINATOR_BITS;
    constexpr size_t REQUIRED_BITS = BASE_BITS + static_cast<size_t>(ABS_SCALE10_MAX + ABS_Q_MAX) + 128;
    constexpr size_t BIG_LIMBS = static_cast<size_t>((4 * MAX_SIG_DIGITS + 3 * MAX_EXPONENT + 512 + 31) / 32);
    static_assert(BIG_LIMBS * 32 >= REQUIRED_BITS, "parse_number: big_uint capacity is insufficient for the worst-case bound");
    using Big = detail::big_uint<BIG_LIMBS>;

    std::array<char, static_cast<size_t>(MAX_SIG_DIGITS)> digits;
    size_t sig_count = 0;
    size_t total_sig_digits = 0;
    long long frac_digits = 0;
    bool has_digits = false;
    bool seen_dot = false;
    bool started = false;
    bool sticky = false;
    size_t i = start;
    while (i < sv.size()) {
      auto const c = sv[i];
      if (c >= '0' && c <= '9') {
        has_digits = true;
        if (seen_dot)
          ++frac_digits;
        if (!started) {
          if (c != '0') {
            started = true;
            digits[sig_count++] = c;
            ++total_sig_digits;
          }
        } else {
          ++total_sig_digits;
          if (sig_count < static_cast<size_t>(MAX_SIG_DIGITS)) {
            digits[sig_count++] = c;
          } else if (c != '0') {
            sticky = true;
          }
        }
        ++i;
      } else if (c == '.' && !seen_dot) {
        seen_dot = true;
        ++i;
      } else if (c == 'e' || c == 'E') {
        break;
      } else {
        return std::unexpected(std::errc::invalid_argument);
      }
    }

    long long exponent_part = 0;
    if (i < sv.size() && (sv[i] == 'e' || sv[i] == 'E')) {
      ++i;
      bool exponent_negative = false;
      if (i < sv.size() && sv[i] == '-') {
        exponent_negative = true;
        ++i;
      } else if (i < sv.size() && sv[i] == '+') {
        ++i;
      }
      bool has_exp_digits = false;
      while (i < sv.size() && sv[i] >= '0' && sv[i] <= '9') {
        // 指数の桁あふれを防ぐ。範囲外の値は後段の桁数チェックで弾く
        if (exponent_part < 1000000)
          exponent_part = exponent_part * 10 + static_cast<long long>(sv[i] - '0');
        ++i;
        has_exp_digits = true;
      }
      if (!has_exp_digits)
        return std::unexpected(std::errc::invalid_argument);
      if (exponent_negative)
        exponent_part = -exponent_part;
    }
    if (!has_digits || i < sv.size())
      return std::unexpected(std::errc::invalid_argument);
    if (!started)
      return neg ? -T(0) : T(0);
    // 末尾の 0 は落として多倍長整数の桁数を減らす（dec_exp は変わらない）
    while (sig_count > 1 && digits[sig_count - 1] == '0')
      --sig_count;

    long long const dec_exp = static_cast<long long>(total_sig_digits) - 1 + exponent_part - frac_digits;
    if (dec_exp > MAX_DEC_EXP || dec_exp < MIN_DEC_EXP)
      return std::unexpected(std::errc::result_out_of_range);

    // value = numerator / denominator * 2^scale10 の形で厳密に表現する。
    // 多倍長整数の小定数乗算は 9 桁 / 5^13 単位にまとめて回数を減らす。
    Big numerator{};
    for (size_t k = 0; k < sig_count;) {
      auto const chunk_len = sig_count - k < 9 ? sig_count - k : 9;
      std::uint32_t chunk = 0;
      std::uint32_t factor = 1;
      for (size_t j = 0; j < chunk_len; ++j) {
        chunk = chunk * 10 + static_cast<std::uint32_t>(digits[k + j] - '0');
        factor *= 10;
      }
      numerator.mul_small(factor);
      numerator.add_small(chunk);
      k += chunk_len;
    }
    auto const mul_pow5 = [](Big& v, long long n) {
      while (n > 0) {
        auto const chunk = n > 13 ? 13 : static_cast<int>(n);
        std::uint32_t factor = 1;
        for (int j = 0; j < chunk; ++j)
          factor *= 5;
        v.mul_small(factor);
        n -= chunk;
      }
    };
    long long const scale10 = dec_exp + 1 - static_cast<long long>(sig_count);
    Big denominator{};
    denominator.set_u64(1);
    if (scale10 >= 0)
      mul_pow5(numerator, scale10);
    else
      mul_pow5(denominator, -scale10);

    // 2進指数 binary_exp = floor(log2(value)) を厳密に求める
    auto const bit_diff = static_cast<long long>(numerator.bit_length()) - static_cast<long long>(denominator.bit_length());
    long long floor_log2_base = 0;
    if (bit_diff >= 0) {
      auto shifted = denominator;
      shifted.shl_bits(static_cast<size_t>(bit_diff));
      floor_log2_base = detail::big_compare(numerator, shifted) >= 0 ? bit_diff : bit_diff - 1;
    } else {
      auto shifted = numerator;
      shifted.shl_bits(static_cast<size_t>(-bit_diff));
      floor_log2_base = detail::big_compare(shifted, denominator) >= 0 ? bit_diff : bit_diff - 1;
    }
    long long const binary_exp = floor_log2_base + scale10;

    // 正規化数は仮数部 DIGITS bit に合わせ、サブノーマルは最小桁位置に固定する
    long long q = binary_exp >= MIN_NORMAL_EXP ? binary_exp - (DIGITS - 1) : MIN_SUBNORMAL_EXP;

    long long const shift2 = scale10 - q;
    Big a{};
    Big b{};
    if (shift2 >= 0) {
      a = numerator;
      a.shl_bits(static_cast<size_t>(shift2));
      b = denominator;
    } else {
      a = numerator;
      b = denominator;
      b.shl_bits(static_cast<size_t>(-shift2));
    }

    std::uint64_t significand_hi = 0;
    std::uint64_t significand_lo = 0;
    bool round_up = false;
    if (!detail::big_divmod_rounded(a, b, sticky, significand_hi, significand_lo, round_up))
      return std::unexpected(std::errc::result_out_of_range);
    if (round_up) {
      bool overflow = false;
      if (significand_lo != std::numeric_limits<std::uint64_t>::max()) {
        ++significand_lo;
      } else {
        significand_lo = 0;
        if (significand_hi != std::numeric_limits<std::uint64_t>::max()) {
          ++significand_hi;
        } else {
          significand_hi = 0;
          overflow = true;
        }
      }
      if (overflow) {
        // DIGITS == 128 の型で 2^128 に繰り上がった場合は正規化して指数を進める
        significand_hi = std::uint64_t{1} << 63;
        ++q;
      }
    }

    auto const bit_length_u64 = [](std::uint64_t v) {
      size_t bits = 0;
      while (v != 0) {
        ++bits;
        v >>= 1;
      }
      return bits;
    };
    auto significand_bits = significand_hi != 0 ? 64 + bit_length_u64(significand_hi) : bit_length_u64(significand_lo);
    if (significand_bits == 0)
      return std::unexpected(std::errc::result_out_of_range);
    if (significand_bits == static_cast<size_t>(DIGITS) + 1) {
      // 丸めで 2^DIGITS に繰り上がった場合は正規化して指数を進める
      significand_lo = (significand_lo >> 1) | ((significand_hi & 1ULL) << 63);
      significand_hi >>= 1;
      --significand_bits;
      ++q;
    }
    if (q + static_cast<long long>(significand_bits) - 1 > MAX_BINARY_EXP)
      return std::unexpected(std::errc::result_out_of_range);

    // 仮数部は DIGITS bit に収まるので T への変換は厳密。2 のべき乗の乗除算も厳密。
    T result{};
    if constexpr (DIGITS <= 64) {
      result = static_cast<T>(significand_lo);
    } else {
      T two64 = T(1);
      for (int k = 0; k < 64; ++k)
        two64 *= T(2);
      result = static_cast<T>(significand_hi) * two64 + static_cast<T>(significand_lo);
    }
    // 2^|q| を指数の2進分解でまとめて掛け合わせる（1 回ずつのループより高速）
    auto const scale_pow2 = [&result](long long exponent) {
      bool const negative = exponent < 0;
      auto e = static_cast<std::uint64_t>(negative ? -exponent : exponent);
      T factor = negative ? T(0.5) : T(2);
      while (e != 0) {
        if ((e & 1U) != 0)
          result *= factor;
        e >>= 1;
        if (e != 0)
          factor *= factor;
      }
    };
    scale_pow2(q);
    return neg ? -result : result;
  } else {
    return std::unexpected(std::errc::invalid_argument);
  }
}

/**
 * @brief 文字列リテラルを数値へ変換する
 *
 * @tparam T 変換先の数値型（ParseNumberTarget を満たす型）
 * @tparam N 文字列リテラルの長さ (終端文字'\0'を含む)
 * @param str 対象文字列リテラル
 * @return 変換結果。不正な形式は std::errc::invalid_argument、
 *         桁あふれは std::errc::result_out_of_range を保持する expected
 */
template <typename T, size_t N>
  requires ParseNumberTarget<T>
[[nodiscard]] auto constexpr parse_number(char const (&str)[N]) noexcept -> std::expected<T, std::errc> {
  return parse_number<T>(FrozenString{str});
}

} // namespace frozenchars
