#include "../deprecated_warning_guard.hpp"
#include "frozenchars/json/compress.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

FROZENCHARS_TEST_DEPRECATED_PUSH
constexpr auto value = frozenchars::json::crush_compress<"[\"\xF0\x80\x80\x80\"]"_fs>();
FROZENCHARS_TEST_DEPRECATED_POP
