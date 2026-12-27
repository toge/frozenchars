#include "frozenchars/json/crush.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

constexpr auto value = frozenchars::json::uncrush<"\xf0\x9f\x98\x80\xf0\x9f\x98\x8e\xf0\x9f\x98\x80\001\xf0\x9f\x98\x80_"_fs>();
