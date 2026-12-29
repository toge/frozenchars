#pragma once

#include "frozenchars/chrono.hpp"
#include "frozenchars/frozen_format.hpp"
#include "frozenchars/string.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <string_view>

namespace frozenchars {

/**
 * @brief コンパイル時ロギングのログレベル。
 *
 * @details 数値が大きいほど重要度が高い。constexpr_log の MinLevel 未満の
 * レベルを持つメッセージは蓄積されない。
 */
enum class log_level : int {
  trace = 0,
  debug,
  info,
  warn,
  error,
  fatal,
};

namespace detail {

/**
 * @brief __DATE__ / __TIME__ 形式の文字列からローカル日時文字列 "YYYY-MM-DDTHH:MM:SS" を生成する。
 *
 * @details __DATE__ / __TIME__ マクロを含まないため、複数 TU で安全に共有できる。
 *
 * @param date __DATE__ 形式の日付文字列 "Mmm DD YYYY"（長さ 11 以上。書式検証は行わない）
 * @param time __TIME__ 形式の時刻文字列 "HH:MM:SS"（長さ 8 以上。書式検証は行わない）
 * @pre date は `__DATE__` と同じ書式（月名 3 文字・空白・日 2 文字（1 桁日は先頭空白）・空白・年 4 桁）、time は `__TIME__` と同じ書式（2 桁ずつの時:分:秒）であること。
 *      値の書式は検証されない。date の長さ不足や年が 0..9999 の範囲外になる不正入力では、
 *      後段の `FROZENCHARS_PRECONDITION` により定数評価時はコンパイルエラー、実行時は `std::abort()` になる。
 *      time の長さ不足は 0 秒として扱われる。
 * @return FrozenString<21> ローカル日時文字列（length は 19、末尾に '\0' を含む）
 */
[[nodiscard]] constexpr auto parse_build_timestamp(std::string_view date, std::string_view time) noexcept -> FrozenString<21> {
  using namespace std::chrono;
  auto const date_ymd = parse_ymd_macro(date.data(), date.size());
  auto const time_hms = parse_hms(time.data(), time.size());
  return format_iso_datetime_impl<false>(sys_days{date_ymd} + time_hms);
}

} // namespace detail

/**
 * @brief ビルド時刻をローカル日時文字列 "YYYY-MM-DDTHH:MM:SS" に変換する。
 *
 * @details __DATE__ / __TIME__ は翻訳環境のローカル時刻であり UTC ではないため、末尾に 'Z' を付けない。
 * 下層の parse_ymd_macro / parse_hms / format_iso_datetime は全て constexpr のため、
 * consteval 制約なしの完全 constexpr として実装できる（ランタイムでも同じビルド時刻が取得できる）。
 *
 * @note __DATE__ / __TIME__ マクロを関数本体に含むため、内部リンク（static）にしている。
 * 複数 TU で共有する inline 関数やテンプレート本体からは呼ばず、呼び出し側で
 * constexpr_log の Timestamp NTTP に戻り値を明示的に渡すこと。
 *
 * @return FrozenString<21> ビルド時刻のローカル日時文字列（length は 19、末尾に '\0' を含む）
 */
[[nodiscard]] static constexpr auto build_timestamp() noexcept -> FrozenString<21> {
  return detail::parse_build_timestamp(__DATE__, __TIME__);
}

/**
 * @brief コンパイル時ログ蓄積バッファ。
 *
 * @details consteval 関数内で log() / log_format() によりメッセージを蓄積し、
 * ネームスペーススコープの constexpr 変数として静的記憶域に置くことで、
 * 実行時に std::string_view（sv()）または行ごとの std::array<std::string_view>
 * （messages()）として取得できる。
 *
 * MinLevel 未満のレベルのメッセージは if constexpr で破棄されるため、
 * 蓄積も書式化も行われず constexpr ステップを消費しない。バッファ / メッセージ数は
 * 上限で飽和し、constexpr UB を起こさない。
 *
 * @tparam Capacity ログ本文バッファのサイズ（文字数）
 * @tparam MaxMessages 保持できるメッセージ数
 * @tparam WithTimestamp 各行の先頭にタイムスタンププレフィクス "[Timestamp] " を付けるか
 * @tparam MinLevel このレベル未満のメッセージを破棄する閾値
 * @tparam Timestamp WithTimestamp が true のときに使うタイムスタンプ文字列（NTTP）。
 *         build_timestamp() の戻り値など、呼び出し側で明示的に渡す
 */
template <size_t Capacity, size_t MaxMessages = 32, bool WithTimestamp = false, log_level MinLevel = log_level::trace, FrozenString Timestamp = FrozenString<1>{}>
struct constexpr_log {
  static_assert(!WithTimestamp || Timestamp.length > 0, "constexpr_log: WithTimestamp requires non-empty Timestamp NTTP (e.g. build_timestamp())");
  /// @brief ログ本文の連続領域（'\n' 区切り）
  std::array<char, Capacity> buffer{};
  /// @brief 各メッセージの先頭オフセット
  std::array<size_t, MaxMessages> starts{};
  /// @brief 現在の書込位置
  size_t length = 0;
  /// @brief 蓄積済みメッセージ数
  size_t count = 0;

