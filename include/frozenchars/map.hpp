#pragma once

#include "config.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>

#include "string.hpp"
#include "detail/frozen_map_entry.hpp"
#include "detail/indexed_iterator.hpp"
#include "detail/unique_keys.hpp"

#if defined(__SSE4_2__) && (defined(__x86_64__) || defined(_M_X64))
#include <nmmintrin.h>
#elif defined(__aarch64__) && defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#endif

namespace frozenchars {

namespace detail {

/**
 * @brief std::forward_like の互換実装
 * @details std::forward_like と同名だと ADL 経由で衝突するため、異なる名前を使用する。
 *          __cpp_lib_forward_like が定義されている場合は std::forward_like に委譲し、
 *          未サポートの場合はフォールバック実装を返す。
 * @tparam Self 価値カテゴリと const 性の基準となる型
 * @tparam T 変換対象の値の型
 * @param x 変換対象の値への参照
 * @return Self の価値カテゴリ・const 性を反映した x への参照
 */
template <typename Self, typename T>
[[nodiscard]] constexpr auto&& forward_like_dispatch(T&& x) noexcept {
  return std::forward_like<Self>(std::forward<T>(x));
}

/**
 * @brief forward_like_dispatch の戻り値型を得るエイリアス
 */
template <typename Self, typename T>
using forward_like_t = decltype(forward_like_dispatch<Self>(std::declval<T&>()));

/**
 * @brief ソフトウェア版 CRC32C (Castagnoli) 実装 (Constexpr用)
 */
namespace crc32c {

static constexpr std::uint32_t k_polynomial = 0x82F63B78;  // CRC32C (Castagnoli) の生成多項式（リフレクト済み）

/**
 * @brief CRC32C の単一バイト処理用テーブルをコンパイル時に生成する
 *
 * @return std::array<std::uint32_t, 256> 256 エントリのルックアップテーブル
 */
[[nodiscard]] consteval auto make_table() noexcept {
  std::array<std::uint32_t, 256> table{};
  for (std::uint32_t i = 0; i < 256; ++i) {
    std::uint32_t res = i;
    for (int j = 0; j < 8; ++j) res = (res >> 1) ^ (res & 1 ? k_polynomial : 0);
    table[i] = res;
  }
  return table;
}

static constexpr auto k_table = make_table();  // 生成済み CRC32C テーブル

/**
 * @brief 1 バイト分の CRC32C 更新を行う
 *
 * @param crc これまでの CRC 値
 * @param byte 入力バイト
 * @return std::uint32_t 更新後の CRC 値
 */
constexpr auto update_byte(std::uint32_t crc, std::uint8_t byte) noexcept -> std::uint32_t {
  return (crc >> 8) ^ k_table[(crc ^ byte) & 0xFF];  // 下位 8 ビットでテーブルを索引
}

#if defined(__SSE4_2__) && (defined(__x86_64__) || defined(_M_X64))
/// @brief SSE4.2 CRC32 命令 (64bit) を実行する
[[nodiscard]] constexpr auto hw_crc64(std::uint32_t crc, std::uint64_t word) noexcept -> std::uint32_t {
  return static_cast<std::uint32_t>(_mm_crc32_u64(crc, word));
}
/// @brief SSE4.2 CRC32 命令 (32bit) を実行する
[[nodiscard]] constexpr auto hw_crc32(std::uint32_t crc, std::uint32_t word) noexcept -> std::uint32_t {
  return _mm_crc32_u32(crc, word);
}
/// @brief SSE4.2 CRC32 命令 (16bit) を実行する
[[nodiscard]] constexpr auto hw_crc16(std::uint32_t crc, std::uint16_t word) noexcept -> std::uint32_t {
  return _mm_crc32_u16(crc, word);
}
/// @brief SSE4.2 CRC32 命令 (8bit) を実行する
[[nodiscard]] constexpr auto hw_crc8(std::uint32_t crc, std::uint8_t byte) noexcept -> std::uint32_t {
  return _mm_crc32_u8(crc, byte);
}
#elif defined(__aarch64__) && defined(__ARM_FEATURE_CRC32)
/// @brief ARM CRC32 命令 (64bit) を実行する
[[nodiscard]] constexpr auto hw_crc64(std::uint32_t crc, std::uint64_t word) noexcept -> std::uint32_t {
  return __crc32cd(crc, word);
}
/// @brief ARM CRC32 命令 (32bit) を実行する
[[nodiscard]] constexpr auto hw_crc32(std::uint32_t crc, std::uint32_t word) noexcept -> std::uint32_t {
  return __crc32cw(crc, word);
}
/// @brief ARM CRC32 命令 (16bit) を実行する
[[nodiscard]] constexpr auto hw_crc16(std::uint32_t crc, std::uint16_t word) noexcept -> std::uint32_t {
  return __crc32ch(crc, word);
}
/// @brief ARM CRC32 命令 (8bit) を実行する
[[nodiscard]] constexpr auto hw_crc8(std::uint32_t crc, std::uint8_t byte) noexcept -> std::uint32_t {
  return __crc32cb(crc, byte);
}
#endif

} // namespace crc32c

/**
 * @brief メモリからリトルエンディアン順の多バイト整数を安全に読み込む
 * @tparam T 読み込む整数型（std::uint16_t / std::uint32_t / std::uint64_t）
 * @param p 読み込み元
 * @return T 先頭バイトが最下位バイトとなる整数値
 */
template <std::unsigned_integral T>
  requires(!std::same_as<T, bool>)
[[nodiscard]] inline auto load_le(char const* p) noexcept -> T {
  if constexpr (std::endian::native == std::endian::little) {
    T v{};
    std::memcpy(&v, p, sizeof(T));
    return v;
  } else if constexpr (std::endian::native == std::endian::big) {
    T v{};
    std::memcpy(&v, p, sizeof(T));
    return std::byteswap(v);
  } else {
    T v = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
      v = static_cast<T>(v | (static_cast<T>(static_cast<unsigned char>(p[i])) << (i * 8)));
    }
    return v;
  }
}

/**
 * @brief ハッシュアルゴリズム: ハードウェア命令（SSE4.2 / ARM CRC32）を使用、そうでなければソフトウェア実装
 * @details CRC32C は GF(2) 上のアフィン写像のため、同じ長さのキーではシードを変えてもキー間の差分が変化せず、
 *          CRC32C が一致する同長キーは全シードで衝突する。これを避けるため、同じ入力を走査しながら
 *          シードを 64bit 全体へ乗算で拡散し、キー断片を加算・奇数乗算・xor-shift で混ぜた補助ハッシュも合成する。
 */
constexpr auto hash_impl(std::string_view key, std::uint32_t seed) noexcept -> std::uint64_t {
  auto h = [key, seed]() -> std::uint64_t {
    constexpr auto k_aux_offset = 0xcbf29ce484222325ull; // 補助ハッシュの初期値（FNV-1a 64bit の offset basis）
    constexpr auto k_aux_prime = 0x100000001b3ull;       // FNV-1a 64bit の prime（奇数乗算で可逆）
    constexpr auto k_seed_mix = 0x9e3779b97f4a7c15ull;   // シードを 64bit 全体へ拡散する乗算定数
    auto aux = k_aux_offset ^ (static_cast<std::uint64_t>(seed) * k_seed_mix);
    // 加算・奇数乗算と GF(2) の xor-shift を交互に適用し、複数ワード間の加算差分相殺を防ぐ
    auto const mix_aux = [&aux](std::uint64_t word) noexcept {
      aux = (aux + word) * k_aux_prime;
      aux ^= aux >> 31;
    };
    auto const n = key.size();
    auto const d = key.data();
    if (!std::is_constant_evaluated()) {
#if (defined(__SSE4_2__) && (defined(__x86_64__) || defined(_M_X64))) || (defined(__aarch64__) && defined(__ARM_FEATURE_CRC32))
      std::uint32_t crc = seed;
      std::size_t i = 0;
      for (; i + 8 <= n; i += 8) {
        auto const word = load_le<std::uint64_t>(d + i);
        crc = crc32c::hw_crc64(crc, word);
        mix_aux(word);
      }
      if (i < n) {
        std::uint64_t tail = 0;
        unsigned shift = 0;
        if (i + 4 <= n) {
          auto const word = load_le<std::uint32_t>(d + i);
          crc = crc32c::hw_crc32(crc, word);
          tail |= static_cast<std::uint64_t>(word) << shift;
          shift += 32;
          i += 4;
        }
        if (i + 2 <= n) {
          auto const word = load_le<std::uint16_t>(d + i);
          crc = crc32c::hw_crc16(crc, word);
          tail |= static_cast<std::uint64_t>(word) << shift;
          shift += 16;
          i += 2;
        }
        if (i < n) {
          auto const byte = static_cast<std::uint8_t>(d[i]);
          crc = crc32c::hw_crc8(crc, byte);
          tail |= static_cast<std::uint64_t>(byte) << shift;
        }
        mix_aux(tail);
      }
      return aux ^ static_cast<std::uint64_t>(crc);
#endif
      // SSE4.2 / ARM CRC32 のどちらも使えない環境では if ブロックを抜けてソフトウェア実装へフォールバックする
    }
    std::uint32_t crc = seed;
    std::size_t i = 0;
    for (; i + 8 <= n; i += 8) {
      std::uint64_t word = 0;
      for (std::size_t j = 0; j < 8; ++j) {
        auto const byte = static_cast<std::uint8_t>(d[i + j]);
        word |= static_cast<std::uint64_t>(byte) << (j * 8);
        crc = crc32c::update_byte(crc, byte);
      }
      mix_aux(word);
    }
    if (i < n) {
      std::uint64_t word = 0;
      for (std::size_t j = 0; i < n; ++i, ++j) {
        auto const byte = static_cast<std::uint8_t>(d[i]);
        word |= static_cast<std::uint64_t>(byte) << (j * 8);
        crc = crc32c::update_byte(crc, byte);
      }
      mix_aux(word);
    }
    return aux ^ static_cast<std::uint64_t>(crc);
  }();
  // 仕上げの xor-shift: 補助ハッシュ側の奇数乗算を活かしつつ上位ビットを下位へ拡散する
  h ^= h >> 33;
  h ^= h >> 17;
  return h;
}

/**
 * @brief CHD 2 段ハッシュ用の 1 パスハッシュペア（バケット決定用 h1 とスロット混合用 h2）
 */
struct chd_hash_pair {
  std::uint64_t h1;  ///< 1 段目バケット決定および混合ベース用 64bit ハッシュ
  std::uint64_t h2;  ///< 2 段目シード混合用 64bit ハッシュ（奇数保証）
};

/**
 * @brief キーを 1 パスのみ走査して CHD 用の独立 2 成分ハッシュ (h1, h2) を算出する
 *
 * @param key 入力キー
 * @return chd_hash_pair (h1, h2)
 */
[[nodiscard]] constexpr auto hash_pair_impl(std::string_view key) noexcept -> chd_hash_pair {
  constexpr auto k_aux_offset = 0xcbf29ce484222325ull;
  constexpr auto k_aux_prime = 0x100000001b3ull;
  auto aux = k_aux_offset;
  auto const mix_aux = [&aux](std::uint64_t word) noexcept {
    aux = (aux + word) * k_aux_prime;
    aux ^= aux >> 31;
  };
  auto const n = key.size();
  auto const d = key.data();
  std::uint32_t crc = 0;
  auto const finalize = [](std::uint64_t a, std::uint32_t c) noexcept -> chd_hash_pair {
    auto h1 = a ^ static_cast<std::uint64_t>(c);
    h1 ^= h1 >> 33;
    h1 ^= h1 >> 17;
    auto h2 = (a * 0x9e3779b97f4a7c15ull) ^ (static_cast<std::uint64_t>(c) * 0xbf58476d1ce4e5b9ull);
    h2 ^= h2 >> 30;
    h2 |= 1ull;
    return {h1, h2};
  };
  if (!std::is_constant_evaluated()) {
#if (defined(__SSE4_2__) && (defined(__x86_64__) || defined(_M_X64))) || (defined(__aarch64__) && defined(__ARM_FEATURE_CRC32))
    std::size_t i = 0;
    for (; i + 8 <= n; i += 8) {
      auto const word = load_le<std::uint64_t>(d + i);
      crc = crc32c::hw_crc64(crc, word);
      mix_aux(word);
    }
    if (i < n) {
      std::uint64_t tail = 0;
      unsigned shift = 0;
      if (i + 4 <= n) {
        auto const word = load_le<std::uint32_t>(d + i);
        crc = crc32c::hw_crc32(crc, word);
        tail |= static_cast<std::uint64_t>(word) << shift;
        shift += 32;
        i += 4;
      }
      if (i + 2 <= n) {
        auto const word = load_le<std::uint16_t>(d + i);
        crc = crc32c::hw_crc16(crc, word);
        tail |= static_cast<std::uint64_t>(word) << shift;
        shift += 16;
        i += 2;
      }
      if (i < n) {
        auto const byte = static_cast<std::uint8_t>(d[i]);
        crc = crc32c::hw_crc8(crc, byte);
        tail |= static_cast<std::uint64_t>(byte) << shift;
      }
      mix_aux(tail);
    }
    return finalize(aux, crc);
#endif
  }
  std::size_t i = 0;
  for (; i + 8 <= n; i += 8) {
    std::uint64_t word = 0;
    for (std::size_t j = 0; j < 8; ++j) {
      auto const byte = static_cast<std::uint8_t>(d[i + j]);
      word |= static_cast<std::uint64_t>(byte) << (j * 8);
      crc = crc32c::update_byte(crc, byte);
    }
    mix_aux(word);
  }
  if (i < n) {
    std::uint64_t word = 0;
    for (std::size_t j = 0; i < n; ++i, ++j) {
      auto const byte = static_cast<std::uint8_t>(d[i]);
      word |= static_cast<std::uint64_t>(byte) << (j * 8);
      crc = crc32c::update_byte(crc, byte);
    }
    mix_aux(word);
  }
  return finalize(aux, crc);
}

/**
 * @brief CHD 2 段目のスロットハッシュを 1 パスハッシュペアとシードの整数演算のみで算出する
 *
 * @param hp 1 パスハッシュペア
 * @param seed バケットごとのシード値（1 以上）
 * @return std::uint64_t 混合後ハッシュ値
 */
[[nodiscard]] constexpr auto chd_mix(chd_hash_pair hp, std::uint32_t seed) noexcept -> std::uint64_t {
  auto const s = static_cast<std::uint64_t>(seed);
  auto x = hp.h1 ^ (hp.h2 * s + s * 0x9e3779b97f4a7c15ull);
  x ^= x >> 33;
  x *= 0xff51afd7ed558ccdull;
  x ^= x >> 33;
  return x;
}

/**
 * @brief 引数以上の最小の 2 のべき乗を求める
 *
 * @param n 基準値
 * @return std::size_t n 以上の最小の 2 のべき乗
 */
[[nodiscard]] consteval auto next_pow2(std::size_t n) noexcept -> std::size_t {
  std::size_t res = 1; while (res < n) res <<= 1; return res;
}

/**
 * @brief テーブルサイズに応じた適切なインデックス型を選択する
 */
template <std::size_t TableSize>
using index_type_t = std::conditional_t<(TableSize < 127), std::int8_t,
                    std::conditional_t<(TableSize < 32767), std::int16_t, std::int32_t>>;

/**
 * @brief ルックアップテーブルのメタデータとシード値の探索結果
 */
template <std::size_t TableSize, std::size_t KeyCount>
struct lookup_seed_result {
  using index_t = index_type_t<KeyCount>;
  std::uint32_t seed;                     ///< 衝突を回避するためのハッシュシード
  std::array<index_t, TableSize> table;   ///< インデックス値を格納するルックアップテーブル
};

/**
 * @brief 完全衝突ゼロのルックアップテーブルを構築するためのシード値を探索する
 * キー数が多い場合、コンパイル時の計算量制限を回避するためにこの関数の呼び出しはスキップされる必要がある。
 */
template <std::size_t TableSize, FrozenString... Keys>
[[nodiscard]] consteval auto find_lookup_seed() noexcept {
  using result_t = lookup_seed_result<TableSize, sizeof...(Keys)>;
  using index_t = typename result_t::index_t;
  // CTAD は要素数が 256 を超えると古い Clang の入れ子式上限に当たるため型を明示する
  constexpr std::array<std::string_view, sizeof...(Keys)> key_views{std::string_view{Keys.buffer.data(), Keys.length}...};
  constexpr auto mask = TableSize - 1;
  constexpr auto kSeedLimit = 1'000'000u;
  constexpr auto kWordCount = (TableSize + 63uz) / 64uz;
  for (auto seed = 0u; seed < kSeedLimit; ++seed) {
    std::array<std::uint64_t, kWordCount> used{};
    std::array<std::uint32_t, sizeof...(Keys)> slots{};
    auto collision = false;
    for (auto i = 0uz; i < sizeof...(Keys); ++i) {
      auto const slot = static_cast<std::size_t>(hash_impl(key_views[i], seed) & mask);
      auto const word_bit = 1ull << (slot & 63uz);
      auto& word = used[slot / 64uz];
      if ((word & word_bit) != 0) {
        collision = true;
        break;
      }
      word |= word_bit;
      slots[i] = static_cast<std::uint32_t>(slot);
    }
    if (!collision) {
      std::array<index_t, TableSize> table;
      table.fill(static_cast<index_t>(-1));
      for (auto i = 0uz; i < sizeof...(Keys); ++i) {
        table[slots[i]] = static_cast<index_t>(i);
      }
      return result_t{seed, table};
    }
  }
  FROZENCHARS_CONSTEVAL_FAIL("frozen_map: failed to find collision-free hash seed");
}

/**
 * @brief CHD（bucket displacement）方式の 2 段ハッシュテーブル
 *
 * 1 段目: hash(key, 0) でバケットを決定。
 * 2 段目: バケットごとのシード d を使い hash(key, d) でスロットを決定。
 * 構築時に大きいバケットから順に衝突しないシードを探索するため、任意のキー数で O(1) 探索が可能。
 */
template <std::size_t BucketCount, std::size_t TableSize, std::size_t KeyCount>
struct chd_result {
  using index_t = index_type_t<KeyCount>;
  std::array<std::uint32_t, BucketCount> bucket_seeds{};  ///< バケットごとの 2 段目シード
  std::array<index_t, TableSize> table{};                 ///< スロット → 要素インデックス（-1 = 空）
};

/**
 * @brief CHD テーブルをコンパイル時に構築する
 *
 * @tparam BucketCount バケット数（2 冪）
 * @tparam TableSize スロット数（2 冪、KeyCount 以上）
 * @param key_views キービューの配列
 * @return chd_result 構築されたテーブル
 */
template <std::size_t BucketCount, std::size_t TableSize, std::size_t KeyCount>
[[nodiscard]] consteval auto build_chd(std::array<std::string_view, KeyCount> const& key_views)
    -> chd_result<BucketCount, TableSize, KeyCount> {
  using result_t = chd_result<BucketCount, TableSize, KeyCount>;
  using index_t = typename result_t::index_t;
  constexpr auto bucket_mask = BucketCount - 1;
  constexpr auto slot_mask = TableSize - 1;

  auto result = result_t{};
  result.table.fill(static_cast<index_t>(-1));

  // 全キーの 1 パスハッシュを事前計算し、1 段目バケットを割り当てる
  std::array<chd_hash_pair, KeyCount> hashes{};
  std::array<std::size_t, KeyCount> bucket_of{};
  for (auto i = 0uz; i < KeyCount; ++i) {
    hashes[i] = hash_pair_impl(key_views[i]);
    bucket_of[i] = static_cast<std::size_t>(hashes[i].h1 & bucket_mask);
  }

  // カウンティングソートでバケットごとのキーを連続領域に並べる
  std::array<std::uint32_t, BucketCount + 1> starts{};
  for (auto const b : bucket_of) ++starts[b + 1];
  for (auto b = 0uz; b < BucketCount; ++b) starts[b + 1] += starts[b];
  std::array<std::uint32_t, KeyCount> keys_by_bucket{};
  {
    auto cursor = starts;
    for (auto i = 0uz; i < KeyCount; ++i) {
      keys_by_bucket[cursor[bucket_of[i]]++] = static_cast<std::uint32_t>(i);
    }
  }

  // 大きいバケットから処理する（空きスロットが多いうちに配置してシード探索を高速化）
  std::array<std::uint32_t, BucketCount> order{};
  for (auto b = 0uz; b < BucketCount; ++b) order[b] = static_cast<std::uint32_t>(b);
  std::ranges::sort(order, [&](auto const a, auto const b) {
    return (starts[a + 1] - starts[a]) > (starts[b + 1] - starts[b]);
  });

  std::array<std::size_t, KeyCount> cand{};  // 現在のバケットの暫定スロット
  for (auto const b : order) {
    auto const first = starts[b];
    auto const last = starts[b + 1];
    if (first == last) break;  // サイズ降順なので以降はすべて空バケット
    auto found = false;
    // バケット内のキーが衝突しないシード d を探索する。
    constexpr auto kSeedLimit = 1'000'000u;
    for (auto d = 1u; d < kSeedLimit; ++d) {
      auto ok = true;
      for (auto m = first; m < last; ++m) {
        auto const slot = static_cast<std::size_t>(chd_mix(hashes[keys_by_bucket[m]], d) & slot_mask);
        if (result.table[slot] != static_cast<index_t>(-1)) {
          ok = false;
          break;
        }
        auto dup = false;
        for (auto p = first; p < m; ++p) {
          if (cand[p - first] == slot) {
            dup = true;
            break;
          }
        }
        if (dup) {
          ok = false;
          break;
        }
        cand[m - first] = slot;
      }
      if (ok) {
        for (auto m = first; m < last; ++m) {
          result.table[cand[m - first]] = static_cast<index_t>(keys_by_bucket[m]);
        }
        result.bucket_seeds[b] = d;
        found = true;
        break;
      }
    }
    if (!found) {
      FROZENCHARS_CONSTEVAL_FAIL("frozen_map: failed to find CHD bucket seed");
    }
  }
  return result;
}

/**
 * @brief CHD テーブルからキー候補のインデックスを引く
 *
 * @return index_t 候補インデックス（-1 = 候補なし）。最終的なキー一致確認は呼び出し側で行う。
 */
template <std::size_t BucketCount, std::size_t TableSize, std::size_t KeyCount>
[[nodiscard]] constexpr auto chd_find(chd_result<BucketCount, TableSize, KeyCount> const& chd,
                                      std::string_view key) noexcept {
  using index_t = typename chd_result<BucketCount, TableSize, KeyCount>::index_t;
  auto const hp = hash_pair_impl(key);
  auto const bucket = static_cast<std::size_t>(hp.h1 & (BucketCount - 1));
  auto const seed = chd.bucket_seeds[bucket];
  // 空バケットはシード 0（構築時の実シードは 1 始まり）なので即座に未検出を返す
  if (seed == 0)
    return static_cast<index_t>(-1);
  auto const slot = static_cast<std::size_t>(chd_mix(hp, seed) & (TableSize - 1));
  return chd.table[slot];
}

/**
 * @brief キー集合に対する高速ルックアップ用の静的メタデータを保持する
 *
 * @tparam Keys キー列（FrozenString NTTP）
 */
template <FrozenString... Keys>
struct lookup_index {
  static constexpr auto size() noexcept -> std::size_t { return sizeof...(Keys); }
  using size_type = std::size_t;
  using index_t = detail::index_type_t<size()>;  // 要素数に応じた最小の符号付きインデックス型

