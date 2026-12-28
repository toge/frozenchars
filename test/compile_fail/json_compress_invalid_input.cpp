#include "frozenchars/json/compress.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

constexpr auto value = frozenchars::json::detail::compressed_size<"{bad}"_fs>();