  /**
   * @brief メッセージを1行追加する。
   *
   * @tparam L メッセージのログレベル（既定 info）。MinLevel 未満なら蓄積しない
   * @param msg メッセージ本文
   * @return bool 処理済みなら true。バッファ / メッセージ数が上限で false
   */
  template <log_level L = log_level::info>
  constexpr bool log(std::string_view msg) {
    if constexpr (static_cast<int>(L) >= static_cast<int>(MinLevel)) {
      return append_line(msg);
    }
    return true;
  }

  /**
   * @brief frozen_format でフォーマットしたメッセージを1行追加する。
   *
   * @note frozen_format が consteval のため、この関数も consteval（コンパイル時評価のみ）。
   * 実行時に呼び出すことはできない。フォーマット対象は常にコンパイル時のみで十分なため制約はない。
   *
   * @tparam Fmt フォーマット文字列（FrozenString NTTP）
   * @tparam L メッセージのログレベル（既定 info）。MinLevel 未満ならフォーマットも行わない
   * @tparam Cap フォーマット結果の最大サイズ（既定 256）
   * @tparam Args フォーマット引数の型パラメータパック
   * @param args フォーマット引数
   * @return bool 処理済みなら true。バッファ / メッセージ数が上限で false
   */
  template <FrozenString Fmt, log_level L = log_level::info, size_t Cap = 256, typename... Args>
  consteval bool log_format(Args const&... args) {
    if constexpr (static_cast<int>(L) >= static_cast<int>(MinLevel)) {
      auto const s = frozen_format<Fmt, Cap>(args...);
      return append_line(s.sv());
    }
    return true;
  }

  /**
   * @brief ログ全文を取得する。
   * @return std::string_view ログ全文（'\n' 区切り）
   */
  [[nodiscard]] constexpr auto sv() const noexcept -> std::string_view { return {buffer.data(), length}; }

  /**
   * @brief 蓄積済みメッセージ数を取得する。
   * @return size_t メッセージ数
   */
  [[nodiscard]] constexpr auto message_count() const noexcept -> size_t { return count; }

  /**
   * @brief 指定メッセージを取得する。
   * @param i メッセージインデックス
   * @return std::string_view メッセージ本文（末尾の '\n' は除く）。範囲外なら空
   */
  [[nodiscard]] constexpr auto message(size_t i) const noexcept -> std::string_view {
    if (i >= count) {
      return {};
    }
    size_t const start = starts[i];
    size_t const end   = (i + 1 < count) ? starts[i + 1] : length;
    size_t       len   = end - start;
    if (len > 0 && buffer[start + len - 1] == '\n') {
      --len;
    }
    return {buffer.data() + start, len};
  }