  // 宣言順のキービュー
  static constexpr std::array<std::string_view, size()> key_views_{
    std::string_view{Keys.buffer.data(), Keys.length}...
  };

  static constexpr auto k_max_key_len_ = std::max({Keys.length...});  // キーの最大長

  // 全キー長が一意（長さだけで特定可能）か
  static constexpr auto all_lengths_unique_ = [] {
    std::array<std::size_t, size()> lens{Keys.length...};
    std::ranges::sort(lens);
    return std::ranges::adjacent_find(lens) == lens.end();
  }();

  // 長さテーブルを配列で持つ上限。長大キーでは疎な配列を作らず通常のハッシュ・二分探索へフォールバックする
  static constexpr auto k_length_table_limit = 64uz;
  static constexpr auto use_length_mask_ = !all_lengths_unique_ && k_max_key_len_ < k_length_table_limit;
  static constexpr auto use_length_to_index_ = all_lengths_unique_ && k_max_key_len_ < k_length_table_limit;

  static constexpr auto k_lookup_threshold = 64uz;                                                       // ルックアップテーブルを使う要素数の上限（これ超えは二分探索へ）
  static constexpr auto k_chd_threshold = 256uz;                                                         // 二分探索を使う要素数の上限（これ超えは CHD 方式）
  static constexpr auto use_lookup_table_ = (size() <= k_lookup_threshold);                              // ルックアップテーブル方式か
  static constexpr auto use_binary_search_ = (size() > k_lookup_threshold && size() <= k_chd_threshold); // 中規模: ソート済みキーへの二分探索
  static constexpr auto use_chd_ = (size() > k_chd_threshold);                                           // 大規模: CHD 2 段ハッシュ
  static constexpr auto need_lookup_table_ = !use_length_to_index_ && use_lookup_table_;                 // 実際にルックアップテーブルを構築するか
  static constexpr auto need_chd_ = !use_length_to_index_ && use_chd_;                                   // 実際に CHD テーブルを構築するか
  static constexpr auto table_size_ = need_lookup_table_ ? detail::next_pow2(size() * 16) : 1uz;         // 負荷率 1/16 を見込んだ 2 冪サイズ
  static constexpr auto mask_ = table_size_ - 1;                                                         // ビットマスク（table_size_ は 2 冪）

