#include "frozenchars/frozen_regex.hpp"
#include "frozenchars/literals.hpp"

using namespace frozenchars::literals;

using R = frozenchars::frozen_regex<"."_fs, 4096, ""_fs>;
static_assert(R::count_v == 0);
auto const m = R::regex_map<[](std::string_view) { return 1; }>();
