#include "frozenchars/json/compress.hpp"

constexpr auto value = frozenchars::json::detail::decompress_to_string(R"({"values":[[1]],"root":[]})");