  // 存在するキー長の集合（長さによる迅速な除外用、64 未満なら 1 ワードのビットマスク）
  static constexpr auto valid_lengths_mask_ = []() noexcept -> std::uint64_t {
    if constexpr (use_length_mask_) {
      std::uint64_t mask = 0;
      for (auto const key : key_views_)
        mask |= std::uint64_t{1} << key.length();
      return mask;
    } else {
      return 0;
    }
  }();

  // キー長 → 要素インデックスのマップ（長さ一意かつ短いキー長の場合にのみ有効なスロットを保持）
  static constexpr auto length_to_index_ = []() noexcept {
    if constexpr (use_length_to_index_) {
      std::array<index_t, k_max_key_len_ + 1> table{};
      table.fill(static_cast<index_t>(-1));
      auto idx = 0uz;
      for (auto const key : key_views_)
        table[key.length()] = static_cast<index_t>(idx++);
      return table;
    } else {
      return std::array<index_t, 1>{};
    }
  }();

  // 辞書順にソートしたキービュー（二分探索用）
  static constexpr std::array<std::string_view, size()> sorted_key_views_ = [] {
    auto res = key_views_;
    std::ranges::sort(res);
    return res;
  }();

  static constexpr auto sorted_indices_ = [] {
    if constexpr (!use_length_to_index_ && use_binary_search_) {
      // インデックス付きソート: O(N log N) で sorted_key_views_ と対応する元インデックスを求める
      std::array<index_t, size()> res{};
      std::array<std::size_t, size()> order{};
      for (auto i = 0uz; i < size(); ++i) {
        order[i] = i;
      }
      std::ranges::sort(order, [](auto a, auto b) { return key_views_[a] < key_views_[b]; });
      for (auto i = 0uz; i < size(); ++i) {
        res[i] = static_cast<index_t>(order[i]);
      }
      return res;
    } else {
      return std::array<index_t, 1>{};
    }
  }();

