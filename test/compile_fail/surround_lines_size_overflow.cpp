#include <limits>

#include "frozenchars/literals.hpp"
#include "frozenchars/multiline.hpp"

using namespace frozenchars::literals;

// N + N * (M1 + M2) が size_t をオーバーフローするため診断される
auto constexpr result =
    frozenchars::surround_lines(*static_cast<frozenchars::FrozenString<std::numeric_limits<std::size_t>::max()>*>(nullptr), "a"_fs, "b"_fs);
