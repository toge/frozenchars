#include "frozenchars/chrono.hpp"
#include <chrono>

// 年 67560 (65536 + 2024) は year の 16bit 表現で 2024 にラップするため、範囲チェックで拒否されること
auto constexpr result = frozenchars::format_iso_datetime(std::chrono::sys_days{std::chrono::year{2024} / 1 / 1} + std::chrono::days{23936532});
