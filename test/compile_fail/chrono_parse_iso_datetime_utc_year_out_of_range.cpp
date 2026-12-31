#include "frozenchars/chrono.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// UTC 変換後に年 0..9999 の範囲外となるため診断される
auto constexpr result = frozenchars::parse_iso_datetime<"0000-01-01T00:00:00+23:59"_fs>();