  // 未使用のテーブルがダミーサイズに抑えられていることを保証する
  static_assert(use_length_to_index_ ? length_to_index_.size() == k_max_key_len_ + 1 : length_to_index_.size() == 1);
  static_assert((!use_length_to_index_ && use_binary_search_) ? sorted_indices_.size() == size() : sorted_indices_.size() == 1);

  // キー長が存在し得るかを判定する（フォールバック時はフィルタなし）
  [[nodiscard]] static constexpr auto length_is_valid(std::size_t len) noexcept -> bool {
    if (len > k_max_key_len_)
      return false;
    if constexpr (use_length_mask_) {
      return (valid_lengths_mask_ & (std::uint64_t{1} << len)) != 0;
    } else {
      return true;
    }
  }

  // ルックアップテーブル方式なら衝突ゼロのシードを探索、それ以外は空メタデータ
  static consteval auto make_lookup_metadata() noexcept {
    if constexpr (need_lookup_table_) {
      return detail::find_lookup_seed<table_size_, Keys...>();
    } else {
      return detail::lookup_seed_result<table_size_, size()>{0, {static_cast<index_t>(-1)}};
    }
  }
  static constexpr auto metadata_ = make_lookup_metadata();  // ルックアップテーブル方式のメタデータ（シード + テーブル）
  static constexpr auto k_seed = metadata_.seed;        // ハッシュシード
  static constexpr auto lookup_table_ = metadata_.table;  // スロット → 要素インデックス

