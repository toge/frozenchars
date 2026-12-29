#include "frozenchars/chrono.hpp"
#include <chrono>

auto constexpr result = frozenchars::format_iso_datetime(std::chrono::sys_seconds::min());
