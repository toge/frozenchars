#include <limits>

#include "frozenchars/literals.hpp"
#include "frozenchars/multiline.hpp"

using namespace frozenchars::literals;

// N + N * M が size_t をオーバーフローするため診断される
auto constexpr result = frozenchars::postfix_lines(*static_cast<frozenchars::FrozenString<std::numeric_limits<std::size_t>::max()>*>(nullptr), "x"_fs);
