#include "catch2/catch_all.hpp"
#include "frozenchars/ops.hpp"
#include "frozenchars/path.hpp"

#include <array>
#include <cstddef>
#include <tuple>

/** @brief compose によるパイプアダプタ合成のテスト */

using namespace frozenchars;

namespace {

/** @brief ユーザー定義のパイプアダプタ */
struct my_custom_adaptor : pipe_adaptor_base {
  template <size_t N>
  consteval auto operator()(FrozenString<N> const& str) const noexcept {
    FrozenString<N + 2> res{};
    res.buffer[0] = '[';
    for (size_t i = 0; i < str.length; ++i) {
      res.buffer[i + 1] = str.buffer[i];
    }
    res.buffer[str.length + 1] = ']';
    res.buffer[str.length + 2] = '\0';
    res.length = str.length + 2;
    return res;
  }
};

/** @brief 整数を受け取ってインクリメントするユーザー定義のパイプアダプタ */
struct increment_adaptor : pipe_adaptor_base {
  [[nodiscard]] consteval auto operator()(int const v) const noexcept -> int { return v + 1; }
};

/** @brief std::array の要素数を返すユーザー定義のパイプアダプタ */
struct array_count_adaptor : pipe_adaptor_base {
  template <typename T, size_t Count>
  [[nodiscard]] consteval auto operator()(std::array<T, Count> const&) const noexcept -> size_t {
    return Count;
  }
};

} // namespace

TEST_CASE("compose adaptor", "[pipe]") {
  SECTION("normalize multiline") {
    constexpr auto normalize = compose(
      ops::remove_comments("##"),
      ops::remove_leading_spaces,
      ops::remove_trailing_spaces,
      ops::join_lines(" ")
    );

    auto constexpr input = FrozenString(
      "  hello  ## comment\n"
      "  world  ## comment\n"
    );

    auto constexpr stripped = input | normalize;

    STATIC_CHECK(stripped.sv() == "hello world");
  }

  SECTION("custom adaptor") {
    auto constexpr input = FrozenString("test");
    auto constexpr result = input | my_custom_adaptor{};
    STATIC_CHECK(result.sv() == "[test]");
  }

  SECTION("complex compose") {
    constexpr auto complex = compose(
      ops::trim,
      ops::toupper,
      my_custom_adaptor{}
    );

    auto constexpr input = FrozenString("  hello  ");
    auto constexpr result = input | complex;
    STATIC_CHECK(result.sv() == "[HELLO]");
  }

  SECTION("collapse spaces") {
    auto constexpr input = FrozenString("  hello   world  ");
    auto constexpr result = input | ops::collapse_spaces;
    STATIC_CHECK(result.sv() == " hello world ");
  }

  SECTION("predicate based trim and collapse") {
    auto constexpr input = FrozenString("\t\n hello   \t world \r\n");

    // 全ての空白（タブ、改行含む）を削除・集約
    constexpr auto normalize = compose(
      ops::trim_if<detail::is_any_whitespace>,
      ops::collapse_spaces_if<detail::is_any_whitespace>
    );

    auto constexpr result = input | normalize;
    STATIC_CHECK(result.sv() == "hello world");
  }

  SECTION("custom char trim") {
    auto constexpr input = FrozenString("---hello---");
    auto constexpr result = input | ops::trim_if<detail::is_char<'-'>>;
    STATIC_CHECK(result.sv() == "hello");
  }

  SECTION("bool result") {
    constexpr auto pipeline = compose(ops::trim, ops::contains<"foo">);
    STATIC_CHECK(FrozenString(" foo ") | pipeline);
    STATIC_CHECK(!(FrozenString("bar") | pipeline));
  }

  SECTION("tuple result") {
    constexpr auto pipeline = compose(ops::partition<",">);
    auto constexpr result = FrozenString("a,b,c") | pipeline;
    STATIC_CHECK(std::get<0>(result).sv() == "a");
    STATIC_CHECK(std::get<1>(result).sv() == ",");
    STATIC_CHECK(std::get<2>(result).sv() == "b,c");
  }

  SECTION("integer result") {
    constexpr auto pipeline = compose(ops::find<"l">);
    STATIC_CHECK((FrozenString("hello") | pipeline) == 2uz);
  }

  SECTION("integer input") {
    constexpr auto pipeline = compose(ops::pad_left<5, '0'>, ops::reverse);
    STATIC_CHECK((42 | pipeline).sv() == "24000");
  }

  SECTION("user adaptor with integer input") {
    STATIC_CHECK((41 | increment_adaptor{}) == 42);
  }

  SECTION("std::array with compose") {
    auto constexpr arr = std::array{FrozenString("a"), FrozenString("b")};
    constexpr auto pipeline = compose(ops::join<",">, ops::toupper);
    STATIC_CHECK((arr | pipeline).sv() == "A,B");
  }

  SECTION("user adaptor with std::array") {
    auto constexpr arr = std::array{FrozenString("a"), FrozenString("b")};
    STATIC_CHECK((arr | array_count_adaptor{}) == 2uz);
  }
}