  // 大規模（k_chd_threshold 超）: CHD 2 段ハッシュで O(1) を維持する
  static constexpr auto chd_bucket_count_ = need_chd_ ? detail::next_pow2(size()) : 1uz;
  static constexpr auto chd_table_size_ = need_chd_ ? detail::next_pow2(size() * 2) : 1uz; // 負荷率 1/2
  static consteval auto make_chd_metadata() {
    if constexpr (need_chd_) {
      return detail::build_chd<chd_bucket_count_, chd_table_size_>(key_views_);
    } else {
      return detail::chd_result<1, 1, size()>{}; // 未使用のダミー
    }
  }
  static constexpr auto chd_ = make_chd_metadata(); // CHD 方式のメタデータ（バケットシード + テーブル）

  /**
   * @brief 指定インデックスのキーと入力キーが等しいかを判定する
   *
   * @param key 比較する入力キー
   * @param index 比較対象の要素インデックス
   * @return bool 等しければ true
   */
  [[nodiscard]] static constexpr auto key_equals(std::string_view key, size_type index) noexcept -> bool {
    return key_views_[index] == key;
  }

  /**
   * @brief キーから要素インデックスを探索する
   *
   * @param key 探索するキー
   * @return size_type 見つかったインデックス、未検出は size()（番兵）
   */
  static constexpr auto find_index_raw(std::string_view key) noexcept -> size_type {
    auto const len = key.size();
    // 全キー長が一意かつ短ければ長さだけでインデックスを一意特定（ハッシュ不要）
    if constexpr (use_length_to_index_) {
      if (!length_is_valid(len))
        return size();
      auto const index = length_to_index_[len];
      if (index == static_cast<decltype(index)>(-1)) return size();
      if (key_equals(key, static_cast<size_type>(index))) [[likely]]
        return static_cast<size_type>(index);
      return size();
    } else if constexpr (use_lookup_table_) {
      // 中規模（小）: シード付きハッシュでスロットを引き、衝突時は key_equals で確定
      if (!length_is_valid(len))
        return size();
      auto const h = detail::hash_impl(key, k_seed);
      auto const slot = static_cast<std::size_t>(h & mask_);
      auto const index = lookup_table_[slot];
      if (index == static_cast<decltype(index)>(-1)) return size();
      if (key_equals(key, static_cast<size_type>(index))) [[likely]]
        return static_cast<size_type>(index);
      return size();
    } else if constexpr (use_binary_search_) {
      // 中規模（中）: ソート済みキービューへ二分探索
      if (!length_is_valid(len))
        return size();
      auto const it = std::ranges::lower_bound(sorted_key_views_, key);
      if (it == sorted_key_views_.end() || *it != key) return size();
      auto const sorted_pos = static_cast<size_type>(it - sorted_key_views_.begin());
      return static_cast<size_type>(sorted_indices_[sorted_pos]);
    } else if constexpr (use_chd_) {
      // 大規模: CHD 2 段ハッシュでスロットを引き、key_equals で確定
      if (!length_is_valid(len))
        return size();
      auto const index = detail::chd_find(chd_, key);
      if (index == static_cast<decltype(index)>(-1)) return size();
      if (key_equals(key, static_cast<size_type>(index))) [[likely]]
        return static_cast<size_type>(index);
      return size();
    } else {
      return size();
    }
  }
};

// std::array を判定する型特性
template <typename T> struct is_std_array : std::false_type {};
template <typename T, std::size_t N> struct is_std_array<std::array<T, N>> : std::true_type {};
template <typename T> inline constexpr bool is_std_array_v = is_std_array<std::remove_cvref_t<T>>::value;
template <typename T> inline constexpr bool always_false_v = false;  // static_assert の文脈で常に false を与える（展開抑止）

/**
 * @brief to() の変換先が連想コンテナ（key_type / mapped_type / emplace を持つ型）かを判定する
 */
template <typename Result, typename ValueArg>
concept is_frozen_map_associative_result = std::default_initializable<std::remove_cvref_t<Result>> && requires(std::remove_cvref_t<Result>& result, std::string_view key, ValueArg value) {
  typename std::remove_cvref_t<Result>::key_type;
  typename std::remove_cvref_t<Result>::mapped_type;
  requires std::constructible_from<typename std::remove_cvref_t<Result>::key_type, std::string_view>;
  requires std::constructible_from<typename std::remove_cvref_t<Result>::mapped_type, ValueArg>;
  result.emplace(typename std::remove_cvref_t<Result>::key_type{key}, typename std::remove_cvref_t<Result>::mapped_type{std::forward<ValueArg>(value)});
};

/**
 * @brief is_frozen_map_associative_result のエイリアスコンセプト（公開名）
 */
template <typename Result, typename ValueArg>
concept frozen_map_associative_result = is_frozen_map_associative_result<Result, ValueArg>;

/**
 * @brief to() の変換先が固定長配列（std::array<pair-like, 要素数>）かを判定する
 */
template <typename Result, std::size_t ExpectedSize, typename ValueArg>
concept is_frozen_map_array_result = is_std_array_v<Result> && std::tuple_size_v<std::remove_cvref_t<Result>> == ExpectedSize &&
    PairLikeEntry<typename std::remove_cvref_t<Result>::value_type> &&
    std::constructible_from<typename std::remove_cvref_t<Result>::value_type, std::string_view, ValueArg>;

/**
 * @brief is_frozen_map_array_result のエイリアスコンセプト（公開名）
 */
template <typename Result, std::size_t ExpectedSize, typename ValueArg>
concept frozen_map_array_result = is_frozen_map_array_result<Result, ExpectedSize, ValueArg>;

/**
 * @brief to() が受け付ける変換先結果型（連想コンテナまたは固定長配列）の総合コンセプト
 */
template <typename Result, std::size_t ExpectedSize, typename ValueArg>
concept frozen_map_result = frozen_map_associative_result<Result, ValueArg> || frozen_map_array_result<Result, ExpectedSize, ValueArg>;

} // namespace detail

/**
 * @brief コンパイル時に構築される、キー固定の連想コンテナ（frozen map）
 *
 * @tparam T 値の型
 * @tparam Keys キー列（FrozenString NTTP）
 */
template <typename T, FrozenString... Keys>
class frozen_map {
public:
  using key_type = std::string_view;
  using mapped_type = T;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using value_type = std::pair<std::string_view const, T>;
  using reference = std::pair<std::string_view const, T&>;
  using const_reference = std::pair<std::string_view const, T const&>;

  /**
   * @brief イテレータ用の要素取り出し（宣言順のキー + 所有側の値配列）
   *
   * @tparam Owner 所有側の frozen_map 型（const 修飾込み）
   * @tparam Ref 参照の値型（pair-like）
   */
  template <typename Owner, typename Ref>
  struct entry_access {
    Owner* owner{};
    constexpr entry_access() noexcept = default;
    constexpr entry_access(Owner* o) noexcept : owner{o} {}
    template <typename OtherOwner, typename OtherRef>
      requires std::convertible_to<OtherOwner*, Owner*>
    constexpr entry_access(entry_access<OtherOwner, OtherRef> const& other) noexcept : owner{other.owner} {}
    constexpr auto operator()(size_type i) const noexcept -> Ref { return Ref{lookup_::key_views_[i], owner->values_[i]}; }
  };

