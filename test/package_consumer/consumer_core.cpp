#include "../deprecated_warning_guard.hpp"
#include "frozenchars/json/crush.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

namespace {
constexpr auto INPUT = R"({"k0":"value-0","k1":"value-1","k2":"value-2","k3":"value-3","k4":"value-4","k5":"value-5","k6":"value-6","k7":"value-0","k8":"value-1","k9":"value-2"})"_fs;
FROZENCHARS_TEST_DEPRECATED_PUSH
constexpr auto CRUSHED = frozenchars::json::crush<INPUT>();
FROZENCHARS_TEST_DEPRECATED_POP
static_assert(CRUSHED.length < INPUT.length);
} // namespace
