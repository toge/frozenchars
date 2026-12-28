#include "frozenchars/frozen_format.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

// "42" (2 文字) + 終端 '\0' には Capacity=3 が必要。Capacity=2 は超過
constexpr auto value = frozenchars::frozen_std_format<"{}"_fs, 2>(42);