  using iterator = detail::indexed_iterator<value_type, entry_access<frozen_map, reference>>;
  using const_iterator = detail::indexed_iterator<value_type, entry_access<frozen_map const, const_reference>>;

  static_assert(sizeof...(Keys) > 0, "frozen_map requires at least one key");
  static_assert(!detail::has_duplicate_keys<Keys...>(), "frozen_map keys must be unique");
  /** @brief キーの総数を返す */
  static constexpr auto size() noexcept -> size_type { return sizeof...(Keys); }
  /** @brief 格納可能な最大要素数（size() と同じ） */
  static constexpr auto max_size() noexcept -> size_type { return size(); }
  /** @brief 常に false（frozen_map は少なくとも1つのキーを要求する） */
  [[nodiscard]] static constexpr auto empty() noexcept -> bool { return false; }
  /**
   * @brief 同じキー集合を持つ 2 つの frozen_map の全値が等しいかを判定する
   * @details キー集合（Keys...）が一致する場合にのみ ADL で見つかる hidden friend として定義される。
   *          値型 T に operator== が定義されている必要がある。
   */
  [[nodiscard]] friend constexpr auto operator==(frozen_map const& lhs, frozen_map const& rhs) noexcept(noexcept(static_cast<bool>(std::declval<T const&>() == std::declval<T const&>()))) -> bool
    requires requires(T const& a, T const& b) { static_cast<bool>(a == b); }
  {
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
      return ((lhs.values_[I] == rhs.values_[I]) && ... && true);
    }(std::make_index_sequence<size()>{});
  }
  /**
   * @brief 辞書順にソートされたキー配列を取得する
   */
  [[nodiscard]] static constexpr auto keys() noexcept -> std::span<const std::string_view, size()> {
    return lookup_::sorted_key_views_;
  }
  /**
   * @brief 宣言順のキー配列を取得する
   */
  [[nodiscard]] static constexpr auto keys_in_declaration_order() noexcept
    -> std::span<std::string_view const, size()> {
    return lookup_::key_views_;
  }
  /**
   * @brief キーに対応する要素を探索する
   *
   * @param key 探索するキー
   * @return iterator 見つかった要素、未検出は end()
   */
  [[nodiscard]] constexpr auto find(std::string_view key) noexcept -> iterator {
    auto const i = lookup_::find_index_raw(key);
    return i != size() ? iterator{{this}, i} : end();
  }
  /**
   * @brief キーに対応する要素を探索する（const 版）
   *
   * @param key 探索するキー
   * @return const_iterator 見つかった要素、未検出は end()
   */
  [[nodiscard]] constexpr auto find(std::string_view key) const noexcept -> const_iterator {
    auto const i = lookup_::find_index_raw(key);
    return i != size() ? const_iterator{{this}, i} : end();
  }
  /**
   * @brief キーが存在するかを個数で返す（0 または 1）
   *
   * @param key 調べるキー
   * @return size_type 存在すれば 1、さもなければ 0
   */
  [[nodiscard]] constexpr auto count(std::string_view key) const noexcept -> size_type {
    return lookup_::find_index_raw(key) != size() ? 1uz : 0uz;
  }
  /// @brief 先頭イテレータを返す
  constexpr auto begin() noexcept -> iterator { return iterator{{this}, 0}; }
  /// @brief 末尾イテレータを返す
  constexpr auto end() noexcept -> iterator { return iterator{{this}, size()}; }
  /// @brief 先頭イテレータを返す（const 版）
  constexpr auto begin() const noexcept -> const_iterator { return const_iterator{{this}, 0}; }
  /// @brief 末尾イテレータを返す（const 版）
  constexpr auto end() const noexcept -> const_iterator { return const_iterator{{this}, size()}; }
  /// @brief 先頭イテレータを返す（const_iterator）
  constexpr auto cbegin() const noexcept -> const_iterator { return begin(); }
  /// @brief 末尾イテレータを返す（const_iterator）
  constexpr auto cend() const noexcept -> const_iterator { return end(); }
  /**
   * @brief デフォルトコンストラクタ（値型がデフォルト構築可能な場合のみ）
   */
  constexpr frozen_map() noexcept(std::is_nothrow_default_constructible_v<T>)
    requires std::default_initializable<T>
  = default;
  /**
   * @brief 値配列から構築する（キー順に対応）
   * @param values キー順に対応する値の配列
   */
  constexpr explicit frozen_map(std::array<T, size()> values) noexcept(std::is_nothrow_move_constructible_v<T>) : values_{std::move(values)} {}
  /**
   * @brief 初期化リストから構築する（要素数はキー数と一致が必要）
   * @param values キー順に対応する値の初期化リスト
   */
  constexpr explicit frozen_map(std::initializer_list<T> values) requires std::constructible_from<T, T const&> : values_{copy_initializer_list(values)} {}
  /**
   * @brief キー・値エントリ配列から構築する（キー一致で配置、欠落キーは例外）
   * @param entries キー・値ペアの配列
   */
  constexpr explicit frozen_map(std::array<frozen_map_entry<T>, size()> entries) : values_{reorder_entries(std::move(entries))} {}
  /**
   * @brief キーが存在するかを判定する
   *
   * @param key 調べるキー
   * @return bool 存在すれば true
   */
  [[nodiscard]] constexpr auto contains(std::string_view key) const noexcept -> bool {
    return lookup_::find_index_raw(key) != size();
  }
  /**
   * @brief 複数のキーが全て存在するかを一括判定する (consteval)
   * @details 空パックに対しては true (vacuous truth) を返す。
   */
  template <FrozenString... QueryKeys>
  [[nodiscard]] static consteval auto contains_all() noexcept -> bool {
    return ((contains_impl<QueryKeys>()) && ... && true);
  }
  /**
   * @brief キーに対応する値への参照を取得する（未検出は expected で報告）
   *
   * @param key 探索するキー
   * @return std::expected<std::reference_wrapper<T>, std::errc> 値への参照。未検出は std::errc::invalid_argument
   */
  [[nodiscard]] constexpr auto at(std::string_view key) noexcept
    -> std::expected<std::reference_wrapper<T>, std::errc> {
    auto const i = lookup_::find_index_raw(key);
    if (i != size()) [[likely]] return std::ref(values_[i]);
    return std::unexpected(std::errc::invalid_argument);
  }
  /**
   * @brief キーに対応する値への参照を取得する（const 版、未検出は expected で報告）
   *
   * @param key 探索するキー
   * @return std::expected<std::reference_wrapper<T const>, std::errc> 値への参照。未検出は std::errc::invalid_argument
   */
  [[nodiscard]] constexpr auto at(std::string_view key) const noexcept
    -> std::expected<std::reference_wrapper<T const>, std::errc> {
    auto const i = lookup_::find_index_raw(key);
    if (i != size()) [[likely]] return std::cref(values_[i]);
    return std::unexpected(std::errc::invalid_argument);
  }
  /**
   * @brief キーに対応する値を optional で取得する（未検出は nullopt）
   *
   * @param key 探索するキー
   * @return std::optional<std::reference_wrapper<T>> 値への参照、または空
   */
  [[nodiscard]] constexpr auto get(std::string_view key) noexcept -> std::optional<std::reference_wrapper<T>> { if (auto const index = find_index_opt(key); index) [[likely]] return values_[*index]; return std::nullopt; }
  /**
   * @brief キーに対応する値を optional で取得する（const 版）
   *
   * @param key 探索するキー
   * @return std::optional<std::reference_wrapper<T const>> 値への参照、または空
   */
  [[nodiscard]] constexpr auto get(std::string_view key) const noexcept -> std::optional<std::reference_wrapper<T const>> { if (auto const index = find_index_opt(key); index) [[likely]] return values_[*index]; return std::nullopt; }
  /**
   * @brief キーがあればその値、なければデフォルト値を返す
   *
   * @param key 探索するキー
   * @param default_value 未検出時に返す値
   * @return T 取得した値またはデフォルト値
   */
  [[nodiscard]] constexpr auto get_value_or(std::string_view key, T const& default_value) const noexcept(std::is_nothrow_copy_constructible_v<T>) -> T {
    if (auto const slot = find_index_opt(key); slot) [[likely]] return values_[*slot];
    return default_value;
  }
  /**
   * @brief キーに対応する値への参照を取得する（チェックなし）
   * @param key 探索するキー
   * @pre contains(key)
   * @return T& / T const& 値への参照
   * @note 未検出キーは定数評価ではコンパイルエラー、実行時ではメッセージを出して std::abort() する（NDEBUG でも有効）
   */
  constexpr auto operator[](std::string_view key) noexcept -> T& {
    auto const index = lookup_::find_index_raw(key);
    FROZENCHARS_PRECONDITION(index < values_.size(), "frozenchars: frozen_map::operator[]: key not found");
    return values_[index];
  }
  constexpr auto operator[](std::string_view key) const noexcept -> T const& {
    auto const index = lookup_::find_index_raw(key);
    FROZENCHARS_PRECONDITION(index < values_.size(), "frozenchars: frozen_map::operator[]: key not found");
    return values_[index];
  }
  /**
   * @brief lvalue のマップを指定した結果型へ変換する
   * @tparam Result 変換先（std::map / std::unordered_map / std::array<pair-like, size()>）
   * @return Result 変換結果
   */
  template <typename Result> requires detail::frozen_map_result<Result, size(), detail::forward_like_t<frozen_map const&, mapped_type>>
  [[nodiscard]] constexpr auto to() const& -> Result { return to_result<Result>(*this); }
  /**
   * @brief rvalue のマップを指定した結果型へ変換する（値はムーブされる）
   * @tparam Result 変換先（std::map / std::unordered_map / std::array<pair-like, size()>）
   * @return Result 変換結果
   */
  template <typename Result> requires detail::frozen_map_result<Result, size(), detail::forward_like_t<frozen_map&&, mapped_type>>
  [[nodiscard]] constexpr auto to() && -> Result { return to_result<Result>(std::move(*this)); }
  /**
   * @brief 初期化リストから構築する（要素数はキー数と一致が必要）
   * @param values キー順に対応する値の初期化リスト
   * @return std::expected<frozen_map, std::errc> 構築結果。要素数不一致は std::errc::invalid_argument
   */
  static constexpr auto try_make(std::initializer_list<T> values) noexcept(
    std::is_nothrow_copy_constructible_v<T>&& std::is_nothrow_move_constructible_v<T>)
    -> std::expected<frozen_map, std::errc> requires std::constructible_from<T, T const&> {
    if (values.size() != size()) return std::unexpected(std::errc::invalid_argument);
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
      return frozen_map{std::array<T, size()>{*(values.begin() + I)...}};
    }(std::make_index_sequence<size()>{});
  }
  /**
   * @brief キー・値エントリ配列から構築する（キー一致で配置）
   * @param entries キー・値ペアの配列
   * @return std::expected<frozen_map, std::errc> 構築結果。未知キー・重複・欠落は std::errc::invalid_argument
   */
  static constexpr auto try_make(std::array<frozen_map_entry<T>, size()> entries) noexcept(
    std::is_nothrow_move_constructible_v<T>)
    -> std::expected<frozen_map, std::errc> {
    auto values = std::array<std::optional<T>, size()>{};
    for (auto& entry : entries) {
      auto const index = lookup_::find_index_raw(entry.key);
      if (index == size()) {
        return std::unexpected(std::errc::invalid_argument);
      }
      if (values[index].has_value()) {
        return std::unexpected(std::errc::invalid_argument);
      }
      values[index].emplace(std::move(entry.value));
    }
    for (auto const& slot : values) {
      if (!slot.has_value()) {
        return std::unexpected(std::errc::invalid_argument);
      }
    }
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
      return frozen_map{std::array<T, size()>{std::move(*values[I])...}};
    }(std::make_index_sequence<size()>{});
  }
