#include "frozenchars/chrono.hpp"
#include <chrono>

// 9999-12-31 の翌日（年 10000）は format_iso_datetime の範囲外
auto constexpr result = frozenchars::format_iso_datetime(std::chrono::sys_seconds{std::chrono::sys_days{std::chrono::year{9999} / 12 / 31}} + std::chrono::days{1});