  /**
   * @brief 全メッセージを行ごとの view 配列として取得する。
   * @return std::array<std::string_view, MaxMessages> メッセージ配列（count 以降は空）
   */
  [[nodiscard]] constexpr auto messages() const noexcept -> std::array<std::string_view, MaxMessages> {
    std::array<std::string_view, MaxMessages> out{};
    for (size_t i = 0; i < count; ++i) {
      out[i] = message(i);
    }
    return out;
  }

private:
  /**
   * @brief メッセージ1行をバッファに追記する（タイムスタンプ付き対応、飽和あり）。
   *
   * 行全体（プレフィクス + 本文 + '\n'）が収まらない場合は何も書き込まない。
   * 途中で切れた行を蓄積しないため、message(i) は常に完全な行を返す。
   *
   * @param msg メッセージ本文
   * @return bool 追記できたら true。バッファ / メッセージ数が上限なら false
   */
  constexpr bool append_line(std::string_view msg) {
    if (count == MaxMessages) {
      return false;
    }
    // "[" + Timestamp + "] " のプレフィクス長（タイムスタンプなしなら 0）
    size_t const prefix_len = WithTimestamp ? Timestamp.length + 3 : 0;
    auto const avail = Capacity - length;
    if (avail < prefix_len + 1 || msg.size() > avail - prefix_len - 1) {
      return false;
    }
    starts[count] = length;
    if constexpr (WithTimestamp) {
      append_char('[');
      for (size_t i = 0; i < Timestamp.length; ++i) {
        append_char(Timestamp.buffer[i]);
      }
      append_char(']');
      append_char(' ');
    }
    for (char c : msg) {
      append_char(c);
    }
    append_char('\n');
    ++count;
    return true;
  }

  /**
   * @brief 1文字をバッファに追記する。
   * @param c 追記する文字
   * @pre length < Capacity（append_line が事前に容量を確認済み）
   */
  constexpr void append_char(char c) { buffer[length++] = c; }
};

namespace detail {

  /// @brief 型が constexpr_log か判定する
  template <typename T>
  inline constexpr bool is_constexpr_log_v = false;

  template <size_t C, size_t M, bool TS, log_level L, FrozenString T>
  inline constexpr bool is_constexpr_log_v<constexpr_log<C, M, TS, L, T>> = true;

}  // namespace detail

/**
 * @brief コンパイル時にログ全体をコンパイラ診断へ吐き出すための宣言のみの型。
 *
 * @details 意図的に未定義のままにし、dump() の戻り値型として参照することで
 * "invalid use of incomplete type" エラーの診断にログ内容（テンプレート引数）を出力させる。
 */
template <auto L>
  requires detail::is_constexpr_log_v<decltype(L)>
struct constexpr_log_dump;

/**
 * @brief ログの内容をコンパイラ診断に出力する（意図的なコンパイルエラー）。
 *
 * @details Constexpr-Doom の inspect テクニックと同様に、ログ全体を NTTP として
 * 未定義の不完全型 constexpr_log_dump に渡すことで、コンパイラが型名として
 * ログ内容を診断に出力する。デバッグ用途であり、呼び出すとコンパイルは失敗する。
 *
 * @tparam L ダンプする constexpr_log のインスタンス
 */
template <auto L>
  requires detail::is_constexpr_log_v<decltype(L)>
consteval auto dump() -> constexpr_log_dump<L> {
  return {};
}

/**
 * @brief コンパイル時に任意の FrozenString をコンパイラ診断に出力する（意図的なコンパイルエラー）。
 *
 * @tparam Str ダンプする文字列（FrozenString NTTP）
 */
template <FrozenString Str>
struct string_dump;

/**
 * @brief 任意の FrozenString の内容をコンパイラ診断に出力する（意図的なコンパイルエラー）。
 *
 * @details dump() の FrozenString 版。呼び出すとコンパイルは失敗する。
 *
 * @tparam Str ダンプする文字列（FrozenString NTTP）
 */
template <FrozenString Str>
consteval auto dump_string() -> string_dump<Str> {
  return {};
}

}  // namespace frozenchars