private:
  using lookup_ = detail::lookup_index<Keys...>;

  /**
   * @brief 単一 NTTP キーがマップ内に存在するか (contains_all 内部用)
   */
  template <FrozenString Key>
  [[nodiscard]] static consteval auto contains_impl() noexcept -> bool {
    return ((Key.sv() == std::string_view{Keys.buffer.data(), Keys.length}) || ... || false);
  }

  /**
   * @brief キーから要素インデックスを optional で取得する
   *
   * @param key 探索するキー
   * @return std::optional<size_type> インデックス、または空
   */
  [[nodiscard]] static constexpr auto find_index_opt(std::string_view key) noexcept
      -> std::optional<size_type> {
    auto const i = lookup_::find_index_raw(key);
    return i != size() ? std::optional<size_type>{i} : std::nullopt;
  }
  // 初期化リストから値配列を構築（要素数検証付き）
  static constexpr auto copy_initializer_list(std::initializer_list<T> values) -> std::array<T, size()> requires std::constructible_from<T, T const&> {
    if (values.size() != size()) FROZENCHARS_CONSTEVAL_FAIL("frozen_map size mismatch: expected one value per key");
    return [&]<std::size_t... I>(std::index_sequence<I...>) { return std::array<T, size()>{ *(values.begin() + I)... }; }(std::make_index_sequence<size()>{});
  }
  // エントリ配列をキー順の値配列へ並べ替え（欠落キーは例外）
  static constexpr auto reorder_entries(std::array<frozen_map_entry<T>, size()> entries) -> std::array<T, size()> {
    auto values = std::array<std::optional<T>, size()>{};
    for (auto& entry : entries) {
      auto const index = lookup_::find_index_raw(entry.key);
      if (index == size()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozen_map unknown key");
      }
      if (values[index].has_value()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozen_map duplicate key");
      }
      values[index].emplace(std::move(entry.value));
    }
    for (auto const& slot : values) {
      if (!slot.has_value()) {
        FROZENCHARS_CONSTEVAL_FAIL("frozen_map missing key");
      }
    }
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
      return std::array<T, size()>{ std::move(*values[I])... };
    }(std::make_index_sequence<size()>{});
  }
  // 値を Self の価値カテゴリ・const 性に合わせて転送する
  template <typename Self> static constexpr decltype(auto) forward_mapped(Self&& self, size_type index) noexcept { return detail::forward_like_dispatch<Self>(self.values_[index]); }
  // to() の配列（std::array<pair-like>）への変換
  template <typename Result, typename Self, std::size_t... Index> static constexpr auto to_array_result(Self&& self, std::index_sequence<Index...>) -> Result { return Result{ typename Result::value_type{ lookup_::key_views_[Index], forward_mapped<Self>(std::forward<Self>(self), Index) }... }; }
  // to() の連想コンテナ（std::map / std::unordered_map）への変換
  template <typename Result, typename Self> static constexpr auto to_associative_result(Self&& self) -> Result {
    Result result{};
    if constexpr (requires(Result& r) { r.reserve(size()); }) {
      result.reserve(size());
    }
    for (auto index = 0uz; index < size(); ++index) {
      result.emplace(typename Result::key_type{lookup_::key_views_[index]},
                     typename Result::mapped_type{forward_mapped<Self>(std::forward<Self>(self), index)});
    }
    return result;
  }
  /**
   * @brief to() の変換先に応じて配列または連想コンテナへ変換する
   *
   * @tparam Result 変換先の型
   * @tparam Self 自身の価値カテゴリ
   * @param self 変換元のマップ
   * @return Result 変換結果
   */
  template <typename Result, typename Self> static constexpr auto to_result(Self&& self) -> Result {
    using value_arg = detail::forward_like_t<Self, mapped_type>;
    if constexpr (detail::frozen_map_array_result<Result, size(), value_arg>) return to_array_result<Result>(std::forward<Self>(self), std::make_index_sequence<size()>{});
    else if constexpr (detail::frozen_map_associative_result<Result, value_arg>) return to_associative_result<Result>(std::forward<Self>(self));
    else
      static_assert(detail::always_false_v<Result>, "frozen_map::to<Result>() supports associative containers (key_type, mapped_type, emplace) and std::array<pair-like, size()> results only");
  }
  std::array<T, size()> values_{};  // キー順に対応する値の格納（インデックスは lookup_index と一致）
};

