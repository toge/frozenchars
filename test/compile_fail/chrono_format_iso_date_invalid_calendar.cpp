#include "frozenchars/chrono.hpp"
#include "frozenchars/literals.hpp"

// 13 月は存在しないため診断される
auto constexpr result = frozenchars::format_iso_date(std::chrono::year{2026} / std::chrono::month{13} / std::chrono::day{1});
int main() {}
