#include "../deprecated_warning_guard.hpp"
#include "frozenchars/json/crush.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

FROZENCHARS_TEST_DEPRECATED_PUSH
constexpr auto value = frozenchars::json::uncrush<"\xC0\x80_"_fs>();
FROZENCHARS_TEST_DEPRECATED_POP