/**
 * @brief pair-like 要素群から frozen_map を構築する
 *
 * @tparam T 値の型
 * @tparam Keys キー列（FrozenString NTTP）
 * @tparam Entries 要素の型パラメータパック
 * @param entries キー・値ペアの要素群
 * @return frozen_map<T, Keys...> 構築されたマップ
 */
template <typename T, FrozenString... Keys, typename... Entries>
  requires((detail::PairLikeEntry<Entries> && ...) && (std::convertible_to<decltype(detail::pair_like_get<0>(std::declval<Entries&>())), std::string_view> && ...) &&
           (std::convertible_to<decltype(detail::pair_like_get<1>(std::declval<Entries &&>())), T> && ...))
constexpr auto make_frozen_map(Entries&&... entries) -> frozen_map<T, Keys...> {
  static_assert(sizeof...(Keys) == sizeof...(Entries), "make_frozen_map requires exactly one entry per key");
  return frozen_map<T, Keys...>{
      std::array<frozen_map_entry<T>, sizeof...(Keys)>{frozen_map_entry<T>{detail::pair_like_get<0>(entries), static_cast<T>(detail::pair_like_get<1>(std::forward<Entries>(entries)))}...}};
}

/**
 * @brief 値配列から frozen_map を構築する
 *
 * @tparam T 値の型
 * @tparam Keys キー列（FrozenString NTTP）
 * @param values キー順に対応する値の配列
 * @return frozen_map<T, Keys...> 構築されたマップ
 */
template <typename T, FrozenString... Keys>
constexpr auto make_frozen_map(std::array<T, sizeof...(Keys)> values) -> frozen_map<T, Keys...> {
  return frozen_map<T, Keys...>{std::move(values)};
}

/**
 * @brief キー・値リテラルを保持する補助構造体（make_frozen_map_kv 用）
 *
 * @tparam N キー文字列長（終端含む）
 * @tparam V 値の型
 */
template <std::size_t N, typename V>
struct kv {
  FrozenString<N> key; V value;  // キーと値
  constexpr kv(char const (&k)[N], V v) : key{k}, value{std::move(v)} {}
};
template <std::size_t N, typename V> kv(char const (&)[N], V) -> kv<N, V>;  // 型推論ガイド

/**
 * @brief kv の指定位置の要素を取得する（構造化束縛・ADL 用）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam N キー文字列長（終端含む）
 * @tparam V 値の型
 * @param entry 左辺値の kv
 * @return decltype(auto) 該当要素への参照
 */
template <std::size_t I, std::size_t N, typename V>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(kv<N, V>& entry) noexcept {
  if constexpr (I == 0)
    return (entry.key);
  else
    return (entry.value);
}

/**
 * @brief kv の指定位置の要素を取得する（const 左辺値版）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam N キー文字列長（終端含む）
 * @tparam V 値の型
 * @param entry const 左辺値の kv
 * @return decltype(auto) 該当要素への const 参照
 */
template <std::size_t I, std::size_t N, typename V>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(kv<N, V> const& entry) noexcept {
  if constexpr (I == 0)
    return (entry.key);
  else
    return (entry.value);
}

/**
 * @brief kv の指定位置の要素を取得する（右辺値版）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam N キー文字列長（終端含む）
 * @tparam V 値の型
 * @param entry 右辺値の kv
 * @return decltype(auto) 該当要素への参照（値型はムーブ、参照型は参照を維持）
 */
template <std::size_t I, std::size_t N, typename V>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(kv<N, V>&& entry) noexcept {
  if constexpr (I == 0)
    return std::move(entry.key);
  else
    return std::forward<V>(entry.value);
}

/**
 * @brief kv の指定位置の要素を取得する（const 右辺値版）
 * @tparam I 取得位置（0=キー, 1=値）
 * @tparam N キー文字列長（終端含む）
 * @tparam V 値の型
 * @param entry const 右辺値の kv
 * @return decltype(auto) 該当要素への const 参照（参照型は参照を維持）
 */
template <std::size_t I, std::size_t N, typename V>
  requires(I < 2)
[[nodiscard]] constexpr decltype(auto) get(kv<N, V> const&& entry) noexcept {
  if constexpr (I == 0)
    return std::move(entry.key);
  else
    return static_cast<V const&&>(entry.value);
}

/**
 * @brief kv リテラル群から frozen_map を構築する（コンパイル時、キーは型から抽出）
 *
 * @tparam T 値の型
 * @tparam KVs kv リテラルのパラメータパック
 * @return frozen_map<T, ...> 構築されたマップ
 */
template <typename T, kv... KVs>
constexpr auto make_frozen_map_kv() -> frozen_map<T, KVs.key...> {
  return frozen_map<T, KVs.key...>{ std::array<T, sizeof...(KVs)>{ KVs.value... } };
}

} // namespace frozenchars

namespace std {

/// @brief kv を 2 要素の tuple-like として扱うための特殊化
template <std::size_t N, typename V>
struct tuple_size<frozenchars::kv<N, V>> : std::integral_constant<std::size_t, 2> {};

/// @brief kv の指定位置の型（0=キー, 1=値）
template <std::size_t I, std::size_t N, typename V>
  requires(I < 2)
struct tuple_element<I, frozenchars::kv<N, V>> {
  using type = std::conditional_t<I == 0, frozenchars::FrozenString<N>, V>;
};

} // namespace std
