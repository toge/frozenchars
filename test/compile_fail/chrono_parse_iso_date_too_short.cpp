#include "frozenchars/literals.hpp"
#include "frozenchars/chrono.hpp"
using namespace frozenchars::literals;

auto constexpr result = frozenchars::parse_iso_date<"abc"_fs>();
int main() {}
