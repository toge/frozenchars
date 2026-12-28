#include "frozenchars/json/compress.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

constexpr auto value = frozenchars::json::detail::crush_compress_to_string<"{bad}"_fs>();
